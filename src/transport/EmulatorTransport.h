#pragma once

#include "Transport.h"

#include <QElapsedTimer>
#include <QList>

// Simulated ELM327 v1.5 connected to a car on ISO 15765-4 CAN 11-bit/500k.
// Used for the "Demo" connection in the app and in the unit tests, so the
// scanner can be exercised without a car.
//
// Simulated vehicle: engine (7E0/7E8) and gearbox (7E1/7E9) answer OBD-II;
// ABS (713/77D), dashboard (714/77E) and airbag (715/77F) only answer UDS;
// a body module (760/768) answers 10 01 negatively (7F 10 22); a PSA-style
// KWP2000 module (6A8/688) is only found by the extended 600-7FF deep scan.
//
// Trouble codes: the engine has stored P0401 P2002 P1351 (MIL on), pending
// P0087 and permanent P0401; the gearbox has stored U0100. Service 04 clears
// stored and pending codes (permanent ones stay, as in a real car).
//
// Live data: the engine supports a diesel-like set of service 01 PIDs whose
// values change over time (RPM, speed, load, rail pressure, ...).
class EmulatorTransport : public Transport
{
    Q_OBJECT
public:
    explicit EmulatorTransport(QObject *parent = nullptr, int replyDelayMs = 20);

    void open() override;
    void close() override;
    void write(const QByteArray &data) override;
    bool isOpen() const override { return m_open; }
    QString description() const override { return QStringLiteral("Demo (simulirani auto)"); }

    struct SimEcu
    {
        quint32 requestId;
        quint32 responseId;
        bool obd;
        QList<quint8> pids; // supported service 01 PIDs (range markers are derived)
        QByteArray name;     // 20 bytes, Mode 09 PID 0A
        QByteArray vin;      // 17 bytes or empty
        QByteArray reply1001;
        QList<quint16> stored = {};
        QList<quint16> pending = {};
        QList<quint16> permanent = {};
    };

private:
    QString handleCommand(const QString &command);
    QString handleAt(const QString &at);
    QString handleObd(const QByteArray &request);
    QByteArray serviceReply(SimEcu &ecu, const QByteArray &request, bool functional);
    QByteArray pidBitmap(const SimEcu &ecu, quint8 base) const;
    QByteArray pidValue(quint8 pid) const;
    QStringList isoTpFrames(quint32 id, const QByteArray &payload) const;
    QString formatFrame(quint32 id, const QByteArray &bytes) const;
    void resetState();

    bool m_open = false;
    int m_delayMs;
    QElapsedTimer m_clock; // drives the simulated live values
    QByteArray m_rx;
    QList<SimEcu> m_ecus;

    bool m_echo = true;
    bool m_headers = false;
    bool m_spaces = true;
    bool m_protocolFound = false;
    quint32 m_header = 0x7DF;
    quint32 m_filter = 0x7E8;
    quint32 m_mask = 0x7F8;
};
