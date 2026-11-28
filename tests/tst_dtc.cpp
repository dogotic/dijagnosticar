#include "diag/Dtc.h"
#include "diag/DtcReader.h"
#include "elm/Elm327.h"
#include "transport/EmulatorTransport.h"

#include <QSignalSpy>
#include <QTest>

using obd::ProtocolFamily;

class TestDtc : public QObject
{
    Q_OBJECT

    struct Rig
    {
        EmulatorTransport transport{nullptr, 0};
        Elm327 elm;
        DtcReader reader{&elm};

        Rig()
        {
            QSignalSpy opened(&transport, &Transport::opened);
            transport.open();
            opened.wait(1000);
            elm.setTransport(&transport);
        }

        bool runToEnd()
        {
            QSignalSpy finished(&reader, &ElmJob::finished);
            if (!finished.wait(10000))
                return false;
            if (!finished.at(0).at(0).toBool())
                qWarning() << finished.at(0).at(1).toString();
            return finished.at(0).at(0).toBool();
        }
    };

    static const EcuDtcs *find(const QList<EcuDtcs> &list, quint32 id)
    {
        for (const EcuDtcs &e : list) {
            if (e.responseId == id)
                return &e;
        }
        return nullptr;
    }

    static QStringList codesOf(const EcuDtcs &e, DtcEntry::Kind kind)
    {
        QStringList out;
        for (const DtcEntry &d : e.codes) {
            if (d.kind == kind)
                out << d.code;
        }
        return out;
    }

private slots:
    void decode_data()
    {
        QTest::addColumn<int>("a");
        QTest::addColumn<int>("b");
        QTest::addColumn<QString>("code");
        QTest::newRow("P0133") << 0x01 << 0x33 << "P0133";
        QTest::newRow("P0401") << 0x04 << 0x01 << "P0401";
        QTest::newRow("P1351") << 0x13 << 0x51 << "P1351";
        QTest::newRow("P242F") << 0x24 << 0x2F << "P242F";
        QTest::newRow("C0035") << 0x40 << 0x35 << "C0035";
        QTest::newRow("B1234") << 0x92 << 0x34 << "B1234";
        QTest::newRow("U0100") << 0xC1 << 0x00 << "U0100";
    }
    void decode()
    {
        QFETCH(int, a);
        QFETCH(int, b);
        QFETCH(QString, code);
        QCOMPARE(dtc::decode(quint8(a), quint8(b)), code);
    }

    void parseCanWithCount()
    {
        // 43 02 04 01 20 02, plus a "43 00" from a second ECU
        const auto msgs = obd::decodeMessages({"7E8 06 43 02 04 01 20 02"}, ProtocolFamily::Can11);
        QCOMPARE(dtc::parseResponse(msgs, 0x43, true), QStringList({"P0401", "P2002"}));
        const auto none = obd::decodeMessages({"7E9 02 43 00"}, ProtocolFamily::Can11);
        QVERIFY(dtc::parseResponse(none, 0x43, true).isEmpty());
    }

    void parseKLineThreeSlotsPerMessage()
    {
        const QStringList lines = {"48 6B 10 43 04 01 20 02 13 51 AA",
                                   "48 6B 10 43 00 87 00 00 00 00 BB"};
        const auto msgs = obd::decodeMessages(lines, ProtocolFamily::Iso9141);
        QCOMPARE(dtc::parseResponse(msgs, 0x43, false),
                 QStringList({"P0401", "P2002", "P1351", "P0087"}));
    }

    void manufacturerSpecific()
    {
        QVERIFY(!dtc::isManufacturerSpecific("P0401"));
        QVERIFY(!dtc::isManufacturerSpecific("P2002"));
        QVERIFY(dtc::isManufacturerSpecific("P1351"));
        QVERIFY(dtc::isManufacturerSpecific("P3000"));
        QVERIFY(!dtc::isManufacturerSpecific("P3400"));
        QVERIFY(dtc::isManufacturerSpecific("B1234"));
        QVERIFY(!dtc::isManufacturerSpecific("U0100"));
        QVERIFY(!dtc::description("P0401").isEmpty());
        QVERIFY(dtc::description("P1351").isEmpty());
    }

    void readFromEmulator()
    {
        Rig rig;
        rig.reader.read();
        QVERIFY(rig.runToEnd());

        const auto &results = rig.reader.results();
        QCOMPARE(results.size(), 2);

        const EcuDtcs *ecm = find(results, 0x7E8);
        QVERIFY(ecm);
        QVERIFY(ecm->milKnown);
        QVERIFY(ecm->milOn);
        QCOMPARE(ecm->confirmedCount, 3);
        QCOMPARE(codesOf(*ecm, DtcEntry::Stored), QStringList({"P0401", "P2002", "P1351"}));
        QCOMPARE(codesOf(*ecm, DtcEntry::Pending), QStringList({"P0087"}));
        QCOMPARE(codesOf(*ecm, DtcEntry::Permanent), QStringList({"P0401"}));

        const EcuDtcs *tcm = find(results, 0x7E9);
        QVERIFY(tcm);
        QCOMPARE(codesOf(*tcm, DtcEntry::Stored), QStringList({"U0100"}));
    }

    void clearThenReread()
    {
        Rig rig;
        rig.reader.clear();
        QVERIFY(rig.runToEnd());

        const EcuDtcs *ecm = find(rig.reader.results(), 0x7E8);
        QVERIFY(ecm);
        QVERIFY(!ecm->milOn);
        QCOMPARE(ecm->confirmedCount, 0);
        QVERIFY(codesOf(*ecm, DtcEntry::Stored).isEmpty());
        QVERIFY(codesOf(*ecm, DtcEntry::Pending).isEmpty());
        // Permanent codes survive service 04.
        QCOMPARE(codesOf(*ecm, DtcEntry::Permanent), QStringList({"P0401"}));
    }
};

QTEST_GUILESS_MAIN(TestDtc)
#include "tst_dtc.moc"
