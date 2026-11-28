#include "BluetoothTransport.h"

#include <QBluetoothSocket>
#include <QBluetoothUuid>

BluetoothTransport::BluetoothTransport(const QBluetoothAddress &address, const QString &name,
                                       QObject *parent)
    : Transport(parent), m_address(address), m_name(name)
{
}

BluetoothTransport::~BluetoothTransport()
{
    close();
}

void BluetoothTransport::open()
{
    if (m_socket)
        return;

    m_socket = new QBluetoothSocket(QBluetoothServiceInfo::RfcommProtocol, this);

    connect(m_socket, &QBluetoothSocket::connected, this, &Transport::opened);
    connect(m_socket, &QBluetoothSocket::disconnected, this, &Transport::closed);
    connect(m_socket, &QBluetoothSocket::readyRead, this, [this] {
        emit dataReceived(m_socket->readAll());
    });
    connect(m_socket, &QBluetoothSocket::errorOccurred, this,
            [this](QBluetoothSocket::SocketError) { emit errorOccurred(m_socket->errorString()); });

    m_socket->connectToService(m_address,
                               QBluetoothUuid(QBluetoothUuid::ServiceClassUuid::SerialPort));
}

void BluetoothTransport::close()
{
    if (!m_socket)
        return;
    QBluetoothSocket *socket = m_socket;
    m_socket = nullptr;
    socket->disconnect(this);
    socket->abort();
    socket->deleteLater();
    emit closed();
}

void BluetoothTransport::write(const QByteArray &data)
{
    if (m_socket)
        m_socket->write(data);
}

bool BluetoothTransport::isOpen() const
{
    return m_socket && m_socket->state() == QBluetoothSocket::SocketState::ConnectedState;
}

QString BluetoothTransport::description() const
{
    const QString addr = m_address.toString();
    return m_name.isEmpty() ? QStringLiteral("Bluetooth %1").arg(addr)
                            : QStringLiteral("Bluetooth %1 (%2)").arg(m_name, addr);
}
