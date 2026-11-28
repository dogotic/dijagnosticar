#pragma once

#include <QList>
#include <QString>
#include <QtGlobal>

struct EcuInfo
{
    enum Source : quint8 {
        Obd = 0x1,     // answered the functional (broadcast) OBD-II request 01 00
        UdsProbe = 0x2 // answered a physically addressed 10 01 during the deep scan
    };

    quint32 responseId = 0;  // CAN ID / K-line source address the ECU answers with
    quint32 requestId = 0;   // physical request ID, if known
    bool requestIdKnown = false;

    QString address;         // formatted responseId
    QString requestAddress;  // formatted requestId, or empty
    quint8 sources = 0;

    QString name;            // Mode 09 PID 0A (ECU name), if supported
    QString hint;            // best guess based on the address
    QString vin;             // Mode 09 PID 02, if this ECU reports it
    int supportedPids0120 = -1; // number of PIDs 01-20 supported (Mode 01), -1 = unknown
    QString udsReply;        // e.g. "50 01 00 32 01 F4" or "7F 10 11"
};

using EcuList = QList<EcuInfo>;
