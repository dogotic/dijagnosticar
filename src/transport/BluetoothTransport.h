#pragma once

#include "Transport.h"

#include <QBluetoothAddress>

class QBluetoothSocket;

// Classic Bluetooth (RFCOMM / Serial Port Profile), used by most ELM327 clones.
class BluetoothTransport : public Transport
{
    Q_OBJECT
public:
    explicit BluetoothTransport(const QBluetoothAddress &address, const QString &name = {},
                                QObject *parent = nullptr);
    ~BluetoothTransport() override;

    void open() override;
    void close() override;
    void write(const QByteArray &data) override;
    bool isOpen() const override;
    QString description() const override;

private:
    QBluetoothAddress m_address;
    QString m_name;
    QBluetoothSocket *m_socket = nullptr;
};
