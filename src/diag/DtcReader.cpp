#include "DtcReader.h"

#include "Dtc.h"
#include "scan/EcuScanner.h"

#include <algorithm>
#include <memory>

namespace {
constexpr int kDtcTimeoutMs = 5000;
constexpr int kClearTimeoutMs = 10000;

QString negativeResponseText(quint8 nrc)
{
    switch (nrc) {
    case 0x22:
        return QStringLiteral("uvjeti nisu ispunjeni – ugasi motor, kontakt neka ostane uključen");
    case 0x11:
        return QStringLiteral("ECU ne podržava brisanje grešaka");
    case 0x12:
        return QStringLiteral("nepodržana podfunkcija");
    case 0x31:
        return QStringLiteral("zahtjev izvan raspona");
    case 0x78:
        return QStringLiteral("ECU još obrađuje zahtjev");
    default:
        return QStringLiteral("negativan odgovor 0x%1").arg(nrc, 2, 16, QLatin1Char('0'));
    }
}
} // namespace

DtcReader::DtcReader(Elm327 *elm, QObject *parent) : ElmJob(elm, parent) {}

void DtcReader::read()
{
    if (!begin())
        return;
    m_results.clear();
    m_hasResults = false;
    emit resultsChanged();

    initAdapter([this](const QStringList &obdLines) {
        collectEcus(obdLines);
        readCodes({});
    });
}

void DtcReader::clear()
{
    if (!begin())
        return;
    m_results.clear();
    m_hasResults = false;
    emit resultsChanged();

    initAdapter([this](const QStringList &obdLines) {
        collectEcus(obdLines);
        setStatus(tr("Brisanje grešaka..."));

        auto error = std::make_shared<QString>();
        QList<Step> steps;
        steps << Step{QStringLiteral("04"), kClearTimeoutMs, [this, error](const ElmResponse &r) {
                          if (!r.ok()) {
                              *error = r.error;
                              return;
                          }
                          bool positive = false;
                          QString negative;
                          for (const obd::Message &m : obd::decodeMessages(r.lines, m_family)) {
                              if (m.data.isEmpty())
                                  continue;
                              if (quint8(m.data[0]) == 0x44)
                                  positive = true;
                              else if (quint8(m.data[0]) == 0x7F && m.data.size() >= 3
                                       && quint8(m.data[1]) == 0x04)
                                  negative = negativeResponseText(quint8(m.data[2]));
                          }
                          if (!positive)
                              *error = negative.isEmpty() ? tr("nema potvrde od ECU-a") : negative;
                      }};
        run(steps, [this, error] {
            if (!error->isEmpty()) {
                fail(tr("Brisanje nije uspjelo: %1").arg(*error));
                return;
            }
            readCodes(tr("Greške obrisane."));
        });
    });
}

void DtcReader::collectEcus(const QStringList &obdLines)
{
    for (const obd::Message &m : obd::decodeMessages(obdLines, m_family)) {
        if (m.data.size() >= 2 && quint8(m.data[0]) == 0x41 && m.data[1] == 0)
            ecuFor(m.id);
    }
}

void DtcReader::readCodes(const QString &prefix)
{
    setStatus(tr("Čitanje grešaka..."));
    emit progressChanged(0.3);

    QList<Step> steps;
    steps << Step{QStringLiteral("0101"), kDtcTimeoutMs, [this](const ElmResponse &r) {
                      const auto byId = messagesById(r);
                      for (auto it = byId.begin(); it != byId.end(); ++it) {
                          for (const obd::Message &m : it.value()) {
                              if (m.data.size() < 3 || quint8(m.data[0]) != 0x41
                                  || quint8(m.data[1]) != 0x01)
                                  continue;
                              EcuDtcs &e = ecuFor(it.key());
                              const quint8 a = quint8(m.data[2]);
                              e.milKnown = true;
                              e.milOn = a & 0x80;
                              e.confirmedCount = a & 0x7F;
                          }
                      }
                      emit progressChanged(0.45);
                  }};
    steps << Step{QStringLiteral("03"), kDtcTimeoutMs, [this](const ElmResponse &r) {
                      parseCodes(r, 0x43, DtcEntry::Stored);
                      emit progressChanged(0.6);
                  }};
    steps << Step{QStringLiteral("07"), kDtcTimeoutMs, [this](const ElmResponse &r) {
                      parseCodes(r, 0x47, DtcEntry::Pending);
                      emit progressChanged(0.8);
                  }};
    // Permanent codes exist on CAN vehicles; on K-line an unsupported
    // request only costs a timeout per attempt, so skip it there.
    if (obd::isCan(m_family)) {
        steps << Step{QStringLiteral("0A"), kDtcTimeoutMs, [this](const ElmResponse &r) {
                          parseCodes(r, 0x4A, DtcEntry::Permanent);
                      }};
    }

    run(steps, [this, prefix] {
        m_hasResults = true;
        emit resultsChanged();

        int total = 0;
        for (const EcuDtcs &e : std::as_const(m_results))
            total += int(e.codes.size());
        QString message = total == 0 ? tr("Nema zapisanih grešaka.")
                                     : tr("Pronađeno grešaka: %1.").arg(total);
        if (!prefix.isEmpty())
            message = prefix + QLatin1Char(' ') + message;
        finish(true, message);
    });
}

void DtcReader::parseCodes(const ElmResponse &r, quint8 responseSid, DtcEntry::Kind kind)
{
    // "NO DATA" here just means "no codes of this kind".
    const auto byId = messagesById(r);
    for (auto it = byId.begin(); it != byId.end(); ++it) {
        const QStringList codes = dtc::parseResponse(it.value(), responseSid, obd::isCan(m_family));
        EcuDtcs &e = ecuFor(it.key());
        for (const QString &code : codes)
            e.codes.append({code, kind});
    }
    emit resultsChanged();
}

EcuDtcs &DtcReader::ecuFor(quint32 responseId)
{
    for (EcuDtcs &e : m_results) {
        if (e.responseId == responseId)
            return e;
    }
    EcuDtcs e;
    e.responseId = responseId;
    e.address = obd::formatId(responseId, m_family);
    e.hint = EcuScanner::addressHint(responseId, m_family);
    m_results.append(e);
    std::sort(m_results.begin(), m_results.end(),
              [](const EcuDtcs &a, const EcuDtcs &b) { return a.responseId < b.responseId; });
    for (EcuDtcs &x : m_results) {
        if (x.responseId == responseId)
            return x;
    }
    Q_UNREACHABLE();
}
