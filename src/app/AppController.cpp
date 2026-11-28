#include "AppController.h"

#include "AndroidUtils.h"
#include "BondedDevices.h"
#include "diag/Dtc.h"
#include "diag/DtcReader.h"
#include "live/LiveMonitor.h"
#include "live/Pids.h"
#include "elm/Elm327.h"
#include "scan/EcuScanner.h"
#include "transport/BluetoothTransport.h"
#include "transport/EmulatorTransport.h"
#include "transport/TcpTransport.h"
#ifdef DIJAGNOSTICAR_HAVE_SERIALPORT
#include "transport/SerialTransport.h"
#endif

#include <QBluetoothAddress>
#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothDeviceInfo>
#include <QCoreApplication>
#include <QDateTime>
#include <QPermissions>
#include <QSettings>

namespace {
constexpr int kMaxLogLines = 2000;
const QString kLiveSelectionKey = QStringLiteral("live/selection");

QList<int> defaultLiveSelection()
{
    // RPM, speed, load, coolant, accelerator pedal, throttle, MAP, rail pressure, battery
    return {0x0C, 0x0D, 0x04, 0x05, 0x49, 0x11, 0x0B, 0x23, pids::kAdapterVoltage};
}
} // namespace

AppController::AppController(QObject *parent)
    : QObject(parent),
      m_elm(new Elm327(this)),
      m_scanner(new EcuScanner(m_elm, this)),
      m_dtcReader(new DtcReader(m_elm, this)),
      m_liveMonitor(new LiveMonitor(m_elm, this)),
      m_liveModel(new LiveDataModel(this)),
      m_ecuModel(new EcuListModel(this)),
      m_logModel(new QStringListModel(this))
{
    connect(m_elm, &Elm327::traffic, this, [this](const QString &dir, const QString &text) {
        appendLog(dir + QStringLiteral("  ") + text);
    });

    connectJob(m_scanner);
    connectJob(m_dtcReader);
    connect(m_scanner, &EcuScanner::ecusChanged, this,
            [this] { m_ecuModel->setEcus(m_scanner->ecus()); });
    connect(m_scanner, &EcuScanner::vehicleInfoChanged, this, &AppController::vehicleInfoChanged);
    connect(m_dtcReader, &DtcReader::resultsChanged, this, &AppController::rebuildDtcResults);

    connectJob(m_liveMonitor);
    connect(m_liveMonitor, &LiveMonitor::supportedChanged, this, [this] {
        const QList<int> supported = m_liveMonitor->supported();
        // Saved selection, limited to what this car supports; polling an
        // unsupported PID would only waste time on "NO DATA".
        QSet<int> selected;
        const QVariantList saved = QSettings().value(kLiveSelectionKey).toList();
        for (const QVariant &v : saved) {
            if (supported.contains(v.toInt()))
                selected.insert(v.toInt());
        }
        if (selected.isEmpty()) {
            for (int key : defaultLiveSelection()) {
                if (supported.contains(key))
                    selected.insert(key);
            }
        }
        m_liveModel->setSupported(supported, selected);
        m_liveMonitor->setSelection(m_liveModel->selectedKeys());
        emit liveStateChanged();
    });
    connect(m_liveMonitor, &LiveMonitor::valueUpdated, m_liveModel, &LiveDataModel::updateValue);
    connect(m_liveMonitor, &LiveMonitor::valueUnavailable, m_liveModel,
            &LiveDataModel::markUnavailable);
    connect(m_liveMonitor, &LiveMonitor::rateChanged, this, &AppController::liveStateChanged);
    connect(m_liveMonitor, &ElmJob::finished, this, [this] {
        setKeepScreenOn(false);
        emit liveStateChanged();
    });

    refreshSerialPorts();
    setStatus(tr("Nije spojeno."));
}

AppController::~AppController()
{
    if (m_transport)
        m_transport->disconnect(this);
}

// ---------------------------------------------------------------------------
// Properties
// ---------------------------------------------------------------------------

QString AppController::connectionDescription() const
{
    return m_transport ? m_transport->description() : QString();
}

