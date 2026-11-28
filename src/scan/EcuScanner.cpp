#include "EcuScanner.h"

#include <QMap>

#include <algorithm>
#include <memory>

using obd::ProtocolFamily;

namespace {

constexpr int kProbeTimeoutMs = 1500;

constexpr double kProgressObd = 0.25;
constexpr double kProgressMode09 = 0.30;
constexpr double kProgressDeepEnd = 0.97;

QString hexBytes(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex(' ')).toUpper();
}

} // namespace

EcuScanner::EcuScanner(Elm327 *elm, QObject *parent) : ElmJob(elm, parent) {}

void EcuScanner::start(bool deepScan, bool extendedRange)
{
    if (!begin())
        return;

    m_deepScan = deepScan;
    m_extendedRange = extendedRange;
    m_deepActive = false;
    m_vin.clear();
    m_ecus.clear();
    emit ecusChanged();
    emit vehicleInfoChanged();

    initAdapter([this](const QStringList &obdLines) { collectObdEcus(obdLines); });
}

void EcuScanner::handleCancel()
{
    if (m_deepActive)
        restoreAfterDeepScan([this] { finish(false, tr("Skeniranje prekinuto.")); });
    else
        finish(false, tr("Skeniranje prekinuto."));
}

// ---------------------------------------------------------------------------
// Phase 2: OBD ECUs (already known from 01 00) - read VIN and ECU names
// ---------------------------------------------------------------------------

void EcuScanner::collectObdEcus(const QStringList &obdLines)
{
    // Every ECU that answered "01 00" with "41 00 <4 bytes>".
    for (const obd::Message &m : obd::decodeMessages(obdLines, m_family)) {
        if (m.data.size() < 6 || quint8(m.data[0]) != 0x41 || m.data[1] != 0)
            continue;
        EcuInfo &ecu = ecuFor(m.id);
        ecu.sources |= EcuInfo::Obd;
        int count = 0;
        for (int i = 2; i < 6; ++i)
            count += qPopulationCount(quint8(m.data[i]));
        ecu.supportedPids0120 = count;
    }
    emit ecusChanged();

    if (m_ecus.isEmpty()) {
        fail(tr("Nijedan ECU nije odgovorio na OBD upit 01 00."));
        return;
    }
    setStatus(tr("Pronađeno OBD ECU-ova: %1. Čitanje VIN-a i naziva...").arg(m_ecus.size()));
    emit progressChanged(kProgressObd);
    readMode09();
}

void EcuScanner::readMode09()
{
    QList<Step> steps;
    steps << Step{QStringLiteral("0902"), 5000, [this](const ElmResponse &r) {
                      const auto byId = messagesById(r);
                      for (auto it = byId.begin(); it != byId.end(); ++it) {
                          const QString vin = obd::decodeVin(it.value());
                          if (vin.isEmpty())
                              continue;
                          ecuFor(it.key()).vin = vin;
                          if (m_vin.isEmpty())
                              m_vin = vin;
                      }
                      emit ecusChanged();
                      emit vehicleInfoChanged();
                  }};
    steps << Step{QStringLiteral("090A"), 5000, [this](const ElmResponse &r) {
                      const auto byId = messagesById(r);
                      for (auto it = byId.begin(); it != byId.end(); ++it) {
                          const QString name = obd::decodeEcuName(it.value());
                          if (!name.isEmpty())
                              ecuFor(it.key()).name = name;
                      }
                      emit ecusChanged();
                  }};

    run(steps, [this] {
        emit progressChanged(kProgressMode09);
        if (!m_deepScan) {
            finish(true, tr("Gotovo. Pronađeno ECU-ova: %1.").arg(m_ecus.size()));
            return;
        }
        if (!obd::isCan(m_family)) {
            finish(true, tr("Gotovo. Pronađeno ECU-ova: %1. Dubinski sken je podržan samo "
                            "na CAN protokolima.")
                             .arg(m_ecus.size()));
            return;
        }
        startDeepScan();
    });
}

