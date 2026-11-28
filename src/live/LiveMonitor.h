#pragma once

#include "elm/ElmJob.h"

#include <QElapsedTimer>
#include <QList>
#include <QTimer>

// Live data (OBD-II service 01) until cancel() is called.
//
// 1. initAdapter(); the ECU with the most supported PIDs in its 01 00 answer
//    becomes the target (normally the engine ECU).
// 2. Supported-PID discovery: 01 20, 01 40, ... as long as the previous
//    bitmap says the next range exists.
// 3. Polling: the selected PIDs are requested one after another (functional
//    request; only the target ECU's answer is used), forever. ATAT2 makes the
//    ELM327 stop waiting for more answers sooner, which is what limits the
//    refresh rate.
class LiveMonitor : public ElmJob
{
    Q_OBJECT
public:
    explicit LiveMonitor(Elm327 *elm, QObject *parent = nullptr);

    void start();
    void setSelection(const QList<int> &keys);
    QList<int> selection() const { return m_selection; }

    // Known (decodable) PIDs supported by the target ECU, plus the adapter voltage.
    QList<int> supported() const { return m_supported; }
    int unknownSupportedCount() const { return m_unknownSupported; }
    QString targetAddress() const { return m_targetAddress; }
    double rateHz() const { return m_rateHz; }
    bool isPolling() const { return m_polling; }

signals:
    void supportedChanged();
    void valueUpdated(int key, double value);
    void valueUnavailable(int key, const QString &reason);
    void rateChanged();

protected:
    void handleCancel() override;

private:
    void chooseTarget(const QStringList &obdLines);
    void discoverRange(quint8 base);
    void finishDiscovery();
    void pollNext();
    void handlePidResponse(int key, const ElmResponse &r);
    void countSample();

    quint32 m_target = 0;
    QString m_targetAddress;
    QList<int> m_rawSupported; // every supported PID of the target
    QList<int> m_supported;
    int m_unknownSupported = 0;

    QList<int> m_selection;
    int m_pollIndex = 0;
    bool m_polling = false;
    int m_consecutiveFailures = 0;
    QTimer m_idle;

    QElapsedTimer m_rateClock;
    int m_samples = 0;
    double m_rateHz = 0.0;
};
