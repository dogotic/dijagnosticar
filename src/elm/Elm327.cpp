#include "Elm327.h"

#include "transport/Transport.h"

#include <QRegularExpression>

namespace {
constexpr int kDrainMs = 1000;

QString normalized(const QString &s)
{
    QString out = s.toUpper();
    out.remove(u' ');
    return out;
}
} // namespace

Elm327::Elm327(QObject *parent) : QObject(parent)
{
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, &Elm327::onTimeout);

    m_drain.setSingleShot(true);
    m_drain.setInterval(kDrainMs);
    connect(&m_drain, &QTimer::timeout, this, [this] {
        m_draining = false;
        m_buffer.clear();
        sendNext();
    });
}

void Elm327::setTransport(Transport *transport)
{
    if (m_transport)
        disconnect(m_transport, nullptr, this, nullptr);
    clearQueue();
    m_transport = transport;
    if (m_transport)
        connect(m_transport, &Transport::dataReceived, this, &Elm327::onData);
}

void Elm327::send(const QString &command, Callback callback, int timeoutMs)
{
    m_queue.enqueue({command, std::move(callback), timeoutMs});
    if (!m_current && !m_draining)
        sendNext();
}

void Elm327::clearQueue()
{
    m_queue.clear();
    m_current.reset();
    m_timeout.stop();
    m_drain.stop();
    m_draining = false;
    m_buffer.clear();
}

void Elm327::sendNext()
{
    if (m_current || m_draining || m_queue.isEmpty())
        return;

    m_current = m_queue.dequeue();
    m_buffer.clear();

    if (!m_transport || !m_transport->isOpen()) {
        Pending p = *m_current;
        m_current.reset();
        if (p.callback)
            p.callback({p.command, {}, QStringLiteral("NOT CONNECTED")});
        sendNext();
        return;
    }

    emit traffic(QStringLiteral("TX"), m_current->command);
    m_transport->write(m_current->command.toLatin1() + '\r');
    m_timeout.start(m_current->timeoutMs);
}

void Elm327::onData(const QByteArray &data)
{
    m_buffer += data;
    const int prompt = m_buffer.indexOf('>');
    if (prompt < 0)
        return;

    const QByteArray raw = m_buffer.left(prompt);
    m_buffer.remove(0, prompt + 1);

    if (m_draining) {
        // Late reply to a command that already timed out: throw it away.
        m_drain.stop();
        m_draining = false;
        m_buffer.clear();
        emit traffic(QStringLiteral("RX"), QStringLiteral("(zakašnjeli odgovor odbačen) ")
                                               + QString::fromLatin1(raw).simplified());
        sendNext();
        return;
    }
    if (!m_current)
        return; // unsolicited prompt

    finishCurrent(raw);
}

void Elm327::finishCurrent(const QByteArray &raw)
{
    m_timeout.stop();
    Pending p = *m_current;
    m_current.reset();

    // Some clones send NUL bytes after reset; keep printable ASCII only.
    QString text;
    for (char ch : raw) {
        if (ch == '\r' || ch == '\n' || (ch >= 0x20 && ch < 0x7F))
            text += QLatin1Char(ch);
    }

    QStringList lines;
    const QStringList rawLines = text.split(QRegularExpression(QStringLiteral("[\\r\\n]+")),
                                            Qt::SkipEmptyParts);
    for (const QString &l : rawLines) {
        const QString line = l.trimmed();
        if (line.isEmpty())
            continue;
        if (lines.isEmpty() && normalized(line) == normalized(p.command))
            continue; // echo (ATE1)
        if (line.startsWith(QLatin1String("SEARCHING")))
            continue;
        if (line.startsWith(QLatin1String("BUS INIT")) && line.endsWith(QLatin1String("OK")))
            continue;
        lines << line;
    }

    emit traffic(QStringLiteral("RX"), lines.join(QStringLiteral(" | ")));

    ElmResponse response{p.command, lines, classifyError(lines)};
    if (p.callback)
        p.callback(response);
    sendNext();
}

void Elm327::onTimeout()
{
    if (!m_current)
        return;
    Pending p = *m_current;
    m_current.reset();

    emit traffic(QStringLiteral("RX"), QStringLiteral("(timeout) ")
                                           + QString::fromLatin1(m_buffer).simplified());
    m_buffer.clear();
    m_draining = true;
    m_drain.start();

    if (p.callback)
        p.callback({p.command, {}, QStringLiteral("TIMEOUT")});
    // sendNext() happens once draining ends.
}

QString Elm327::classifyError(const QStringList &lines)
{
    static const QStringList errors = {
        QStringLiteral("NO DATA"),      QStringLiteral("?"),
        QStringLiteral("CAN ERROR"),    QStringLiteral("UNABLE TO CONNECT"),
        QStringLiteral("BUS BUSY"),     QStringLiteral("BUS ERROR"),
        QStringLiteral("DATA ERROR"),   QStringLiteral("BUFFER FULL"),
        QStringLiteral("FB ERROR"),     QStringLiteral("LV RESET"),
        QStringLiteral("STOPPED"),      QStringLiteral("ACT ALERT"),
    };

    if (lines.isEmpty())
        return QStringLiteral("EMPTY");
    // A response that only consists of error lines is an error. Mixed
    // responses (one ECU answered, another produced garbage) are not.
    QString firstError;
    for (const QString &line : lines) {
        const bool isError = errors.contains(line) || line.startsWith(QLatin1String("ERR"))
                             || (line.startsWith(QLatin1String("BUS INIT"))
                                 && line.contains(QLatin1String("ERROR")));
        if (!isError)
            return {};
        if (firstError.isEmpty())
            firstError = line;
    }
    return firstError;
}
