#pragma once

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QQueue>
#include <QStringList>
#include <QTimer>

#include <optional>

#include <functional>

#include "transport/Transport.h"

struct ElmResponse
{
    QString command;
    QStringList lines; // cleaned response lines (no echo, no "SEARCHING...")
    QString error;     // empty on success, otherwise e.g. "NO DATA", "?", "TIMEOUT"

    bool ok() const { return error.isEmpty(); }
    bool timedOut() const { return error == QLatin1String("TIMEOUT"); }
};

// Command/response layer for an ELM327 on top of a Transport.
//
// Commands are queued and sent one at a time: a command is written with a
// trailing CR, and the response is everything up to the '>' prompt. If the
// prompt never comes, the command fails with "TIMEOUT" and any late reply is
// drained before the next command goes out, so responses never get shifted.
class Elm327 : public QObject
{
    Q_OBJECT
public:
    using Callback = std::function<void(const ElmResponse &)>;

    explicit Elm327(QObject *parent = nullptr);

    // Does not take ownership.
    void setTransport(Transport *transport);
    Transport *transport() const { return m_transport; }

    void send(const QString &command, Callback callback, int timeoutMs = 2000);
    void clearQueue();
    bool isBusy() const { return m_current.has_value() || !m_queue.isEmpty(); }

    static QString classifyError(const QStringList &lines);

signals:
    // For the communication log: direction is "TX" or "RX".
    void traffic(const QString &direction, const QString &text);

private:
    struct Pending
    {
        QString command;
        Callback callback;
        int timeoutMs;
    };

    void onData(const QByteArray &data);
    void sendNext();
    void finishCurrent(const QByteArray &raw);
    void onTimeout();

    QPointer<Transport> m_transport;
    QQueue<Pending> m_queue;
    std::optional<Pending> m_current;
    QByteArray m_buffer;
    QTimer m_timeout;
    QTimer m_drain;      // after a timeout: wait a little for a late '>'
    bool m_draining = false;
};
