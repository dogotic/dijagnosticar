#include "elm/Elm327.h"
#include "elm/ObdMessages.h"

#include <QTest>

using namespace obd;

class TestObdMessages : public QObject
{
    Q_OBJECT
private slots:
    void familyFromDpn_data()
    {
        QTest::addColumn<QString>("dpn");
        QTest::addColumn<int>("family");
        QTest::newRow("auto can11") << "A6" << int(ProtocolFamily::Can11);
        QTest::newRow("can11 250k") << "8" << int(ProtocolFamily::Can11);
        QTest::newRow("can29") << "A7" << int(ProtocolFamily::Can29);
        QTest::newRow("j1850") << "1" << int(ProtocolFamily::J1850);
        QTest::newRow("iso9141") << "A3" << int(ProtocolFamily::Iso9141);
        QTest::newRow("kwp fast") << "5" << int(ProtocolFamily::Kwp2000);
        QTest::newRow("garbage") << "?" << int(ProtocolFamily::Unknown);
    }
    void familyFromDpn()
    {
        QFETCH(QString, dpn);
        QFETCH(int, family);
        QCOMPARE(int(obd::familyFromDpn(dpn)), family);
    }

    void can11SingleFramesFromTwoEcus()
    {
        const QStringList lines = {"7E8 06 41 00 BE 3E A8 13 00", "7E9 06 41 00 80 00 00 01 00"};
        const auto msgs = decodeMessages(lines, ProtocolFamily::Can11);
        QCOMPARE(msgs.size(), 2);
        QCOMPARE(msgs[0].id, 0x7E8u);
        QCOMPARE(msgs[0].data, QByteArray::fromHex("4100BE3EA813"));
        QCOMPARE(msgs[1].id, 0x7E9u);
    }

    void can11MultiFrameVin()
    {
        const QStringList lines = {
            "7E8 10 14 49 02 01 31 44 34",
            "7E8 21 47 50 30 30 52 35 35",
            "7E8 22 42 31 32 33 34 35 36",
        };
        const auto msgs = decodeMessages(lines, ProtocolFamily::Can11);
        QCOMPARE(msgs.size(), 1);
        QCOMPARE(msgs[0].data.size(), 0x14);
        QCOMPARE(decodeVin(msgs), QStringLiteral("1D4GP00R55B123456"));
    }

    void can11InterleavedMultiFrame()
    {
        const QStringList lines = {
            "7E8 10 08 49 0A 01 41 42 43",
            "7E9 10 08 49 0A 01 58 59 5A",
            "7E9 21 44 45 00 00 00 00 00",
            "7E8 21 44 45 00 00 00 00 00",
        };
        const auto msgs = decodeMessages(lines, ProtocolFamily::Can11);
        QCOMPARE(msgs.size(), 2);
        QCOMPARE(msgs[0].id, 0x7E9u);
        QCOMPARE(decodeEcuName({msgs[0]}), QStringLiteral("XYZDE"));
        QCOMPARE(decodeEcuName({msgs[1]}), QStringLiteral("ABCDE"));
    }

    void can29Spaced()
    {
        const QStringList lines = {"18 DA F1 10 06 41 00 BE 3E A8 13", "18DAF11A 03 7F 10 11"};
        const auto msgs = decodeMessages(lines, ProtocolFamily::Can29);
        QCOMPARE(msgs.size(), 2);
        QCOMPARE(msgs[0].id, 0x18DAF110u);
        QCOMPARE(msgs[1].id, 0x18DAF11Au);
        QCOMPARE(msgs[1].data, QByteArray::fromHex("7F1011"));
        QCOMPARE(formatId(msgs[0].id, ProtocolFamily::Can29), QStringLiteral("18DAF110"));
    }

    void j1850SourceAddressAndChecksum()
    {
        const QStringList lines = {"48 6B 10 41 00 BE 1F B8 10 AA", "48 6B 18 41 00 80 00 00 00 CC"};
        const auto msgs = decodeMessages(lines, ProtocolFamily::J1850);
        QCOMPARE(msgs.size(), 2);
        QCOMPARE(msgs[0].id, 0x10u);
        QCOMPARE(msgs[0].data, QByteArray::fromHex("4100BE1FB810"));
        QCOMPARE(msgs[1].id, 0x18u);
    }

    void isoVinOverSeveralMessages()
    {
        const QStringList lines = {
            "48 6B 10 49 02 01 00 00 00 31 AA", "48 6B 10 49 02 02 44 34 47 50 AA",
            "48 6B 10 49 02 03 30 30 52 35 AA", "48 6B 10 49 02 04 35 42 31 32 AA",
            "48 6B 10 49 02 05 33 34 35 36 AA",
        };
        const auto msgs = decodeMessages(lines, ProtocolFamily::Iso9141);
        QCOMPARE(decodeVin(msgs), QStringLiteral("1D4GP00R55B123456"));
    }

    void ignoresNonFrameLines()
    {
        const QStringList lines = {"NO DATA", "STOPPED", "7E8 03 7F 10 11"};
        const auto msgs = decodeMessages(lines, ProtocolFamily::Can11);
        QCOMPARE(msgs.size(), 1);
    }

    void classifyError()
    {
        QCOMPARE(Elm327::classifyError({"NO DATA"}), QStringLiteral("NO DATA"));
        QCOMPARE(Elm327::classifyError({"?"}), QStringLiteral("?"));
        QCOMPARE(Elm327::classifyError({"BUS INIT: ...ERROR"}), QStringLiteral("BUS INIT: ...ERROR"));
        QVERIFY(Elm327::classifyError({"7E8 03 7F 10 11", "CAN ERROR"}).isEmpty());
        QVERIFY(Elm327::classifyError({"OK"}).isEmpty());
        QVERIFY(Elm327::classifyError({"ELM327 v1.5"}).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestObdMessages)
#include "tst_obdmessages.moc"
