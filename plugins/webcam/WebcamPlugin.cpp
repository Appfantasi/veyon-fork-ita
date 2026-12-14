#include "WebcamPlugin.h"
#include "WebcamH264Encoder.h"
#include "WebcamStreamProtocol.h"
#include "VeyonWorkerInterface.h"
#include "VeyonServerInterface.h"
#include "FeatureWorkerManager.h"

#include <QCamera>
#include <QCameraDevice>
#include <QCameraFormat>
#include <QComboBox>
#include <QDialog>
#include <QHBoxLayout>
#include <QHostAddress>
#include <QLabel>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QMessageBox>
#include <QPushButton>
#include <QRandomGenerator>
#include <QVideoFrame>
#include <QVideoSink>
#include <QVBoxLayout>

#include <algorithm>

namespace
{

constexpr auto WebcamMulticastGroup = "239.192.0.1";
constexpr quint16 WebcamMulticastPort = 50000;

QByteArray createAuthenticationKey()
{
    QByteArray key;
    key.reserve(WebcamStreamProtocol::AuthenticationKeySize);
    for (int i = 0; i < WebcamStreamProtocol::AuthenticationKeySize / 4; ++i)
    {
        const quint32 value = QRandomGenerator::system()->generate();
        for (int byte = 0; byte < 4; ++byte)
        {
            key.append(static_cast<char>((value >> (byte * 8)) & 0xff));
        }
    }
    return key;
}

class WebcamPreviewDialog final : public QDialog
{
public:
    explicit WebcamPreviewDialog(WebcamStreamSender* sender, QWidget* parent = nullptr) :
        QDialog(parent),
        m_sender(sender),
        m_encoder(),
        m_cameraSelector(new QComboBox(this)),
        m_preview(new QLabel(tr("Seleziona una webcam e premi Avvia anteprima."), this)),
        m_startButton(new QPushButton(tr("Avvia webcam e trasmissione"), this)),
        m_stopButton(new QPushButton(tr("Ferma"), this)),
        m_status(new QLabel(this)),
        m_videoSink(new QVideoSink(this)),
        m_captureSession()
    {
        setWindowTitle(tr("Veyon Plus - Webcam docente"));
        resize(960, 620);

        auto* layout = new QVBoxLayout(this);
        auto* controls = new QHBoxLayout();
        controls->addWidget(new QLabel(tr("Dispositivo:"), this));
        controls->addWidget(m_cameraSelector, 1);
        controls->addWidget(m_startButton);
        controls->addWidget(m_stopButton);
        layout->addLayout(controls);

        m_preview->setAlignment(Qt::AlignCenter);
        m_preview->setMinimumSize(640, 360);
        m_preview->setStyleSheet(QStringLiteral("QLabel { background: #171717; color: white; }"));
        m_preview->setScaledContents(false);
        layout->addWidget(m_preview, 1);
        layout->addWidget(m_status);

        const auto cameras = QMediaDevices::videoInputs();
        for (const auto& camera : cameras)
        {
            m_cameraSelector->addItem(camera.description(),
                QVariant::fromValue(camera.id()));
        }

        m_stopButton->setEnabled(false);
        m_startButton->setEnabled(!cameras.isEmpty());

        if (cameras.isEmpty())
        {
            m_status->setText(tr("Nessuna webcam rilevata su questo PC."));
        }
        else
        {
            m_status->setText(tr("Pronto. Avvia la webcam per codificare H.264 e trasmettere in multicast ai PC selezionati."));
        }

        connect(&m_encoder, &WebcamH264Encoder::encodedAccessUnit, this,
            [this](const QByteArray& accessUnit, bool keyFrame) {
                if (m_sender && m_sender->isRunning())
                {
                    m_sender->sendAccessUnit(accessUnit, keyFrame);
                }
            });
        connect(&m_encoder, &WebcamH264Encoder::encoderError, this,
            [this](const QString& message) {
                m_status->setText(message);
            });

        connect(m_startButton, &QPushButton::clicked, this, [this]() { startCamera(); });
        connect(m_stopButton, &QPushButton::clicked, this, [this]() { stopCamera(); });
        connect(m_cameraSelector, &QComboBox::currentIndexChanged, this, [this]() {
            if (m_camera)
            {
                stopCamera();
            }
        });

        connect(m_videoSink, &QVideoSink::videoFrameChanged, this,
            [this](const QVideoFrame& frame) {
                if (!frame.isValid())
                {
                    return;
                }

                const QImage image = frame.toImage();
                if (image.isNull())
                {
                    return;
                }

                m_lastFrame = image;
                updatePreview();
                if (m_encoder.isRunning())
                {
                    m_encoder.encodeFrame(image);
                }
            });
    }