// ---------------------------------------------------------------------------
// Phase 3: deep scan (CAN, UDS 10 01 to every physical address)
// ---------------------------------------------------------------------------

void EcuScanner::startDeepScan()
{
    m_probeIds.clear();
    m_probeIndex = 0;

    QList<Step> steps;
    if (m_family == ProtocolFamily::Can11) {
        const quint32 first = m_extendedRange ? 0x600 : 0x700;
        for (quint32 id = first; id <= 0x7FF; ++id) {
            if (id == 0x7DF) // functional broadcast address
                continue;
            m_probeIds << id;
        }
        // Accept every ID in the range (ELM327 defaults to only 7E8-7EF).
        // Mask 600 / filter 600 lets through 600-7FF; 700 / 700 only 7xx.
        const QString f = m_extendedRange ? QStringLiteral("600") : QStringLiteral("700");
        steps << Step{QStringLiteral("ATCF ") + f, kDefaultTimeoutMs, {}}
              << Step{QStringLiteral("ATCM ") + f, kDefaultTimeoutMs, {}};
    } else {
        for (quint32 target = 0x00; target <= 0xFF; ++target) {
            if (target == 0xF1 || target == 0x33) // tester, functional address
                continue;
            m_probeIds << (0x18DA00F1u | (target << 8));
        }
        // Accept every 18DAF1xx (answers addressed to the tester F1).
        steps << Step{QStringLiteral("ATCP 18"), kDefaultTimeoutMs, {}}
              << Step{QStringLiteral("ATCF 18DAF100"), kDefaultTimeoutMs, {}}
              << Step{QStringLiteral("ATCM 1FFFFF00"), kDefaultTimeoutMs, {}};
    }
    // Fixed 100 ms reply timeout (ST is in 4 ms units).
    steps << Step{QStringLiteral("ATAT0"), kDefaultTimeoutMs, {}}
          << Step{QStringLiteral("ATST 19"), kDefaultTimeoutMs, {}};

    m_deepActive = true;
    setStatus(tr("Dubinski sken (UDS 10 01)..."));
    run(steps, [this] { probeNext(); });
}

void EcuScanner::probeNext()
{
    // Skip IDs we already know are ECU *response* IDs; sending a request
    // there would only talk over that ECU.
    auto isKnownResponseId = [this](quint32 id) {
        for (const EcuInfo &e : m_ecus) {
            if (e.responseId == id)
                return true;
        }
        return false;
    };
    while (m_probeIndex < m_probeIds.size() && isKnownResponseId(m_probeIds[m_probeIndex]))
        ++m_probeIndex;

    if (m_probeIndex >= m_probeIds.size()) {
        restoreAfterDeepScan([this] {
            finish(true, tr("Gotovo. Pronađeno ECU-ova: %1.").arg(m_ecus.size()));
        });
        return;
    }

    const quint32 requestId = m_probeIds[m_probeIndex++];
    const double fraction = double(m_probeIndex) / m_probeIds.size();
    emit progressChanged(kProgressMode09 + (kProgressDeepEnd - kProgressMode09) * fraction);

    const QString header = m_family == ProtocolFamily::Can11
                               ? QStringLiteral("ATSH %1").arg(obd::formatId(requestId, m_family))
                               : QStringLiteral("ATSH DA %1 F1")
                                     .arg((requestId >> 8) & 0xFF, 2, 16, QLatin1Char('0'))
                                     .toUpper();

    setStatus(tr("Dubinski sken: %1 (%2/%3)")
                  .arg(obd::formatId(requestId, m_family))
                  .arg(m_probeIndex)
                  .arg(m_probeIds.size()));

    QList<Step> steps;
    steps << Step{header, kProbeTimeoutMs, {}};
    steps << Step{QStringLiteral("1001"), kProbeTimeoutMs, [this, requestId](const ElmResponse &r) {
                      if (!r.ok())
                          return;
                      bool changed = false;
                      for (const obd::Message &m : obd::decodeMessages(r.lines, m_family)) {
                          if (m.id == requestId || m.data.isEmpty())
                              continue;
                          const quint8 sid = quint8(m.data[0]);
                          const bool positive = sid == 0x50;
                          const bool negative = sid == 0x7F && m.data.size() >= 2
                                                && quint8(m.data[1]) == 0x10;
                          if (!positive && !negative)
                              continue; // unrelated bus traffic
                          EcuInfo &ecu = ecuFor(m.id);
                          ecu.sources |= EcuInfo::UdsProbe;
                          ecu.requestId = requestId;
                          ecu.requestIdKnown = true;
                          ecu.requestAddress = obd::formatId(requestId, m_family);
                          ecu.udsReply = hexBytes(m.data);
                          changed = true;
                      }
                      if (changed)
                          emit ecusChanged();
                  }};
    run(steps, [this] { probeNext(); });
}

