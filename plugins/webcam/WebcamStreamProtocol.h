#pragma once

#include <QByteArray>
#include <QDataStream>
#include <QIODevice>
#include <QList>
#include <QUuid>

#include <limits>
#include <utility>

namespace WebcamStreamProtocol
{

// The video encoder produces one compressed access unit (for example one H.264
// frame). Each access unit is fragmented into UDP datagrams below the usual
// Ethernet MTU, avoiding IP fragmentation on the classroom LAN.
constexpr quint32 Magic = 0x56504331; // "VPC1"
constexpr quint8 Version = 1;
constexpr qsizetype MaxDatagramSize = 1200;
constexpr qsizetype HeaderSize = 38;
constexpr qsizetype MaxPayloadSize = MaxDatagramSize - HeaderSize;

enum Flag : quint8
{
    KeyFrame = 0x01
};

struct PacketHeader
{
    quint8 flags = 0;
    QUuid sessionId;
    quint32 frameSequence = 0;
    quint16 packetIndex = 0;
    quint16 packetCount = 0;
    quint64 timestampUsec = 0;
};

inline QList<QByteArray> fragmentAccessUnit(const QByteArray& accessUnit,
                                             const QUuid& sessionId,
                                             quint32 frameSequence,
                                             quint64 timestampUsec,
                                             bool keyFrame)
{
    QList<QByteArray> packets;

    if (accessUnit.isEmpty() || sessionId.isNull())
    {
        return packets;
    }

    const qsizetype count = (accessUnit.size() + MaxPayloadSize - 1) / MaxPayloadSize;
    if (count <= 0 || count > std::numeric_limits<quint16>::max())
    {
        return packets;
    }

    const quint8 flags = keyFrame ? Flag::KeyFrame : 0;

    for (qsizetype index = 0; index < count; ++index)
    {
        const qsizetype offset = index * MaxPayloadSize;
        const QByteArray payload = accessUnit.mid(offset, MaxPayloadSize);
        QByteArray datagram;
        QDataStream stream(&datagram, QIODevice::WriteOnly);
        stream.setByteOrder(QDataStream::LittleEndian);
        const QByteArray sessionBytes = sessionId.toRfc4122();
        stream << Magic << Version << flags;
        if (stream.writeRawData(sessionBytes.constData(), sessionBytes.size()) != sessionBytes.size())
        {
            return {};
        }
        stream << frameSequence << quint16(index) << quint16(count) << timestampUsec;

        if (stream.status() != QDataStream::Ok || datagram.size() != HeaderSize)
        {
            return {};
        }

        datagram.append(payload);
        packets.append(std::move(datagram));
    }

    return packets;
}

inline bool parseDatagram(const QByteArray& datagram,
                          PacketHeader* header,
                          QByteArray* payload)
{
    if (!header || !payload ||
        datagram.size() <= HeaderSize ||
        datagram.size() > MaxDatagramSize)
    {
        return false;
    }

    QDataStream stream(datagram);
    stream.setByteOrder(QDataStream::LittleEndian);

    quint32 magic = 0;
    quint8 version = 0;
    QByteArray sessionBytes(16, Qt::Uninitialized);
    stream >> magic >> version >> header->flags;
    if (stream.readRawData(sessionBytes.data(), sessionBytes.size()) != sessionBytes.size())
    {
        return false;
    }
    stream >> header->frameSequence >> header->packetIndex
           >> header->packetCount >> header->timestampUsec;

    if (stream.status() != QDataStream::Ok ||
        magic != Magic ||
        version != Version ||
        header->packetCount == 0 ||
        header->packetIndex >= header->packetCount)
    {
        return false;
    }

    header->sessionId = QUuid::fromRfc4122(sessionBytes);
    if (header->sessionId.isNull())
    {
        return false;
    }

    *payload = datagram.mid(HeaderSize);
    return !payload->isEmpty();
}

} // namespace WebcamStreamProtocol
