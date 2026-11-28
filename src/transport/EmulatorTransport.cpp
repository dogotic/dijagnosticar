#include "EmulatorTransport.h"

#include <QTimer>

#include <algorithm>
#include <cmath>

namespace {

QByteArray padded(const QByteArray &text, int size)
{
    QByteArray out = text.left(size);
    out.append(QByteArray(size - out.size(), '\0'));
    return out;
}

QByteArray ecuName(const QByteArray &acronym, const QByteArray &name)
{
    // SAE J1979 ECU name: 4-byte acronym + 0x00, '-', 14-byte name.
    return padded(acronym, 5) + '-' + padded(name, 14);
}

} // namespace

EmulatorTransport::EmulatorTransport(QObject *parent, int replyDelayMs)
    : Transport(parent), m_delayMs(replyDelayMs)
{
    const QByteArray vin = "VF1EMUL4T0R000001";
    // 50 01 + P2 = 50 ms, P2* = 5000 ms
    const QByteArray positive1001 = QByteArray::fromHex("5001003201F4");
    m_ecus = {
        {0x7E0, 0x7E8, true,
         {0x01, 0x04, 0x05, 0x0B, 0x0C, 0x0D, 0x0F, 0x10, 0x11, 0x1C, 0x1F, 0x21, 0x23, 0x2C,
          0x30, 0x31, 0x33, 0x42, 0x46, 0x49},
         ecuName("ECM", "EngineControl"),
         vin, positive1001, {0x0401, 0x2002, 0x1351}, {0x0087}, {0x0401}},
        {0x7E1, 0x7E9, true, {0x01, 0x0D}, ecuName("TCM", "TransmissionCt"),
         {}, positive1001, {0xC100}},
        {0x713, 0x77D, false, {}, {}, {}, positive1001},
        {0x714, 0x77E, false, {}, {}, {}, positive1001},
        {0x715, 0x77F, false, {}, {}, {}, positive1001},
        {0x760, 0x768, false, {}, {}, {}, QByteArray::fromHex("7F1022")},
        // KWP2000-on-CAN module in the 6xx range answering on a *lower* ID;
        // it rejects the UDS sub-function (7F 10 12 subFunctionNotSupported).
        {0x6A8, 0x688, false, {}, {}, {}, QByteArray::fromHex("7F1012")},
    };
}

void EmulatorTransport::open()
{
    if (m_open)
        return;
    m_open = true;
    m_clock.start();
    resetState();
    QTimer::singleShot(m_delayMs, this, &Transport::opened);
}

void EmulatorTransport::close()
{
    if (!m_open)
        return;
    m_open = false;
    m_rx.clear();
    emit closed();
}

void EmulatorTransport::resetState()
{
    m_echo = true;
    m_headers = false;
    m_spaces = true;
    m_protocolFound = false;
    m_header = 0x7DF;
    m_filter = 0x7E8;
    m_mask = 0x7F8;
}

void EmulatorTransport::write(const QByteArray &data)
{
    if (!m_open)
        return;
    m_rx += data;
    int cr;
    while ((cr = m_rx.indexOf('\r')) >= 0) {
        const QString command = QString::fromLatin1(m_rx.left(cr)).trimmed();
        m_rx.remove(0, cr + 1);

        const bool echo = m_echo; // ATE0 is answered without echo already off
        const bool searching = !m_protocolFound && !command.startsWith(u"AT", Qt::CaseInsensitive)
                               && !command.isEmpty();
        QString reply = handleCommand(command);
        QByteArray out;
        if (echo)
            out += command.toLatin1() + '\r';
        if (searching)
            out += "SEARCHING...\r";
        out += reply.toLatin1() + "\r\r>";

        const int delay = searching ? m_delayMs * 10 : m_delayMs;
        QTimer::singleShot(delay, this, [this, out] {
            if (m_open)
                emit dataReceived(out);
        });
    }
}

QString EmulatorTransport::handleCommand(const QString &command)
{
    QString cmd = command.toUpper();
    cmd.remove(u' ');
    if (cmd.isEmpty())
        return QStringLiteral("?");
    if (cmd.startsWith(u"AT"))
        return handleAt(cmd.mid(2));

    const QByteArray request = QByteArray::fromHex(cmd.toLatin1());
    if (request.isEmpty() || request.size() * 2 != cmd.size())
        return QStringLiteral("?");
    m_protocolFound = true;
    return handleObd(request);
}

