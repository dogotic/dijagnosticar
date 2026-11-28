#include "ElmJob.h"

#include <QMap>

#include <memory>

using obd::ProtocolFamily;

namespace {
constexpr int kResetTimeoutMs = 5000;
constexpr int kProtocolSearchTimeoutMs = 20000; // ISO 9141 / KWP slow init can take ~10 s
constexpr double kProgressInit = 0.05;
constexpr double kProgressProtocol = 0.15;
} // namespace

ElmJob::ElmJob(Elm327 *elm, QObject *parent) : QObject(parent), m_elm(elm) {}

bool ElmJob::begin()
{
    if (m_running)
        return false;
    m_running = true;
    m_cancelled = false;
    m_family = ProtocolFamily::Unknown;
    m_elmVersion.clear();
    m_protocolName.clear();
    m_voltage.clear();
    emit adapterInfoChanged();
    emit progressChanged(0.0);
    return true;
}

void ElmJob::cancel()
{
    if (m_running)
        m_cancelled = true;
}

void ElmJob::abort(const QString &reason)
{
    finish(false, reason);
}

void ElmJob::run(QList<Step> steps, std::function<void()> done)
{
    m_steps = std::move(steps);
    m_stepsDone = std::move(done);
    runNext();
}

void ElmJob::runNext()
{
    if (!m_running)
        return;

    if (m_cancelled) {
        m_steps.clear();
        m_stepsDone = nullptr;
        handleCancel();
        return;
    }

    if (m_steps.isEmpty()) {
        auto done = std::move(m_stepsDone);
        m_stepsDone = nullptr;
        if (done)
            done();
        return;
    }

    if (!m_elm) {
        fail(tr("Nema veze s adapterom."));
        return;
    }

    Step step = m_steps.takeFirst();
    m_elm->send(
        step.command,
        [this, handler = step.handler](const ElmResponse &r) {
            if (!m_running)
                return;
            if (handler)
                handler(r);
            runNext();
        },
        step.timeoutMs);
}

void ElmJob::handleCancel()
{
    finish(false, tr("Prekinuto."));
}

void ElmJob::fail(const QString &message)
{
    finish(false, message);
}

void ElmJob::finish(bool success, const QString &message)
{
    if (!m_running)
        return;
    m_running = false;
    m_steps.clear();
    m_stepsDone = nullptr;
    if (success)
        emit progressChanged(1.0);
    setStatus(message);
    emit finished(success, message);
}

void ElmJob::setStatus(const QString &status)
{
    emit statusChanged(status);
}

QMap<quint32, QList<obd::Message>> ElmJob::messagesById(const ElmResponse &r) const
{
    QMap<quint32, QList<obd::Message>> byId;
    if (r.ok()) {
        for (const obd::Message &m : obd::decodeMessages(r.lines, m_family))
            byId[m.id].append(m);
    }
    return byId;
}

void ElmJob::initAdapter(std::function<void(const QStringList &obdLines)> done)
{
    setStatus(tr("Inicijalizacija adaptera..."));

    QList<Step> steps;
    steps << Step{QStringLiteral("ATZ"), kResetTimeoutMs, [this](const ElmResponse &r) {
                      if (r.timedOut() || r.error == QLatin1String("NOT CONNECTED")) {
                          fail(tr("Adapter ne odgovara na ATZ."));
                          return;
                      }
                      for (const QString &line : r.lines) {
                          if (line.contains(QLatin1String("ELM"), Qt::CaseInsensitive))
                              m_elmVersion = line;
                      }
                  }};
    // Echo off, no linefeeds, spaces and headers on (the parser relies on
    // ATS1/ATH1), adaptive timing, automatic protocol search.
    for (const char *cmd : {"ATE0", "ATL0", "ATS1", "ATH1", "ATAT1", "ATSP0"})
        steps << Step{QString::fromLatin1(cmd), kDefaultTimeoutMs, {}};
    steps << Step{QStringLiteral("ATI"), kDefaultTimeoutMs, [this](const ElmResponse &r) {
                      if (m_elmVersion.isEmpty() && r.ok() && !r.lines.isEmpty())
                          m_elmVersion = r.lines.first();
                  }};
    steps << Step{QStringLiteral("ATRV"), kDefaultTimeoutMs, [this](const ElmResponse &r) {
                      if (r.ok() && !r.lines.isEmpty())
                          m_voltage = r.lines.first();
                      emit adapterInfoChanged();
                  }};

    auto obdLines = std::make_shared<QStringList>();
    steps << Step{QStringLiteral("0100"), kProtocolSearchTimeoutMs,
                  [this, obdLines](const ElmResponse &r) {
                      if (!r.ok()) {
                          fail(tr("Vozilo ne odgovara (%1). Je li kontakt uključen?")
                                   .arg(r.error));
                          return;
                      }
                      emit progressChanged(kProgressInit);
                      *obdLines = r.lines;
                  }};
    steps << Step{QStringLiteral("ATDPN"), kDefaultTimeoutMs, [this](const ElmResponse &r) {
                      if (r.ok() && !r.lines.isEmpty())
                          m_family = obd::familyFromDpn(r.lines.first());
                  }};
    steps << Step{QStringLiteral("ATDP"), kDefaultTimeoutMs, [this](const ElmResponse &r) {
                      if (r.ok() && !r.lines.isEmpty())
                          m_protocolName = r.lines.first();
                      emit adapterInfoChanged();
                  }};

    run(steps, [this, obdLines, done = std::move(done)] {
        if (m_family == ProtocolFamily::Unknown || m_family == ProtocolFamily::J1939) {
            fail(tr("Protokol nije podržan: %1").arg(m_protocolName));
            return;
        }
        emit progressChanged(kProgressProtocol);
        setStatus(tr("Protokol: %1").arg(m_protocolName));
        done(*obdLines);
    });
}
