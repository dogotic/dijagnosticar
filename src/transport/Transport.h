#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

// Byte pipe to an ELM327 adapter (Bluetooth SPP, Wi-Fi TCP, serial, emulator).
// Implementations emit opened() once writes are possible, and dataReceived()
// for every chunk read. They know nothing about the ELM327 protocol.
class Transport : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    ~Transport() override = default;

    virtual void open() = 0;
    virtual void close() = 0;
    virtual void write(const QByteArray &data) = 0;
    virtual bool isOpen() const = 0;
    virtual QString description() const = 0;

signals:
    void opened();
    void closed();
    void dataReceived(const QByteArray &data);
    void errorOccurred(const QString &message);
};