    ~WebcamPreviewDialog() override
    {
        stopCamera();
    }

private:
    void startCamera()
    {
        if (m_camera || m_cameraSelector->currentIndex() < 0)
        {
            return;
        }

        const auto cameraId = m_cameraSelector->currentData().toByteArray();
        const auto cameras = QMediaDevices::videoInputs();
        const auto cameraIt = std::find_if(cameras.cbegin(), cameras.cend(),
            [&cameraId](const QCameraDevice& device) { return device.id() == cameraId; });

        if (cameraIt == cameras.cend())
        {
            m_status->setText(tr("Il dispositivo selezionato non è più disponibile."));
            return;
        }

        const auto formats = cameraIt->videoFormats();
        QCameraFormat selectedFormat;
        for (const auto& format : formats)
        {
            if (format.resolution() == QSize(1920, 1080) &&
                (selectedFormat.isNull() || format.maxFrameRate() > selectedFormat.maxFrameRate()))
            {
                selectedFormat = format;
            }
        }

        if (selectedFormat.isNull())
        {
            QMessageBox::warning(this, tr("Risoluzione non disponibile"),
                tr("La webcam selezionata non dichiara un formato 1920×1080. "
                   "Per rispettare la configurazione richiesta, l'acquisizione non viene avviata."));
            return;
        }

        QString encoderError;
        if (!m_encoder.start(&encoderError))
        {
            m_status->setText(encoderError);
            return;
        }

        m_camera = new QCamera(*cameraIt, this);
        m_camera->setCameraFormat(selectedFormat);
        m_captureSession.setCamera(m_camera);
        m_captureSession.setVideoSink(m_videoSink);

        connect(m_camera, &QCamera::errorOccurred, this,
            [this](QCamera::Error, const QString& errorString) {
                m_status->setText(tr("Errore webcam: %1").arg(errorString));
                stopCamera();
            });

        m_camera->start();
        m_startButton->setEnabled(false);
        m_stopButton->setEnabled(true);
        m_status->setText(tr("Webcam attiva: 1920×1080, fino a %1 fps. H.264 a 6 Mbit/s, multicast UDP attivo.")
            .arg(selectedFormat.maxFrameRate(), 0, 'f', 1));
    }

    void stopCamera()
    {
        m_encoder.stop();
        if (m_camera)
        {
            m_camera->stop();
            m_captureSession.setCamera(nullptr);
            m_camera->deleteLater();
            m_camera = nullptr;
        }

        m_lastFrame = {};
        m_preview->setPixmap(QPixmap());
        m_preview->setText(tr("Anteprima arrestata."));
        m_startButton->setEnabled(m_cameraSelector->count() > 0);
        m_stopButton->setEnabled(false);
    }

