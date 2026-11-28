#pragma once

#include "Transport.h"

class QTcpSocket;

// Wi-Fi ELM327 adapters: plain TCP, usually 192.168.0.10:35000.
class TcpTransport : public Transport
{
    Q_OBJECT
public:
    TcpTransport(const QString &host, quint16 port, QObject *parent = nullptr);
    ~TcpTransport() override;

    void open() override;
    void close() override;
    void write(const QByteArray &data) override;
    bool isOpen() const override;
    QString description() const override;

private:
    QString m_host;
    quint16 m_port;
    QTcpSocket *m_socket = nullptr;
};
