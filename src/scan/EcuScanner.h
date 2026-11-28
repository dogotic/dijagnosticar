#pragma once

#include "EcuInfo.h"
#include "elm/ElmJob.h"

#include <functional>

// Finds the ECUs in a vehicle through an ELM327.
//
// 1. ElmJob::initAdapter(): ATZ, settings, protocol search with 01 00, ATDPN.
// 2. Every ECU that answers the functional OBD-II request 01 00 is an "OBD"
//    ECU (engine, gearbox, ... - only emissions-related modules have to answer).
//    Mode 09 PIDs 02 (VIN) and 0A (ECU name) are read for them.
// 3. Optional deep scan (CAN only): send UDS DiagnosticSessionControl
//    "10 01" (default session - changes nothing in the ECU) to every physical
//    address (11-bit: 700-7FF, or 600-7FF with the extended range used e.g.
//    by PSA; 29-bit: 18DAxxF1) and record whoever answers,
//    positively (50 01 ...) or negatively (7F 10 xx; KWP2000 ECUs reject the
//    UDS sub-function this way, which still proves they exist). This finds modules that
//    ignore OBD-II requests (ABS, airbag, body, dashboard, ...), as long as
//    they are reachable through the gateway from the OBD port.
class EcuScanner : public ElmJob
{
    Q_OBJECT
public:
    explicit EcuScanner(Elm327 *elm, QObject *parent = nullptr);

    void start(bool deepScan, bool extendedRange = false);

    const EcuList &ecus() const { return m_ecus; }
    QString vin() const { return m_vin; }

    static QString addressHint(quint32 responseId, obd::ProtocolFamily family);

signals:
    void ecusChanged();
    void vehicleInfoChanged(); // VIN

protected:
    void handleCancel() override; // restores the adapter after a cancelled deep scan

private:
    void collectObdEcus(const QStringList &obdLines);
    void readMode09();
    void startDeepScan();
    void probeNext();
    void restoreAfterDeepScan(std::function<void()> done);

    EcuInfo &ecuFor(quint32 responseId);

    bool m_deepScan = false;
    bool m_extendedRange = false;
    bool m_deepActive = false;

    QList<quint32> m_probeIds;
    int m_probeIndex = 0;

    QString m_vin;
    EcuList m_ecus;
};
