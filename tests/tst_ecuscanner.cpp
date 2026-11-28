#include "elm/Elm327.h"
#include "scan/EcuScanner.h"
#include "transport/EmulatorTransport.h"

#include <QSignalSpy>
#include <QTest>

class TestEcuScanner : public QObject
{
    Q_OBJECT

    struct Rig
    {
        EmulatorTransport transport{nullptr, 0};
        Elm327 elm;
        EcuScanner scanner{&elm};

        Rig()
        {
            QSignalSpy opened(&transport, &Transport::opened);
            transport.open();
            opened.wait(1000);
            elm.setTransport(&transport);
        }
    };

    static const EcuInfo *find(const EcuList &ecus, quint32 responseId)
    {
        for (const EcuInfo &e : ecus) {
            if (e.responseId == responseId)
                return &e;
        }
        return nullptr;
    }

private slots:
    void obdOnly()
    {
        Rig rig;
        QSignalSpy finished(&rig.scanner, &EcuScanner::finished);
        rig.scanner.start(false);
        QVERIFY(finished.wait(10000));
        QVERIFY2(finished.at(0).at(0).toBool(), qPrintable(finished.at(0).at(1).toString()));

        QCOMPARE(rig.scanner.elmVersion(), QStringLiteral("ELM327 v1.5"));
        QCOMPARE(rig.scanner.family(), obd::ProtocolFamily::Can11);
        QCOMPARE(rig.scanner.vin(), QStringLiteral("VF1EMUL4T0R000001"));

        const EcuList &ecus = rig.scanner.ecus();
        QCOMPARE(ecus.size(), 2);
        const EcuInfo *ecm = find(ecus, 0x7E8);
        QVERIFY(ecm);
        QCOMPARE(ecm->requestAddress, QStringLiteral("7E0"));
        QCOMPARE(ecm->name, QStringLiteral("ECM-EngineControl"));
        QCOMPARE(ecm->supportedPids0120, 12); // 11 PIDs in 01-1F + the "0120 exists" bit
        QVERIFY(find(ecus, 0x7E9));
    }

    void deepScanFindsUdsOnlyModules()
    {
        Rig rig;
        QSignalSpy finished(&rig.scanner, &EcuScanner::finished);
        rig.scanner.start(true);
        QVERIFY(finished.wait(60000));
        QVERIFY2(finished.at(0).at(0).toBool(), qPrintable(finished.at(0).at(1).toString()));

        const EcuList &ecus = rig.scanner.ecus();
        QCOMPARE(ecus.size(), 6);

        const EcuInfo *ecm = find(ecus, 0x7E8);
        QVERIFY(ecm);
        QCOMPARE(int(ecm->sources), int(EcuInfo::Obd | EcuInfo::UdsProbe));

        const EcuInfo *abs = find(ecus, 0x77D);
        QVERIFY(abs);
        QCOMPARE(abs->requestAddress, QStringLiteral("713"));
        QCOMPARE(int(abs->sources), int(EcuInfo::UdsProbe));
        QCOMPARE(abs->udsReply, QStringLiteral("50 01 00 32 01 F4"));

        const EcuInfo *body = find(ecus, 0x768);
        QVERIFY(body);
        QCOMPARE(body->udsReply, QStringLiteral("7F 10 22"));

        QVERIFY(!find(ecus, 0x688)); // 6xx is outside the standard range
    }

    void extendedRangeFindsPsaStyleModule()
    {
        Rig rig;
        QSignalSpy finished(&rig.scanner, &EcuScanner::finished);
        rig.scanner.start(true, true);
        QVERIFY(finished.wait(60000));
        QVERIFY2(finished.at(0).at(0).toBool(), qPrintable(finished.at(0).at(1).toString()));

        const EcuList &ecus = rig.scanner.ecus();
        QCOMPARE(ecus.size(), 7);
        const EcuInfo *psa = find(ecus, 0x688);
        QVERIFY(psa);
        QCOMPARE(psa->requestAddress, QStringLiteral("6A8"));
        QCOMPARE(psa->udsReply, QStringLiteral("7F 10 12"));
    }

    void cancelDuringDeepScanRestoresAdapter()
    {
        Rig rig;
        QSignalSpy finished(&rig.scanner, &EcuScanner::finished);
        QStringList sent;
        connect(&rig.elm, &Elm327::traffic, this, [&sent](const QString &dir, const QString &t) {
            if (dir == QLatin1String("TX"))
                sent << t;
        });
        connect(&rig.scanner, &EcuScanner::statusChanged, this, [&rig](const QString &s) {
            if (s.contains(QLatin1String("(20/")))
                rig.scanner.cancel();
        });
        rig.scanner.start(true);
        QVERIFY(finished.wait(60000));
        QCOMPARE(finished.at(0).at(0).toBool(), false);
        QVERIFY(!rig.scanner.isRunning());
        QCOMPARE(sent.last(), QStringLiteral("ATSH 7DF"));
        QVERIFY(sent.contains(QStringLiteral("ATCRA")));
    }

    void noAdapter()
    {
        EmulatorTransport transport{nullptr, 0};
        Elm327 elm;
        elm.setTransport(&transport); // never opened
        EcuScanner scanner(&elm);
        QSignalSpy finished(&scanner, &EcuScanner::finished);
        scanner.start(false);
        QTRY_COMPARE(finished.count(), 1); // may fail synchronously
        QCOMPARE(finished.at(0).at(0).toBool(), false);
    }
};

QTEST_GUILESS_MAIN(TestEcuScanner)
#include "tst_ecuscanner.moc"
