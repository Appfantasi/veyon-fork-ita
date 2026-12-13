#pragma once

#include <QObject>
#include <QImage>

struct AVCodecContext;
struct AVFrame;
struct AVPacket;
struct SwsContext;

class WebcamH264Encoder final : public QObject
{
    Q_OBJECT

public:
    explicit WebcamH264Encoder(QObject* parent = nullptr);
    ~WebcamH264Encoder() override;

    bool start(QString* errorMessage = nullptr);
    void stop();
    bool isRunning() const;
    bool encodeFrame(const QImage& image);

Q_SIGNALS:
    void encodedAccessUnit(const QByteArray& accessUnit, bool keyFrame);
    void encoderError(const QString& message);

private:
    bool drainPackets();

    const void* m_codec = nullptr;
    AVCodecContext* m_context = nullptr;
    AVFrame* m_frame = nullptr;
    AVPacket* m_packet = nullptr;
    SwsContext* m_scaler = nullptr;
    qint64 m_nextPts = 0;
};
