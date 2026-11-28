#include "ObdMessages.h"

#include <QMap>
#include <QRegularExpression>

namespace obd {

namespace {

bool isHexToken(const QString &t, int len)
{
    if (t.size() != len)
        return false;
    for (QChar c : t) {
        if (!c.isDigit() && !(c.toUpper() >= u'A' && c.toUpper() <= u'F'))
            return false;
    }
    return true;
}

QString printableAscii(const QByteArray &bytes)
{
    QString out;
    for (char ch : bytes) {
        const auto c = static_cast<unsigned char>(ch);
        if (c >= 0x20 && c < 0x7F)
            out += QChar(c);
    }
    return out;
}

// Concatenates the payload of all "49 <pid> <n> ..." messages, skipping the
// 3-byte "49 pid n" prefix (n is the item count on CAN, sequence on K-line).
QByteArray collectMode09(const QList<Message> &messages, quint8 pid)
{
    QByteArray out;
    for (const Message &m : messages) {
        if (m.data.size() > 3 && quint8(m.data[0]) == 0x49 && quint8(m.data[1]) == pid)
            out += m.data.mid(3);
    }
    return out;
}

} // namespace

ProtocolFamily familyFromDpn(const QString &dpn)
{
    QString s = dpn.trimmed().toUpper();
    if (s.startsWith(u'A'))
        s.remove(0, 1);
    if (s.size() != 1)
        return ProtocolFamily::Unknown;
    switch (s.at(0).toLatin1()) {
    case '1':
    case '2':
        return ProtocolFamily::J1850;
    case '3':
        return ProtocolFamily::Iso9141;
    case '4':
    case '5':
        return ProtocolFamily::Kwp2000;
    case '6':
    case '8':
        return ProtocolFamily::Can11;
    case '7':
    case '9':
        return ProtocolFamily::Can29;
    case 'A':
        return ProtocolFamily::J1939;
    default:
        return ProtocolFamily::Unknown;
    }
}

bool isCan(ProtocolFamily family)
{
    return family == ProtocolFamily::Can11 || family == ProtocolFamily::Can29;
}

QByteArray parseHexBytes(const QString &text, bool *ok)
{
    QString compact = text;
    compact.remove(u' ');
    QByteArray out = QByteArray::fromHex(compact.toLatin1());
    if (ok)
        *ok = compact.size() % 2 == 0 && out.size() * 2 == compact.size();
    return out;
}

QList<Frame> parseFrames(const QStringList &lines, ProtocolFamily family)
{
    QList<Frame> frames;
    static const QRegularExpression ws(QStringLiteral("\\s+"));

    for (const QString &rawLine : lines) {
        const QStringList tokens = rawLine.trimmed().split(ws, Qt::SkipEmptyParts);
        if (tokens.isEmpty())
            continue;

        Frame frame;
        int dataStart = 0;
        bool dropChecksum = false;

        if (family == ProtocolFamily::Can11) {
            if (!isHexToken(tokens[0], 3))
                continue;
            frame.id = tokens[0].toUInt(nullptr, 16);
            dataStart = 1;
        } else if (family == ProtocolFamily::Can29 || family == ProtocolFamily::J1939) {
            if (isHexToken(tokens[0], 8)) {
                frame.id = tokens[0].toUInt(nullptr, 16);
                dataStart = 1;
            } else if (tokens.size() >= 4 && isHexToken(tokens[0], 2) && isHexToken(tokens[1], 2)
                       && isHexToken(tokens[2], 2) && isHexToken(tokens[3], 2)) {
                frame.id = (tokens[0] + tokens[1] + tokens[2] + tokens[3]).toUInt(nullptr, 16);
                dataStart = 4;
            } else {
                continue;
            }
        } else {
            // J1850 / ISO 9141 / KWP: 3 header bytes (priority, target, source),
            // data, checksum. The source address identifies the ECU.
            if (tokens.size() < 5)
                continue;
            bool allHex = true;
            for (const QString &t : tokens)
                allHex = allHex && isHexToken(t, 2);
            if (!allHex)
                continue;
            frame.id = tokens[2].toUInt(nullptr, 16);
            dataStart = 3;
            dropChecksum = true;
        }

        const int end = dropChecksum ? tokens.size() - 1 : tokens.size();
        bool valid = true;
        for (int i = dataStart; i < end; ++i) {
            if (!isHexToken(tokens[i], 2)) {
                valid = false;
                break;
            }
            frame.bytes.append(char(tokens[i].toUInt(nullptr, 16)));
        }
        if (valid && !frame.bytes.isEmpty())
            frames.append(frame);
    }
    return frames;
}

QList<Message> decodeMessages(const QStringList &lines, ProtocolFamily family)
{
    const QList<Frame> frames = parseFrames(lines, family);
    QList<Message> messages;

    if (!isCan(family)) {
        for (const Frame &f : frames)
            messages.append({f.id, f.bytes});
        return messages;
    }

    // ISO-TP reassembly, tracked per sender.
    struct Pending
    {
        int expected = 0;
        QByteArray data;
    };
    QMap<quint32, Pending> pending;

    for (const Frame &f : frames) {
        const quint8 pci = quint8(f.bytes[0]);
        switch (pci >> 4) {
        case 0x0: { // single frame
            const int len = pci & 0x0F;
            if (len > 0 && len <= f.bytes.size() - 1)
                messages.append({f.id, f.bytes.mid(1, len)});
            break;
        }
        case 0x1: { // first frame
            if (f.bytes.size() < 2)
                break;
            Pending p;
            p.expected = ((pci & 0x0F) << 8) | quint8(f.bytes[1]);
            p.data = f.bytes.mid(2);
            pending.insert(f.id, p);
            break;
        }
        case 0x2: { // consecutive frame
            auto it = pending.find(f.id);
            if (it == pending.end())
                break;
            it->data += f.bytes.mid(1);
            if (it->data.size() >= it->expected) {
                messages.append({f.id, it->data.left(it->expected)});
                pending.erase(it);
            }
            break;
        }
        default: // flow control or garbage
            break;
        }
    }
    return messages;
}

QString decodeVin(const QList<Message> &messages)
{
    const QString text = printableAscii(collectMode09(messages, 0x02)).trimmed();
    if (text.size() < 17)
        return {};
    return text.right(17);
}

QString decodeEcuName(const QList<Message> &messages)
{
    // 20 bytes: acronym padded with 0x00, '-', descriptive name padded with 0x00.
    return printableAscii(collectMode09(messages, 0x0A)).trimmed();
}

QString formatId(quint32 id, ProtocolFamily family)
{
    switch (family) {
    case ProtocolFamily::Can11:
        return QStringLiteral("%1").arg(id, 3, 16, QLatin1Char('0')).toUpper();
    case ProtocolFamily::Can29:
    case ProtocolFamily::J1939:
        return QStringLiteral("%1").arg(id, 8, 16, QLatin1Char('0')).toUpper();
    default:
        return QStringLiteral("%1").arg(id, 2, 16, QLatin1Char('0')).toUpper();
    }
}

} // namespace obd
