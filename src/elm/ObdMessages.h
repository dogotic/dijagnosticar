#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

// Decoding of ELM327 response text (headers on, spaces on: ATH1 ATS1) into
// per-ECU diagnostic messages. Pure functions, no I/O.
namespace obd {

enum class ProtocolFamily {
    Unknown,
    J1850,   // ELM protocols 1, 2 (SAE J1850 PWM/VPW)
    Iso9141, // 3 (ISO 9141-2)
    Kwp2000, // 4, 5 (ISO 14230-4, slow/fast init)
    Can11,   // 6, 8 (ISO 15765-4, 11-bit IDs)
    Can29,   // 7, 9 (ISO 15765-4, 29-bit IDs)
    J1939,   // A
};

// ELM protocol number as reported by ATDPN ("6", "A6" when auto-detected).
ProtocolFamily familyFromDpn(const QString &dpn);
bool isCan(ProtocolFamily family);

// One frame as printed by the ELM327: the identifier of the sender and the
// bytes that follow the header (CAN: including the ISO-TP PCI byte; K-line and
// J1850: without the trailing checksum).
struct Frame
{
    quint32 id = 0;
    QByteArray bytes;
};

// One complete diagnostic message from one ECU (ISO-TP already reassembled
// for CAN), e.g. id 0x7E8, data "41 00 BE 3E A8 13".
struct Message
{
    quint32 id = 0;
    QByteArray data;
};

QList<Frame> parseFrames(const QStringList &lines, ProtocolFamily family);
QList<Message> decodeMessages(const QStringList &lines, ProtocolFamily family);

// Mode 09 helpers. `messages` are all messages from a single ECU.
QString decodeVin(const QList<Message> &messages);
QString decodeEcuName(const QList<Message> &messages);

// Address as shown to the user: "7E8", "18DAF110", "10".
QString formatId(quint32 id, ProtocolFamily family);

QByteArray parseHexBytes(const QString &text, bool *ok = nullptr);

} // namespace obd
