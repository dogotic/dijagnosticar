#pragma once

#include "elm/Elm327.h"
#include "elm/ObdMessages.h"

#include <QMap>
#include <QObject>
#include <QPointer>

#include <functional>

// Base class for a multi-step conversation with the vehicle (ECU scan, DTC
// read/clear, ...). Provides:
//  - a sequential step runner on top of Elm327 (run(steps, done)),
//  - cancel/abort/finish bookkeeping,
//  - initAdapter(): ATZ, the settings the parser relies on (ATE0 ATL0 ATS1
//    ATH1), automatic protocol search with 01 00 and ATDPN/ATDP.
//
// Every job starts with a full initAdapter(), so a job never depends on what
// an earlier (possibly aborted) job left behind in the adapter.
class ElmJob : public QObject
{
    Q_OBJECT
public:
    explicit ElmJob(Elm327 *elm, QObject *parent = nullptr);

    bool isRunning() const { return m_running; }
    void cancel(); // graceful: stops after the current command
    void abort(const QString &reason); // immediate, e.g. the connection was lost

    QString elmVersion() const { return m_elmVersion; }
    QString protocolName() const { return m_protocolName; }
    QString voltage() const { return m_voltage; }
    obd::ProtocolFamily family() const { return m_family; }

signals:
    void statusChanged(const QString &status);
    void progressChanged(double progress); // 0..1
    void adapterInfoChanged();
    void finished(bool success, const QString &message);

protected:
    struct Step
    {
        QString command;
        int timeoutMs;
        std::function<void(const ElmResponse &)> handler; // may be empty
    };

    static constexpr int kDefaultTimeoutMs = 3000;

    // Marks the job as running and resets the adapter info. False if already running.
    bool begin();
    void run(QList<Step> steps, std::function<void()> done);
    void fail(const QString &message);
    void finish(bool success, const QString &message);
    void setStatus(const QString &status);

    // `done` receives the response lines of the initial 01 00 request
    // (every OBD ECU answers it), already validated as non-error.
    void initAdapter(std::function<void(const QStringList &obdLines)> done);

    // Called instead of the next step once cancel() was requested.
    virtual void handleCancel();

    // Groups the messages of a response by sender (empty map on error).
    QMap<quint32, QList<obd::Message>> messagesById(const ElmResponse &r) const;

    bool m_cancelled = false;
    obd::ProtocolFamily m_family = obd::ProtocolFamily::Unknown;

private:
    void runNext();

    QPointer<Elm327> m_elm;
    bool m_running = false;
    QList<Step> m_steps;
    std::function<void()> m_stepsDone;

    QString m_elmVersion;
    QString m_protocolName;
    QString m_voltage;
};