QString EmulatorTransport::handleAt(const QString &at)
{
    static const QString ok = QStringLiteral("OK");

    if (at == u"Z") {
        resetState();
        return QStringLiteral("\rELM327 v1.5");
    }
    if (at == u"I")
        return QStringLiteral("ELM327 v1.5");
    if (at == u"E0" || at == u"E1") {
        m_echo = at == u"E1";
        return ok;
    }
    if (at == u"H0" || at == u"H1") {
        m_headers = at == u"H1";
        return ok;
    }
    if (at == u"S0" || at == u"S1") {
        m_spaces = at == u"S1";
        return ok;
    }
    if (at == u"RV")
        return QStringLiteral("12.6V");
    if (at == u"DPN")
        return QStringLiteral("A6");
    if (at == u"DP")
        return QStringLiteral("AUTO, ISO 15765-4 (CAN 11/500)");
    if (at.startsWith(u"SH")) {
        m_header = at.mid(2).toUInt(nullptr, 16);
        return ok;
    }
    if (at.startsWith(u"CF")) {
        m_filter = at.mid(2).toUInt(nullptr, 16);
        return ok;
    }
    if (at.startsWith(u"CM")) {
        m_mask = at.mid(2).toUInt(nullptr, 16);
        return ok;
    }
    if (at == u"CRA" || at == u"AR") {
        m_filter = 0x7E8;
        m_mask = 0x7F8;
        return ok;
    }
    static const QStringList accepted = {
        QStringLiteral("L0"),  QStringLiteral("L1"),   QStringLiteral("AT0"),
        QStringLiteral("AT1"), QStringLiteral("AT2"),  QStringLiteral("D"),
        QStringLiteral("CAF0"), QStringLiteral("CAF1"),
    };
    if (accepted.contains(at) || at.startsWith(u"SP") || at.startsWith(u"ST")
        || at.startsWith(u"CP"))
        return ok;
    return QStringLiteral("?");
}

QString EmulatorTransport::handleObd(const QByteArray &request)
{
    const bool functional = m_header == 0x7DF;
    QStringList lines;
    for (SimEcu &ecu : m_ecus) {
        if (functional ? !ecu.obd : ecu.requestId != m_header)
            continue;
        const QByteArray reply = serviceReply(ecu, request, functional);
        if (reply.isEmpty())
            continue;
        if ((ecu.responseId & m_mask) != (m_filter & m_mask))
            continue; // CAN receive filter
        lines += isoTpFrames(ecu.responseId, reply);
    }
    return lines.isEmpty() ? QStringLiteral("NO DATA") : lines.join(u'\r');
}

QByteArray EmulatorTransport::serviceReply(SimEcu &ecu, const QByteArray &request,
                                           bool functional)
{
    const quint8 sid = quint8(request[0]);
    const quint8 pid = request.size() > 1 ? quint8(request[1]) : 0;

    auto dtcReply = [](quint8 responseSid, const QList<quint16> &codes) {
        QByteArray out;
        out += char(responseSid);
        out += char(codes.size()); // CAN: number of codes
        for (quint16 c : codes) {
            out += char(c >> 8);
            out += char(c & 0xFF);
        }
        return out;
    };

    if (ecu.obd && request.size() == 1) {
        switch (sid) {
        case 0x03:
            return dtcReply(0x43, ecu.stored);
        case 0x07:
            return dtcReply(0x47, ecu.pending);
        case 0x0A:
            return dtcReply(0x4A, ecu.permanent);
        case 0x04:
            ecu.stored.clear();
            ecu.pending.clear();
            return QByteArray(1, char(0x44));
        default:
            break;
        }
    }
    if (sid == 0x01 && pid == 0x01 && ecu.obd) {
        const quint8 a = quint8((ecu.stored.isEmpty() ? 0x00 : 0x80) | ecu.stored.size());
        return QByteArray::fromHex("4101") + char(a) + QByteArray::fromHex("076500");
    }

    if (sid == 0x01 && ecu.obd && request.size() == 2) {
        // Range bitmap (01 00, 01 20, ...): answered if it is the first range
        // or the previous bitmap announced it.
        if (pid % 0x20 == 0
            && (pid == 0 || quint8(pidBitmap(ecu, quint8(pid - 0x20)).at(3)) & 0x01))
            return QByteArray::fromHex("41") + char(pid) + pidBitmap(ecu, pid);
        if (ecu.pids.contains(pid)) {
            const QByteArray value = pidValue(pid);
            if (!value.isEmpty())
                return QByteArray::fromHex("41") + char(pid) + value;
        }
        if (functional)
            return {};
    }
    if (sid == 0x09 && pid == 0x02 && ecu.obd && !ecu.vin.isEmpty())
        return QByteArray::fromHex("490201") + ecu.vin;
    if (sid == 0x09 && pid == 0x0A && ecu.obd && !ecu.name.isEmpty())
        return QByteArray::fromHex("490A01") + ecu.name;
    if (sid == 0x10 && pid == 0x01 && !functional)
        return ecu.reply1001;
    if (functional)
        return {};
    return QByteArray::fromHex("7F") + char(sid) + char(0x11); // serviceNotSupported
}

