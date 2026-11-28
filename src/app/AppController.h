#pragma once

#include "EcuListModel.h"
#include "LiveDataModel.h"

#include <QObject>
#include <QStringListModel>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <functional>

class Transport;
class Elm327;
class EcuScanner;
class DtcReader;
class LiveMonitor;
class ElmJob;
class QBluetoothDeviceDiscoveryAgent;

// The single object the QML UI talks to: owns the transport, the ELM327
// layer and the scanner, and exposes their state as properties.
class AppController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(ConnectionState connectionState READ connectionState NOTIFY connectionStateChanged)
    Q_PROPERTY(QString connectionDescription READ connectionDescription NOTIFY connectionStateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)

    Q_PROPERTY(QVariantList bluetoothDevices READ bluetoothDevices NOTIFY bluetoothDevicesChanged)
    Q_PROPERTY(bool discovering READ discovering NOTIFY discoveringChanged)
    Q_PROPERTY(bool serialSupported READ serialSupported CONSTANT)
    Q_PROPERTY(QStringList serialPorts READ serialPorts NOTIFY serialPortsChanged)

    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged) // any job talking to the car
    Q_PROPERTY(bool scanning READ scanning NOTIFY busyChanged)
    Q_PROPERTY(bool dtcBusy READ dtcBusy NOTIFY busyChanged)
    Q_PROPERTY(bool liveRunning READ liveRunning NOTIFY busyChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString elmVersion READ elmVersion NOTIFY vehicleInfoChanged)
    Q_PROPERTY(QString protocolName READ protocolName NOTIFY vehicleInfoChanged)
    Q_PROPERTY(QString voltage READ voltage NOTIFY vehicleInfoChanged)
    Q_PROPERTY(QString vin READ vin NOTIFY vehicleInfoChanged)

    // [{address, title, milKnown, milOn, confirmedCount,
    //   codes: [{code, kind, kindText, description, manufacturer, system}]}]
    Q_PROPERTY(QVariantList dtcResults READ dtcResults NOTIFY dtcResultsChanged)
    Q_PROPERTY(bool dtcHasResults READ dtcHasResults NOTIFY dtcResultsChanged)

    Q_PROPERTY(LiveDataModel *liveModel READ liveModel CONSTANT)
    Q_PROPERTY(bool livePolling READ livePolling NOTIFY liveStateChanged)
    Q_PROPERTY(double liveRate READ liveRate NOTIFY liveStateChanged)
    Q_PROPERTY(QString liveTarget READ liveTarget NOTIFY liveStateChanged)
    Q_PROPERTY(int liveUnknownCount READ liveUnknownCount NOTIFY liveStateChanged)

    Q_PROPERTY(EcuListModel *ecuModel READ ecuModel CONSTANT)
    Q_PROPERTY(QAbstractItemModel *logModel READ logModel CONSTANT)

public:
    enum class ConnectionState { Disconnected, Connecting, Connected };
    Q_ENUM(ConnectionState)

    explicit AppController(QObject *parent = nullptr);
    ~AppController() override;

    ConnectionState connectionState() const { return m_state; }
    QString connectionDescription() const;
    QString statusText() const { return m_status; }

    QVariantList bluetoothDevices() const { return m_btDevices; }
    bool discovering() const;
    bool serialSupported() const;
    QStringList serialPorts() const { return m_serialPorts; }

    bool busy() const;
    bool scanning() const;
    bool dtcBusy() const;
    QVariantList dtcResults() const { return m_dtcResults; }
    bool dtcHasResults() const;

    bool liveRunning() const;
    bool livePolling() const;
    double liveRate() const;
    QString liveTarget() const;
    int liveUnknownCount() const;
    LiveDataModel *liveModel() const { return m_liveModel; }
    double progress() const { return m_progress; }
    QString elmVersion() const;
    QString protocolName() const;
    QString voltage() const;
    QString vin() const;

    EcuListModel *ecuModel() const { return m_ecuModel; }
    QAbstractItemModel *logModel() const { return m_logModel; }

    Q_INVOKABLE void refreshBluetoothDevices();
    Q_INVOKABLE void refreshSerialPorts();
    Q_INVOKABLE void connectBluetooth(const QString &address, const QString &name);
    Q_INVOKABLE void connectWifi(const QString &host, int port);
    Q_INVOKABLE void connectSerial(const QString &port, int baudRate);
    Q_INVOKABLE void connectDemo();
    Q_INVOKABLE void disconnectAdapter();
    Q_INVOKABLE void startScan(bool deepScan, bool extendedRange);
    Q_INVOKABLE void cancelScan();
    Q_INVOKABLE void readDtcs();
    Q_INVOKABLE void clearDtcs();
    Q_INVOKABLE void startLive();
    Q_INVOKABLE void stopLive();
    Q_INVOKABLE void setLiveSelected(int key, bool selected);
    Q_INVOKABLE void clearLog();

signals:
    void connectionStateChanged();
    void statusTextChanged();
    void bluetoothDevicesChanged();
    void discoveringChanged();
    void serialPortsChanged();
    void busyChanged();
    void dtcResultsChanged();
    void liveStateChanged();
    void progressChanged();
    void vehicleInfoChanged();

private:
    void useTransport(Transport *transport);
    void dropTransport(const QString &reason);
    void setState(ConnectionState state);
    void setStatus(const QString &status);
    void appendLog(const QString &line);
    void addBluetoothDevice(const QString &name, const QString &address);
    void withBluetoothPermission(std::function<void()> action);
    void connectJob(ElmJob *job);
    bool canStartJob() const;
    void rebuildDtcResults();

    ConnectionState m_state = ConnectionState::Disconnected;
    QString m_status;
    double m_progress = 0.0;

    Transport *m_transport = nullptr;
    Elm327 *m_elm = nullptr;
    EcuScanner *m_scanner = nullptr;
    DtcReader *m_dtcReader = nullptr;
    LiveMonitor *m_liveMonitor = nullptr;
    LiveDataModel *m_liveModel = nullptr;
    ElmJob *m_lastJob = nullptr; // source of the adapter info shown in the UI
    QVariantList m_dtcResults;
    QBluetoothDeviceDiscoveryAgent *m_discovery = nullptr;

    QVariantList m_btDevices;
    QStringList m_serialPorts;
    EcuListModel *m_ecuModel = nullptr;
    QStringListModel *m_logModel = nullptr;
};