    void updatePreview()
    {
        if (m_lastFrame.isNull())
        {
            return;
        }

        m_preview->setPixmap(QPixmap::fromImage(m_lastFrame).scaled(
            m_preview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }

    WebcamStreamSender* m_sender;
    WebcamH264Encoder m_encoder;
    QComboBox* m_cameraSelector;
    QLabel* m_preview;
    QPushButton* m_startButton;
    QPushButton* m_stopButton;
    QLabel* m_status;
    QVideoSink* m_videoSink;
    QMediaCaptureSession m_captureSession;
    QCamera* m_camera = nullptr;
    QImage m_lastFrame;
};

} // namespace

WebcamPlugin::WebcamPlugin(QObject* parent) :
    QObject(parent),
    m_webcamFeature(QStringLiteral("TeacherWebcam"),
        Feature::Flag::Action | Feature::Flag::AllComponents,
        uid(), Feature::Uid(),
        tr("Webcam docente"), {},
        tr("Acquisisce la webcam docente, codifica H.264 e invia il flusso multicast UDP autenticato ai computer selezionati.")),
    m_features({m_webcamFeature}),
    m_receiver(),
    m_sender()
{
    connect(&m_receiver, &WebcamStreamReceiver::receiverError, this,
        [](const QString& message) {
            qWarning().noquote() << "Veyon Plus webcam receiver:" << message;
        });
    connect(&m_sender, &WebcamStreamSender::senderError, this,
        [](const QString& message) {
            qWarning().noquote() << "Veyon Plus webcam sender:" << message;
        });
}

WebcamPlugin::~WebcamPlugin()
{
    m_receiver.stop();
    m_sender.stop();
    if (m_dialog)
    {
        delete m_dialog;
    }
}

bool WebcamPlugin::sendReceiverStart(const ComputerControlInterfaceList& interfaces)
{
    if (interfaces.isEmpty())
    {
        return false;
    }

    m_activeSessionId = QUuid::createUuid();
    m_activeAuthenticationKey = createAuthenticationKey();

    if (!m_sender.start(QHostAddress(QString::fromLatin1(WebcamMulticastGroup)),
                        WebcamMulticastPort, m_activeSessionId,
                        m_activeAuthenticationKey))
    {
        m_activeSessionId = QUuid();
        m_activeAuthenticationKey.clear();
        return false;
    }

    FeatureMessage message(m_webcamFeature.uid(), WebcamCommand::StartReceiver);
    message.addArgument(WebcamArgument::GroupAddress, QString::fromLatin1(WebcamMulticastGroup));
    message.addArgument(WebcamArgument::Port, WebcamMulticastPort);
    message.addArgument(WebcamArgument::SessionId, m_activeSessionId.toString(QUuid::WithoutBraces));
    message.addArgument(WebcamArgument::AuthenticationKey, m_activeAuthenticationKey);
    sendFeatureMessage(message, interfaces);
    m_activeReceiverInterfaces = interfaces;
    return true;
}

void WebcamPlugin::sendReceiverStop(const ComputerControlInterfaceList& interfaces)
{
    m_sender.stop();
    if (interfaces.isEmpty())
    {
        return;
    }

    FeatureMessage message(m_webcamFeature.uid(), WebcamCommand::StopReceiver);
    message.addArgument(WebcamArgument::SessionId,
                        m_activeSessionId.toString(QUuid::WithoutBraces));
    sendFeatureMessage(message, interfaces);
}

bool WebcamPlugin::controlFeature(Feature::Uid featureUid,
                                  Operation operation,
                                  const QVariantMap& arguments,
                                  const ComputerControlInterfaceList& computerControlInterfaces)
{
    Q_UNUSED(arguments);

    if (featureUid != m_webcamFeature.uid())
    {
        return false;
    }

    if (operation == Operation::Start)
    {
        if (!sendReceiverStart(computerControlInterfaces))
        {
            return false;
        }

        if (!m_dialog)
        {
            m_dialog = new WebcamPreviewDialog(&m_sender);
            m_dialog->setAttribute(Qt::WA_DeleteOnClose);
            connect(m_dialog, &QDialog::finished, this, [this]() {
                sendReceiverStop(m_activeReceiverInterfaces);
                m_activeReceiverInterfaces.clear();
                m_activeSessionId = QUuid();
                m_activeAuthenticationKey.clear();
            });
            connect(m_dialog, &QObject::destroyed, this, [this]() { m_dialog = nullptr; });
        }
        m_dialog->show();
        m_dialog->raise();
        m_dialog->activateWindow();
        return true;
    }

    if (operation == Operation::Stop)
    {
        sendReceiverStop(m_activeReceiverInterfaces.isEmpty()
            ? computerControlInterfaces : m_activeReceiverInterfaces);
        m_activeReceiverInterfaces.clear();
        m_activeSessionId = QUuid();
        m_activeAuthenticationKey.clear();

        if (m_dialog)
        {
            m_dialog->close();
            m_dialog = nullptr;
        }
        return true;
    }

    return false;
}

bool WebcamPlugin::handleFeatureMessage(VeyonServerInterface& server,
                                        const MessageContext& messageContext,
                                        const FeatureMessage& message)
{
    Q_UNUSED(messageContext);

    if (message.featureUid() != m_webcamFeature.uid())
    {
        return false;
    }

    const auto command = message.command<WebcamCommand>();
    if (command != WebcamCommand::StartReceiver &&
        command != WebcamCommand::StopReceiver)
    {
        return false;
    }

    // The Master-to-Server connection is authenticated by Veyon. Forward the
    // session key only through this authenticated control plane, never via UDP.
    server.featureWorkerManager().sendMessageToUnmanagedSessionWorker(message);
    return true;
}

bool WebcamPlugin::handleFeatureMessage(VeyonWorkerInterface& worker,
                                        const FeatureMessage& message)
{
    Q_UNUSED(worker);
    if (message.featureUid() != m_webcamFeature.uid())
    {
        return false;
    }

    const auto command = message.command<WebcamCommand>();
    if (command == WebcamCommand::StartReceiver)
    {
        const QHostAddress groupAddress(message.argument(WebcamArgument::GroupAddress).toString());
        bool portOk = false;
        const uint portValue = message.argument(WebcamArgument::Port).toUInt(&portOk);
        const QUuid sessionId(message.argument(WebcamArgument::SessionId).toString());
        const QByteArray authenticationKey =
            message.argument(WebcamArgument::AuthenticationKey).toByteArray();

        if (!portOk || portValue == 0 || portValue > 65535 ||
            groupAddress.protocol() != QAbstractSocket::IPv4Protocol ||
            !groupAddress.isMulticast() || sessionId.isNull() ||
            authenticationKey.size() != WebcamStreamProtocol::AuthenticationKeySize)
        {
            qWarning() << "Veyon Plus webcam receiver rejected invalid start parameters";
            return true;
        }

        if (!m_receiver.start(groupAddress, static_cast<quint16>(portValue),
                              sessionId, authenticationKey))
        {
            qWarning() << "Veyon Plus webcam receiver could not be started";
        }
        return true;
    }

    if (command == WebcamCommand::StopReceiver)
    {
        const QUuid requestedSessionId(
            message.argument(WebcamArgument::SessionId).toString());
        if (!requestedSessionId.isNull() &&
            requestedSessionId == m_receiver.sessionId())
        {
            m_receiver.stop();
        }
        return true;
    }

    return false;
}
