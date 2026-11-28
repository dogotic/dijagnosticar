#include "LiveMonitor.h"

#include "Pids.h"

#include <QMap>

namespace {
constexpr int kPidTimeoutMs = 2000;
constexpr int kIdlePollMs = 250;     // nothing selected: check again later
constexpr int kMaxFailures = 20;     // consecutive timeouts before giving up
} // namespace

LiveMonitor::LiveMonitor(Elm327 *elm, QObject *parent) : ElmJob(elm, parent)
{
    m_idle.setSingleShot(true);
    m_idle.setInterval(kIdlePollMs);
    connect(&m_idle, &QTimer::timeout, this, [this] {
        if (!isRunning())
            return;
        if (m_cancelled)
            handleCancel();
        else
            pollNext();
    });
}

void LiveMonitor::start()
{
    if (!begin())
        return;
    m_target = 0;
    m_targetAddress.clear();
    m_rawSupported.clear();
    m_supported.clear();
    m_unknownSupported = 0;
    m_polling = false;
    m_pollIndex = 0;
    m_consecutiveFailures = 0;
    m_rateHz = 0.0;
    emit supportedChanged();
    emit rateChanged();

    initAdapter([this](const QStringList &obdLines) { chooseTarget(obdLines); });
}

void LiveMonitor::setSelection(const QList<int> &keys)
{
    m_selection = keys;
    if (m_pollIndex >= m_selection.size())
        m_pollIndex = 0;
}

void LiveMonitor::handleCancel()
{
    m_idle.stop();
    m_polling = false;
    m_rateHz = 0.0;
    emit rateChanged();
    finish(true, tr("Praćenje zaustavljeno."));
}

void LiveMonitor::chooseTarget(const QStringList &obdLines)
{
    int best = -1;
    for (const obd::Message &m : obd::decodeMessages(obdLines, m_family)) {
        if (m.data.size() < 6 || quint8(m.data[0]) != 0x41 || m.data[1] != 0)
            continue;
        const QList<int> pids = pids::decodeSupported(0x00, m.data.mid(2, 4));
        if (int(pids.size()) > best) {
            best = int(pids.size());
            m_target = m.id;
            m_rawSupported = pids;
        }
    }
    if (best < 0) {
        fail(tr("Nijedan ECU nije odgovorio na OBD upit 01 00."));
        return;
    }
    m_targetAddress = obd::formatId(m_target, m_family);
    setStatus(tr("Čitanje podržanih parametara (ECU %1)...").arg(m_targetAddress));
    discoverRange(0x20);
}

void LiveMonitor::discoverRange(quint8 base)
{
    // Next range only if the previous bitmap has PID `base` itself set.
    if (base == 0 || base > 0xE0 || !m_rawSupported.contains(base)) {
        finishDiscovery();
        return;
    }
    const QString cmd = QStringLiteral("01%1").arg(base, 2, 16, QLatin1Char('0')).toUpper();
    QList<Step> steps;
    steps << Step{cmd, kPidTimeoutMs, [this, base](const ElmResponse &r) {
                      const auto byId = messagesById(r);
                      for (const obd::Message &m : byId.value(m_target)) {
                          if (m.data.size() >= 6 && quint8(m.data[0]) == 0x41
                              && quint8(m.data[1]) == base)
                              m_rawSupported += pids::decodeSupported(base, m.data.mid(2, 4));
                      }
                  }};
    run(steps, [this, base] { discoverRange(quint8(base + 0x20)); });
}

void LiveMonitor::finishDiscovery()
{
    m_supported.clear();
    m_unknownSupported = 0;
    for (int pid : std::as_const(m_rawSupported)) {
        if (pid % 0x20 == 0)
            continue; // range bitmaps, not values
        if (pids::find(pid))
            m_supported << pid;
        else
            ++m_unknownSupported;
    }
    m_supported << pids::kAdapterVoltage;
    emit supportedChanged();

    // Faster adaptive timing for polling (v1.2+). An old chip answering "?"
    // simply keeps ATAT1.
    QList<Step> steps;
    steps << Step{QStringLiteral("ATAT2"), kDefaultTimeoutMs, {}};
    run(steps, [this] {
        m_polling = true;
        m_rateClock.start();
        m_samples = 0;
        setStatus(tr("Praćenje uživo (ECU %1)").arg(m_targetAddress));
        emit progressChanged(1.0);
        pollNext();
    });
}

void LiveMonitor::pollNext()
{
    if (!isRunning())
        return;
    if (m_cancelled) {
        handleCancel();
        return;
    }
    if (m_selection.isEmpty()) {
        m_idle.start();
        return;
    }
    if (m_pollIndex >= m_selection.size())
        m_pollIndex = 0;
    const int key = m_selection.at(m_pollIndex++);

    const QString cmd = key == pids::kAdapterVoltage
                            ? QStringLiteral("ATRV")
                            : QStringLiteral("01%1").arg(key, 2, 16, QLatin1Char('0')).toUpper();
    QList<Step> steps;
    steps << Step{cmd, kPidTimeoutMs, [this, key](const ElmResponse &r) {
                      handlePidResponse(key, r);
                  }};
    run(steps, [this] { pollNext(); });
}

void LiveMonitor::handlePidResponse(int key, const ElmResponse &r)
{
    if (r.error == QLatin1String("NOT CONNECTED")) {
        fail(tr("Nema veze s adapterom."));
        return;
    }
    if (r.timedOut()) {
        if (++m_consecutiveFailures >= kMaxFailures)
            fail(tr("Adapter ne odgovara."));
        emit valueUnavailable(key, r.error);
        return;
    }

    if (key == pids::kAdapterVoltage) {
        if (!r.ok() || r.lines.isEmpty())
            return;
        QString text = r.lines.first();
        text.remove(QLatin1Char('V'), Qt::CaseInsensitive);
        bool ok = false;
        const double v = text.toDouble(&ok);
        if (ok) {
            m_consecutiveFailures = 0;
            emit valueUpdated(key, v);
            countSample();
        }
        return;
    }

    const pids::PidDef *def = pids::find(key);
    if (!def)
        return;
    const auto byId = messagesById(r);
    for (const obd::Message &m : byId.value(m_target)) {
        if (m.data.size() >= 2 + def->bytes && quint8(m.data[0]) == 0x41
            && quint8(m.data[1]) == key) {
            m_consecutiveFailures = 0;
            emit valueUpdated(key, def->decode(m.data.mid(2, def->bytes)));
            countSample();
            return;
        }
    }
    emit valueUnavailable(key, r.ok() ? tr("neispravan odgovor") : r.error);
}

void LiveMonitor::countSample()
{
    ++m_samples;
    const qint64 ms = m_rateClock.elapsed();
    if (ms >= 1000) {
        m_rateHz = m_samples * 1000.0 / ms;
        m_samples = 0;
        m_rateClock.restart();
        emit rateChanged();
    }
}