bool AppController::discovering() const
{
    return m_discovery && m_discovery->isActive();
}

bool AppController::serialSupported() const
{
#ifdef DIJAGNOSTICAR_HAVE_SERIALPORT
    return true;
#else
    return false;
#endif
}

bool AppController::busy() const
{
    return m_scanner->isRunning() || m_dtcReader->isRunning() || m_liveMonitor->isRunning();
}

bool AppController::liveRunning() const { return m_liveMonitor->isRunning(); }
bool AppController::livePolling() const { return m_liveMonitor->isPolling(); }
double AppController::liveRate() const { return m_liveMonitor->rateHz(); }
QString AppController::liveTarget() const { return m_liveMonitor->targetAddress(); }
int AppController::liveUnknownCount() const { return m_liveMonitor->unknownSupportedCount(); }

bool AppController::scanning() const
{
    return m_scanner->isRunning();
}

bool AppController::dtcBusy() const
{
    return m_dtcReader->isRunning();
}

bool AppController::dtcHasResults() const
{
    return m_dtcReader->hasResults();
}

QString AppController::elmVersion() const { return m_lastJob ? m_lastJob->elmVersion() : QString(); }
QString AppController::protocolName() const { return m_lastJob ? m_lastJob->protocolName() : QString(); }
QString AppController::voltage() const { return m_lastJob ? m_lastJob->voltage() : QString(); }
QString AppController::vin() const { return m_scanner->vin(); }

void AppController::connectJob(ElmJob *job)
{
    connect(job, &ElmJob::statusChanged, this, &AppController::setStatus);
    connect(job, &ElmJob::adapterInfoChanged, this, [this, job] {
        if (job == m_lastJob)
            emit vehicleInfoChanged();
    });
    connect(job, &ElmJob::finished, this, [this](bool, const QString &message) {
        appendLog(QStringLiteral("--  ") + message);
        emit busyChanged();
    });
    if (job == m_scanner) {
        connect(job, &ElmJob::progressChanged, this, [this](double p) {
            m_progress = p;
            emit progressChanged();
        });
    }
}

bool AppController::canStartJob() const
{
    return m_state == ConnectionState::Connected && !busy();
}

// ---------------------------------------------------------------------------
// Device lists
// ---------------------------------------------------------------------------

void AppController::withBluetoothPermission(std::function<void()> action)
{
#if QT_CONFIG(permissions)
    QBluetoothPermission permission;
    permission.setCommunicationModes(QBluetoothPermission::Access);
    switch (qApp->checkPermission(permission)) {
    case Qt::PermissionStatus::Granted:
        action();
        return;
    case Qt::PermissionStatus::Denied:
        setStatus(tr("Bluetooth dozvola je odbijena. Omogući je u postavkama aplikacije."));
        return;
    case Qt::PermissionStatus::Undetermined:
        qApp->requestPermission(permission, this, [this, action](const QPermission &p) {
            if (p.status() == Qt::PermissionStatus::Granted)
                action();
            else
                setStatus(tr("Bluetooth dozvola je odbijena."));
        });
        return;
    }
#endif
    action();
}

void AppController::addBluetoothDevice(const QString &name, const QString &address)
{
    for (const QVariant &v : std::as_const(m_btDevices)) {
        if (v.toMap().value(QStringLiteral("address")).toString() == address)
            return;
    }
    m_btDevices.append(QVariantMap{
        {QStringLiteral("name"), name.isEmpty() ? tr("(bez imena)") : name},
        {QStringLiteral("address"), address},
    });
    emit bluetoothDevicesChanged();
}