void EcuScanner::restoreAfterDeepScan(std::function<void()> done)
{
    m_deepActive = false;
    // The cancelled flag must not stop the restore sequence itself.
    const bool wasCancelled = m_cancelled;
    m_cancelled = false;

    QList<Step> steps;
    steps << Step{QStringLiteral("ATCRA"), kDefaultTimeoutMs, {}} // v1.4b; older chips say "?"
          << Step{QStringLiteral("ATAR"), kDefaultTimeoutMs, {}}
          << Step{QStringLiteral("ATST 32"), kDefaultTimeoutMs, {}}
          << Step{QStringLiteral("ATAT1"), kDefaultTimeoutMs, {}}
          << Step{m_family == ProtocolFamily::Can11 ? QStringLiteral("ATSH 7DF")
                                                    : QStringLiteral("ATSH DB 33 F1"),
                  kDefaultTimeoutMs, {}};

    run(steps, [this, done = std::move(done), wasCancelled] {
        m_cancelled = wasCancelled;
        done();
    });
}

// ---------------------------------------------------------------------------

EcuInfo &EcuScanner::ecuFor(quint32 responseId)
{
    for (EcuInfo &e : m_ecus) {
        if (e.responseId == responseId)
            return e;
    }

    EcuInfo e;
    e.responseId = responseId;
    e.address = obd::formatId(responseId, m_family);
    e.hint = addressHint(responseId, m_family);

    // OBD-II defines the physical request ID for the standard CAN addresses.
    if (m_family == ProtocolFamily::Can11 && responseId >= 0x7E8 && responseId <= 0x7EF) {
        e.requestId = responseId - 8;
        e.requestIdKnown = true;
    } else if (m_family == ProtocolFamily::Can29 && (responseId & 0xFFFFFF00u) == 0x18DAF100u) {
        e.requestId = 0x18DA00F1u | ((responseId & 0xFF) << 8);
        e.requestIdKnown = true;
    }
    if (e.requestIdKnown)
        e.requestAddress = obd::formatId(e.requestId, m_family);

    m_ecus.append(e);
    std::sort(m_ecus.begin(), m_ecus.end(),
              [](const EcuInfo &a, const EcuInfo &b) { return a.responseId < b.responseId; });
    for (EcuInfo &x : m_ecus) {
        if (x.responseId == responseId)
            return x;
    }
    Q_UNREACHABLE();
}

QString EcuScanner::addressHint(quint32 responseId, ProtocolFamily family)
{
    switch (family) {
    case ProtocolFamily::Can11:
        if (responseId == 0x7E8)
            return tr("Motor (ECM)");
        if (responseId == 0x7E9)
            return tr("Mjenjač (TCM)");
        if (responseId >= 0x7EA && responseId <= 0x7EF)
            return tr("OBD modul");
        return {};
    case ProtocolFamily::J1850:
    case ProtocolFamily::Iso9141:
    case ProtocolFamily::Kwp2000:
        // SAE J2178 physical address ranges.
        if (responseId >= 0x10 && responseId <= 0x17)
            return tr("Motor (ECM)");
        if (responseId >= 0x18 && responseId <= 0x1F)
            return tr("Mjenjač (TCM)");
        if (responseId >= 0x28 && responseId <= 0x2F)
            return tr("Kočnice / ABS");
        return {};
    default:
        return {};
    }
}
