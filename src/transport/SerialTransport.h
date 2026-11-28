#pragma once

#include "Transport.h"

class QSerialPort;

// USB/serial ELM327 on desktop (development and testing only).
class SerialTransport : public Transport
{
    Q_OBJECT
public:
    SerialTransport(const QString &portName, qint32 baudRate, QObject *parent = nullptr);
    ~SerialTransport() override;

    void open() override;
    void close() override;
    void write(const QByteArray &data) override;
    bool isOpen() const override;
    QString description() const override;

    static QStringList availablePorts();

private:
    QString m_portName;
    qint32 m_baudRate;
    QSerialPort *m_port = nullptr;
};