QByteArray EmulatorTransport::pidBitmap(const SimEcu &ecu, quint8 base) const
{
    QByteArray bitmap(4, '\0');
    bool more = false;
    for (quint8 p : ecu.pids) {
        if (p > base && p <= base + 0x20) {
            const int bit = p - base - 1;
            bitmap[bit / 8] = char(quint8(bitmap[bit / 8]) | (0x80 >> (bit % 8)));
        }
        if (p > base + 0x20)
            more = true;
    }
    if (more)
        bitmap[3] = char(quint8(bitmap[3]) | 0x01); // PID base+0x20 = "next range supported"
    return bitmap;
}

QByteArray EmulatorTransport::pidValue(quint8 pid) const
{
    const double t = m_clock.isValid() ? m_clock.elapsed() / 1000.0 : 0.0;
    const double rpm = 1800.0 + 1000.0 * std::sin(t / 3.0);
    auto one = [](double v) { return QByteArray(1, char(qBound(0, qRound(v), 255))); };
    auto two = [](double v) {
        const int raw = qBound(0, qRound(v), 65535);
        QByteArray out;
        out += char(raw >> 8);
        out += char(raw & 0xFF);
        return out;
    };
    auto pct = [&one](double percent) { return one(percent * 255.0 / 100.0); };

    switch (pid) {
    case 0x04: return pct(30.0 + 25.0 * std::sin(t / 2.0));            // load
    case 0x05: return one(std::min(90.0, 20.0 + t * 2.0) + 40.0);      // coolant
    case 0x0B: return one(100.0 + 80.0 * std::max(0.0, std::sin(t / 3.0))); // MAP kPa
    case 0x0C: return two(rpm * 4.0);
    case 0x0D: return one(50.0 + 40.0 * std::sin(t / 5.0));            // km/h
    case 0x0F: return one(25.0 + 40.0);                                // intake air
    case 0x10: return two(rpm / 40.0 * 100.0);                         // MAF g/s
    case 0x11: return pct(20.0 + 15.0 * std::sin(t / 2.0));
    case 0x1C: return one(6);                                          // EOBD
    case 0x1F: return two(t);                                          // run time s
    case 0x21: return two(0);
    case 0x23: return two((300.0 + 500.0 * (std::sin(t / 3.0) + 1.0) / 2.0) * 10.0); // bar -> 10 kPa
    case 0x2C: return pct(40.0);
    case 0x30: return one(5);
    case 0x31: return two(1234);
    case 0x33: return one(101);
    case 0x42: return two(14100);                                      // 14.1 V
    case 0x46: return one(12.0 + 40.0);
    case 0x49: return pct(15.0 + 15.0 * std::sin(t / 2.0));
    default: return {};
    }
}

QStringList EmulatorTransport::isoTpFrames(quint32 id, const QByteArray &payload) const
{
    QStringList frames;
    if (payload.size() <= 7) {
        QByteArray f = char(payload.size()) + payload;
        f.append(QByteArray(8 - f.size(), char(0x55)));
        frames << formatFrame(id, f);
        return frames;
    }
    QByteArray first;
    first += char(0x10 | ((payload.size() >> 8) & 0x0F));
    first += char(payload.size() & 0xFF);
    first += payload.left(6);
    frames << formatFrame(id, first);
    int seq = 1;
    for (int pos = 6; pos < payload.size(); pos += 7, seq = (seq + 1) & 0x0F) {
        QByteArray cf = char(0x20 | seq) + payload.mid(pos, 7);
        cf.append(QByteArray(8 - cf.size(), char(0x55)));
        frames << formatFrame(id, cf);
    }
    return frames;
}

QString EmulatorTransport::formatFrame(quint32 id, const QByteArray &bytes) const
{
    const QString sep = m_spaces ? QStringLiteral(" ") : QString();
    QString line;
    if (m_headers)
        line = QStringLiteral("%1").arg(id, 3, 16, QLatin1Char('0')).toUpper() + sep;
    // Simplification: the ISO-TP PCI byte is printed with headers on and off
    // (a real ELM327 hides it and uses "0:", "1:" line numbering with ATH0).
    line += QString::fromLatin1(m_spaces ? bytes.toHex(' ') : bytes.toHex()).toUpper();
    return line;
}
