#include "WebcamPlugin.h"
#include "WebcamStreamProtocol.h"

#include <QCamera>
#include <QCameraDevice>
#include <QCameraFormat>
#include <QComboBox>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QMessageBox>
#include <QPushButton>
#include <QVideoFrame>
#include <QVideoSink>
#include <QVBoxLayout>

#include <algorithm>

namespace
{

class WebcamPreviewDialog final : public QDialog
{
public:
	explicit WebcamPreviewDialog(QWidget* parent = nullptr) :
		QDialog(parent),
		m_cameraSelector(new QComboBox(this)),
		m_preview(new QLabel(tr("Seleziona una webcam e premi Avvia anteprima."), this)),
		m_startButton(new QPushButton(tr("Avvia anteprima"), this)),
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
			m_status->setText(tr("Anteprima locale. La trasmissione multicast ai PC studenti sarà aggiunta nella fase successiva."));
		}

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
				(format.maxFrameRate() > selectedFormat.maxFrameRate()))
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
		m_status->setText(tr("Webcam attiva: 1920×1080, fino a %1 fps. Solo anteprima locale.")
			.arg(selectedFormat.maxFrameRate(), 0, 'f', 1));
	}

	void stopCamera()
	{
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
		Feature::Flag::Action | Feature::Flag::Master | Feature::Flag::Worker,
		uid(), Feature::Uid(),
		tr("Webcam docente"), {},
		tr("Mostra l'anteprima della webcam docente; trasmissione agli studenti in sviluppo.")),
	m_features({m_webcamFeature})
{
}

WebcamPlugin::~WebcamPlugin()
{
	if (m_dialog)
	{
		delete m_dialog;
	}
}

bool WebcamPlugin::controlFeature(Feature::Uid featureUid,
								  Operation operation,
								  const QVariantMap& arguments,
								  const ComputerControlInterfaceList& computerControlInterfaces)
{
	Q_UNUSED(arguments);
	Q_UNUSED(computerControlInterfaces);

	if (featureUid != m_webcamFeature.uid())
	{
		return false;
	}

	if (operation == Operation::Start)
	{
		if (!m_dialog)
		{
			m_dialog = new WebcamPreviewDialog();
			m_dialog->setAttribute(Qt::WA_DeleteOnClose);
			connect(m_dialog, &QObject::destroyed, this, [this]() { m_dialog = nullptr; });
		}
		m_dialog->show();
		m_dialog->raise();
		m_dialog->activateWindow();
		return true;
	}

	if (operation == Operation::Stop)
	{
		if (m_dialog)
		{
			m_dialog->close();
			m_dialog = nullptr;
		}
		return true;
	}

	return false;
}