void AppController::refreshBluetoothDevices()
{
    withBluetoothPermission([this] {
        m_btDevices.clear();
        emit bluetoothDevicesChanged();

        for (const BondedDevice &d : bondedBluetoothDevices())
            addBluetoothDevice(d.name, d.address);

        if (!m_discovery) {
            m_discovery = new QBluetoothDeviceDiscoveryAgent(this);
            connect(m_discovery, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered, this,
                    [this](const QBluetoothDeviceInfo &info) {
                        if (info.coreConfigurations()
                            & QBluetoothDeviceInfo::BaseRateCoreConfiguration)
                            addBluetoothDevice(info.name(), info.address().toString());
                    });
            connect(m_discovery, &QBluetoothDeviceDiscoveryAgent::finished, this,
                    &AppController::discoveringChanged);
            connect(m_discovery, &QBluetoothDeviceDiscoveryAgent::canceled, this,
                    &AppController::discoveringChanged);
            connect(m_discovery, &QBluetoothDeviceDiscoveryAgent::errorOccurred, this,
                    [this](QBluetoothDeviceDiscoveryAgent::Error) {
                        setStatus(tr("Bluetooth pretraga: %1").arg(m_discovery->errorString()));
                        emit discoveringChanged();
                    });
        }
        if (m_discovery->isActive())
            m_discovery->stop();
        m_discovery->start(QBluetoothDeviceDiscoveryAgent::ClassicMethod);
        emit discoveringChanged();
    });
}

void AppController::refreshSerialPorts()
{
#ifdef DIJAGNOSTICAR_HAVE_SERIALPORT
    m_serialPorts = SerialTransport::availablePorts();
    emit serialPortsChanged();
#endif
}

// ---------------------------------------------------------------------------
// Connection
// ---------------------------------------------------------------------------

void AppController::connectBluetooth(const QString &address, const QString &name)
{
    withBluetoothPermission([this, address, name] {
        // An active inquiry slows down or breaks RFCOMM connects on Android.
        if (m_discovery && m_discovery->isActive())
            m_discovery->stop();
        useTransport(new BluetoothTransport(QBluetoothAddress(address), name));
    });
}

void AppController::connectWifi(const QString &host, int port)
{
    useTransport(new TcpTransport(host, quint16(port)));
}

void AppController::connectSerial(const QString &port, int baudRate)
{
#ifdef DIJAGNOSTICAR_HAVE_SERIALPORT
    useTransport(new SerialTransport(port, baudRate));
#else
    Q_UNUSED(port)
    Q_UNUSED(baudRate)
#endif
}

void AppController::connectDemo()
{
    useTransport(new EmulatorTransport);
}

void AppController::disconnectAdapter()
{
    dropTransport(tr("Odspojeno."));
}

void AppController::useTransport(Transport *transport)
{
    dropTransport(QString());

    m_transport = transport;
    m_transport->setParent(this);

    connect(m_transport, &Transport::opened, this, [this] {
        m_elm->setTransport(m_transport);
        setState(ConnectionState::Connected);
        setStatus(tr("Spojeno: %1").arg(m_transport->description()));
        appendLog(QStringLiteral("--  ") + tr("Spojeno: %1").arg(m_transport->description()));
    });
    connect(m_transport, &Transport::errorOccurred, this, [this](const QString &message) {
        dropTransport(tr("Greška veze: %1").arg(message));
    });
    connect(m_transport, &Transport::closed, this,
            [this] { dropTransport(tr("Veza je prekinuta.")); });

    setState(ConnectionState::Connecting);
    setStatus(tr("Spajanje: %1...").arg(m_transport->description()));
    appendLog(QStringLiteral("--  ") + tr("Spajanje: %1").arg(m_transport->description()));
    m_transport->open();
}

void AppController::dropTransport(const QString &reason)
{
    if (!m_transport)
        return;

    Transport *transport = m_transport;
    m_transport = nullptr;
    transport->disconnect(this);

    const QString abortReason = reason.isEmpty() ? tr("Veza je prekinuta.") : reason;
    if (m_scanner->isRunning())
        m_scanner->abort(abortReason);
    if (m_dtcReader->isRunning())
        m_dtcReader->abort(abortReason);
    if (m_liveMonitor->isRunning())
        m_liveMonitor->abort(abortReason);
    m_elm->setTransport(nullptr);
    transport->close();
    transport->deleteLater();

    setState(ConnectionState::Disconnected);
    if (!reason.isEmpty()) {
        setStatus(reason);
        appendLog(QStringLiteral("--  ") + reason);
    }
}

// ---------------------------------------------------------------------------
// Scan
// ---------------------------------------------------------------------------

