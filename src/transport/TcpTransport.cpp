#include "TcpTransport.h"

#include <QTcpSocket>

TcpTransport::TcpTransport(const QString &host, quint16 port, QObject *parent)
    : Transport(parent), m_host(host), m_port(port)
{
}

TcpTransport::~TcpTransport()
{
    close();
}

void TcpTransport::open()
{
    if (m_socket)
        return;

    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::connected, this, [this] {
        // ELM327 traffic is many tiny request/response pairs; avoid Nagle delays.
        m_socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
        emit opened();
    });
    connect(m_socket, &QTcpSocket::disconnected, this, &Transport::closed);
    connect(m_socket, &QTcpSocket::readyRead, this, [this] {
        emit dataReceived(m_socket->readAll());
    });
    connect(m_socket, &QTcpSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError) { emit errorOccurred(m_socket->errorString()); });

    m_socket->connectToHost(m_host, m_port);
}

void TcpTransport::close()
{
    if (!m_socket)
        return;
    QTcpSocket *socket = m_socket;
    m_socket = nullptr;
    socket->disconnect(this);
    socket->abort();
    socket->deleteLater();
    emit closed();
}

void TcpTransport::write(const QByteArray &data)
{
    if (m_socket)
        m_socket->write(data);
}

bool TcpTransport::isOpen() const
{
    return m_socket && m_socket->state() == QAbstractSocket::ConnectedState;
}

QString TcpTransport::description() const
{
    return QStringLiteral("Wi-Fi %1:%2").arg(m_host).arg(m_port);
}
