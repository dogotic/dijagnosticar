#pragma once

#include "elm/ElmJob.h"

#include <QList>
#include <QString>

struct DtcEntry
{
    enum Kind { Stored, Pending, Permanent };

    QString code;  // "P0401"
    Kind kind = Stored;
};

struct EcuDtcs
{
    quint32 responseId = 0;
    QString address; // "7E8"
    QString hint;    // "Motor (ECM)"
    bool milKnown = false;
    bool milOn = false;
    int confirmedCount = -1; // from 01 01, -1 = unknown
    QList<DtcEntry> codes;
};

// Reads and clears OBD-II trouble codes of every ECU that answers OBD-II
// (functional requests, so all OBD ECUs answer at once):
//   01 01  MIL status and number of confirmed codes
//   03     stored (confirmed) codes
//   07     pending codes (detected once, not confirmed yet)
//   0A     permanent codes (CAN only; cannot be cleared with 04, they go away
//          when the ECU's own monitor passes again)
//   04     clear codes, freeze frames and readiness monitors
//
// These services only reach emissions-related ECUs (engine, gearbox).
// Codes in ABS, airbag, body, ... need manufacturer-specific services.
class DtcReader : public ElmJob
{
    Q_OBJECT
public:
    explicit DtcReader(Elm327 *elm, QObject *parent = nullptr);

    void read();
    void clear(); // 04, then reads the codes again

    const QList<EcuDtcs> &results() const { return m_results; }
    bool hasResults() const { return m_hasResults; }

signals:
    void resultsChanged();

private:
    void collectEcus(const QStringList &obdLines);
    void readCodes(const QString &prefix);
    void parseCodes(const ElmResponse &r, quint8 responseSid, DtcEntry::Kind kind);
    EcuDtcs &ecuFor(quint32 responseId);

    QList<EcuDtcs> m_results;
    bool m_hasResults = false;
};