void AppController::startScan(bool deepScan, bool extendedRange)
{
    if (!canStartJob())
        return;
    m_lastJob = m_scanner;
    m_scanner->start(deepScan, extendedRange);
    emit busyChanged();
}

void AppController::cancelScan()
{
    m_scanner->cancel();
    setStatus(tr("Prekidanje..."));
}

// ---------------------------------------------------------------------------
// Trouble codes
// ---------------------------------------------------------------------------

void AppController::readDtcs()
{
    if (!canStartJob())
        return;
    m_lastJob = m_dtcReader;
    m_dtcReader->read();
    emit busyChanged();
}

void AppController::clearDtcs()
{
    if (!canStartJob())
        return;
    m_lastJob = m_dtcReader;
    appendLog(QStringLiteral("--  ") + tr("Brisanje grešaka (servis 04)"));
    m_dtcReader->clear();
    emit busyChanged();
}

// ---------------------------------------------------------------------------
// Live data
// ---------------------------------------------------------------------------

void AppController::startLive()
{
    if (!canStartJob())
        return;
    m_lastJob = m_liveMonitor;
    m_liveModel->setSupported({}, {});
    setKeepScreenOn(true);
    m_liveMonitor->start();
    emit busyChanged();
    emit liveStateChanged();
}

void AppController::stopLive()
{
    m_liveMonitor->cancel();
}

void AppController::setLiveSelected(int key, bool selected)
{
    m_liveModel->setSelected(key, selected);
    const QList<int> keys = m_liveModel->selectedKeys();
    m_liveMonitor->setSelection(keys);
    QVariantList saved;
    for (int k : keys)
        saved << k;
    QSettings().setValue(kLiveSelectionKey, saved);
}

void AppController::rebuildDtcResults()
{
    m_dtcResults.clear();
    for (const EcuDtcs &e : m_dtcReader->results()) {
        QVariantList codes;
        for (const DtcEntry &d : e.codes) {
            QString kindText;
            switch (d.kind) {
            case DtcEntry::Stored:
                kindText = tr("Zapisana");
                break;
            case DtcEntry::Pending:
                kindText = tr("Na čekanju");
                break;
            case DtcEntry::Permanent:
                kindText = tr("Trajna");
                break;
            }
            const bool manufacturer = dtc::isManufacturerSpecific(d.code);
            QString description = dtc::description(d.code);
            if (description.isEmpty())
                description = manufacturer ? tr("Specifično za proizvođača – opis nije dostupan")
                                           : tr("Opis nije dostupan");
            codes.append(QVariantMap{
                {QStringLiteral("code"), d.code},
                {QStringLiteral("kind"), int(d.kind)},
                {QStringLiteral("kindText"), kindText},
                {QStringLiteral("description"), description},
                {QStringLiteral("manufacturer"), manufacturer},
                {QStringLiteral("system"), dtc::systemName(d.code)},
            });
        }
        m_dtcResults.append(QVariantMap{
            {QStringLiteral("address"), e.address},
            {QStringLiteral("title"), e.hint.isEmpty() ? tr("ECU %1").arg(e.address) : e.hint},
            {QStringLiteral("milKnown"), e.milKnown},
            {QStringLiteral("milOn"), e.milOn},
            {QStringLiteral("confirmedCount"), e.confirmedCount},
            {QStringLiteral("codes"), codes},
        });
    }
    emit dtcResultsChanged();
}

// ---------------------------------------------------------------------------

void AppController::setState(ConnectionState state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit connectionStateChanged();
}

void AppController::setStatus(const QString &status)
{
    if (m_status == status)
        return;
    m_status = status;
    emit statusTextChanged();
}

void AppController::appendLog(const QString &line)
{
    const int row = m_logModel->rowCount();
    if (row >= kMaxLogLines)
        m_logModel->removeRows(0, row - kMaxLogLines + 1);
    const int insertAt = m_logModel->rowCount();
    m_logModel->insertRows(insertAt, 1);
    m_logModel->setData(m_logModel->index(insertAt),
                        QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz  "))
                            + line);
}

void AppController::clearLog()
{
    m_logModel->setStringList({});
}
