#include "SerialTransport.h"

#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTimer>

SerialTransport::SerialTransport(const QString &portName, qint32 baudRate, QObject *parent)
    : Transport(parent), m_portName(portName), m_baudRate(baudRate)
{
}

SerialTransport::~SerialTransport()
{
    close();
}

void SerialTransport::open()
{
    if (m_port)
        return;

    m_port = new QSerialPort(m_portName, this);
    m_port->setBaudRate(m_baudRate);
    connect(m_port, &QSerialPort::readyRead, this, [this] { emit dataReceived(m_port->readAll()); });
    connect(m_port, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
        if (e != QSerialPort::NoError)
            emit errorOccurred(m_port->errorString());
    });

    if (!m_port->open(QIODevice::ReadWrite)) {
        const QString err = m_port->errorString();
        m_port->deleteLater();
        m_port = nullptr;
        // Report asynchronously, like the network transports do.
        QTimer::singleShot(0, this, [this, err] { emit errorOccurred(err); });
        return;
    }
    QTimer::singleShot(0, this, &Transport::opened);
}

void SerialTransport::close()
{
    if (!m_port)
        return;
    QSerialPort *port = m_port;
    m_port = nullptr;
    port->disconnect(this);
    port->close();
    port->deleteLater();
    emit closed();
}

void SerialTransport::write(const QByteArray &data)
{
    if (m_port)
        m_port->write(data);
}

bool SerialTransport::isOpen() const
{
    return m_port && m_port->isOpen();
}

QString SerialTransport::description() const
{
    return QStringLiteral("Serijski %1 @ %2").arg(m_portName).arg(m_baudRate);
}

QStringList SerialTransport::availablePorts()
{
    QStringList names;
    for (const QSerialPortInfo &info : QSerialPortInfo::availablePorts())
        names << info.portName();
    return names;
}
