#include "elm/Elm327.h"
#include "live/LiveMonitor.h"
#include "live/Pids.h"
#include "transport/EmulatorTransport.h"

#include <QSignalSpy>
#include <QTest>

class TestLive : public QObject
{
    Q_OBJECT

    static double decode(int pid, const QByteArray &hex)
    {
        const pids::PidDef *def = pids::find(pid);
        Q_ASSERT(def);
        return def->decode(QByteArray::fromHex(hex));
    }

private slots:
    void formulas()
    {
        QCOMPARE(decode(0x0C, "1AF8"), 1726.0);       // (0x1A*256 + 0xF8) / 4
        QCOMPARE(decode(0x0D, "3C"), 60.0);
        QCOMPARE(decode(0x05, "7B"), 83.0);            // 123 - 40
        QCOMPARE(decode(0x11, "FF"), 100.0);
        QCOMPARE(decode(0x10, "0190"), 4.0);           // 400 / 100 g/s
        QCOMPARE(decode(0x23, "0BB8"), 300.0);         // 3000 * 10 kPa = 300 bar
        QCOMPARE(decode(0x42, "3714"), 14.1);          // 14100 mV
        QCOMPARE(decode(0x06, "80"), 0.0);             // fuel trim centre
        QCOMPARE(decode(0x62, "7D"), 0.0);             // torque 125 - 125
    }

    void supportedBitmap()
    {
        // 01 00 -> BE 1F A8 13 (a common example from SAE J1979)
        const QList<int> pids = pids::decodeSupported(0x00, QByteArray::fromHex("BE1FA813"));
        QCOMPARE(pids, QList<int>({0x01, 0x03, 0x04, 0x05, 0x06, 0x07, 0x0C, 0x0D, 0x0E, 0x0F,
                                   0x10, 0x11, 0x13, 0x15, 0x1C, 0x1F, 0x20}));
        QCOMPARE(pids::decodeSupported(0x40, QByteArray::fromHex("40000000")), QList<int>({0x42}));
    }

    void discoversAndPollsEngine()
    {
        EmulatorTransport transport{nullptr, 0};
        Elm327 elm;
        LiveMonitor monitor(&elm);
        QSignalSpy opened(&transport, &Transport::opened);
        transport.open();
        QVERIFY(opened.wait(1000));
        elm.setTransport(&transport);

        QSignalSpy supported(&monitor, &LiveMonitor::supportedChanged);
        QMap<int, double> values;
        connect(&monitor, &LiveMonitor::valueUpdated, this,
                [&values](int key, double v) { values[key] = v; });

        monitor.setSelection({0x0C, 0x0D, 0x05, 0x23, 0x42, pids::kAdapterVoltage});
        monitor.start();

        // Discovery walks 01 00 -> 01 20 -> 01 40 and picks the engine (most PIDs).
        QTRY_VERIFY(monitor.isPolling());
        QCOMPARE(monitor.targetAddress(), QStringLiteral("7E8"));
        const QList<int> s = monitor.supported();
        for (int pid : {0x04, 0x05, 0x0C, 0x0D, 0x23, 0x31, 0x42, 0x46, 0x49})
            QVERIFY2(s.contains(pid), qPrintable(QString::number(pid, 16)));
        QVERIFY(s.contains(pids::kAdapterVoltage));
        QVERIFY(!s.contains(0x20));
        QCOMPARE(monitor.unknownSupportedCount(), 2); // 0x01 (monitor status), 0x1C (OBD standard)

        QTRY_COMPARE(values.size(), 6);
        QVERIFY(values[0x0C] >= 800 && values[0x0C] <= 2800);
        QVERIFY(values[0x0D] >= 10 && values[0x0D] <= 90);
        QVERIFY(values[0x23] >= 300 && values[0x23] <= 800);
        QCOMPARE(values[0x42], 14.1);
        QCOMPARE(values[pids::kAdapterVoltage], 12.6);

        QSignalSpy finished(&monitor, &ElmJob::finished);
        monitor.cancel();
        QVERIFY(finished.wait(2000));
        QVERIFY(finished.at(0).at(0).toBool());
        QVERIFY(!monitor.isRunning());
    }
};

QTEST_GUILESS_MAIN(TestLive)
#include "tst_live.moc"
