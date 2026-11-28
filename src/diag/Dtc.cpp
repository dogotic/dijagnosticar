#include "Dtc.h"

#include <QHash>

namespace dtc {

QString decode(quint8 a, quint8 b)
{
    static const char letters[] = {'P', 'C', 'B', 'U'};
    return QStringLiteral("%1%2%3%4")
        .arg(QLatin1Char(letters[a >> 6]))
        .arg((a >> 4) & 0x3)
        .arg(a & 0xF, 1, 16)
        .arg(b, 2, 16, QLatin1Char('0'))
        .toUpper();
}

QStringList parseResponse(const QList<obd::Message> &messages, quint8 responseSid, bool can)
{
    QStringList codes;
    for (const obd::Message &m : messages) {
        if (m.data.isEmpty() || quint8(m.data[0]) != responseSid)
            continue;

        int pos = 1;
        int remaining = -1; // unknown: take every non-zero pair
        if (can) {
            if (m.data.size() < 2)
                continue;
            remaining = quint8(m.data[1]);
            pos = 2;
        }
        for (; pos + 1 < m.data.size() && remaining != 0; pos += 2) {
            const quint8 a = quint8(m.data[pos]);
            const quint8 b = quint8(m.data[pos + 1]);
            if (remaining > 0)
                --remaining;
            if (a == 0 && b == 0)
                continue; // padding
            const QString code = decode(a, b);
            if (!codes.contains(code))
                codes << code;
        }
    }
    return codes;
}

bool isManufacturerSpecific(const QString &code)
{
    if (code.size() != 5)
        return false;
    const QChar sys = code.at(0);
    const QChar d1 = code.at(1);
    const QChar d2 = code.at(2);
    if (sys == u'P') {
        // P0 and P2 are SAE; P1 is manufacturer; P3: P30-P33 manufacturer, P34-P39 SAE.
        if (d1 == u'1')
            return true;
        if (d1 == u'3')
            return d2 >= u'0' && d2 <= u'3';
        return false;
    }
    // C, B, U: 0 and 3 are SAE, 1 and 2 are manufacturer.
    return d1 == u'1' || d1 == u'2';
}

QString systemName(const QString &code)
{
    if (code.isEmpty())
        return {};
    switch (code.at(0).toLatin1()) {
    case 'P':
        return QStringLiteral("Pogon");
    case 'C':
        return QStringLiteral("Šasija");
    case 'B':
        return QStringLiteral("Karoserija");
    case 'U':
        return QStringLiteral("Mreža");
    default:
        return {};
    }
}

QString description(const QString &code)
{
    // Generic SAE J2012 codes, with emphasis on what a diesel engine reports.
    static const QHash<QString, QString> table = {
        {QStringLiteral("P0045"), QStringLiteral("Turbo – krug solenoida regulacije tlaka prekinut")},
        {QStringLiteral("P0087"), QStringLiteral("Tlak goriva u rampi/sustavu prenizak")},
        {QStringLiteral("P0088"), QStringLiteral("Tlak goriva u rampi/sustavu previsok")},
        {QStringLiteral("P0089"), QStringLiteral("Regulator tlaka goriva 1 – rad")},
        {QStringLiteral("P0090"), QStringLiteral("Regulator tlaka goriva 1 – upravljački krug")},
        {QStringLiteral("P0093"), QStringLiteral("Otkriveno curenje u sustavu goriva – veliko")},
        {QStringLiteral("P0100"), QStringLiteral("Mjerač mase zraka (MAF) – kvar kruga")},
        {QStringLiteral("P0101"), QStringLiteral("Mjerač mase zraka (MAF) – raspon/rad")},
        {QStringLiteral("P0102"), QStringLiteral("Mjerač mase zraka (MAF) – nizak signal")},
        {QStringLiteral("P0103"), QStringLiteral("Mjerač mase zraka (MAF) – visok signal")},
        {QStringLiteral("P0105"), QStringLiteral("Senzor tlaka usisa (MAP) – kvar kruga")},
        {QStringLiteral("P0106"), QStringLiteral("Senzor tlaka usisa (MAP) – raspon/rad")},
        {QStringLiteral("P0107"), QStringLiteral("Senzor tlaka usisa (MAP) – nizak signal")},
        {QStringLiteral("P0108"), QStringLiteral("Senzor tlaka usisa (MAP) – visok signal")},
        {QStringLiteral("P0110"), QStringLiteral("Senzor temperature usisnog zraka – kvar kruga")},
        {QStringLiteral("P0112"), QStringLiteral("Senzor temperature usisnog zraka – nizak signal")},
        {QStringLiteral("P0113"), QStringLiteral("Senzor temperature usisnog zraka – visok signal")},
        {QStringLiteral("P0115"), QStringLiteral("Senzor temperature rashladne tekućine – kvar kruga")},
        {QStringLiteral("P0116"), QStringLiteral("Senzor temperature rashladne tekućine – raspon/rad")},
        {QStringLiteral("P0117"), QStringLiteral("Senzor temperature rashladne tekućine – nizak signal")},
        {QStringLiteral("P0118"), QStringLiteral("Senzor temperature rashladne tekućine – visok signal")},
        {QStringLiteral("P0120"), QStringLiteral("Senzor položaja papučice/zaklopke A – kvar kruga")},
        {QStringLiteral("P0171"), QStringLiteral("Smjesa presiromašna (bank 1)")},
        {QStringLiteral("P0172"), QStringLiteral("Smjesa prebogata (bank 1)")},
        {QStringLiteral("P0190"), QStringLiteral("Senzor tlaka goriva u rampi – kvar kruga")},
        {QStringLiteral("P0191"), QStringLiteral("Senzor tlaka goriva u rampi – raspon/rad")},
        {QStringLiteral("P0192"), QStringLiteral("Senzor tlaka goriva u rampi – nizak signal")},
        {QStringLiteral("P0193"), QStringLiteral("Senzor tlaka goriva u rampi – visok signal")},
        {QStringLiteral("P0200"), QStringLiteral("Brizgaljke – kvar kruga")},
        {QStringLiteral("P0201"), QStringLiteral("Brizgaljka cilindra 1 – kvar kruga")},
        {QStringLiteral("P0202"), QStringLiteral("Brizgaljka cilindra 2 – kvar kruga")},
        {QStringLiteral("P0203"), QStringLiteral("Brizgaljka cilindra 3 – kvar kruga")},
        {QStringLiteral("P0204"), QStringLiteral("Brizgaljka cilindra 4 – kvar kruga")},
        {QStringLiteral("P0217"), QStringLiteral("Pregrijavanje motora")},
        {QStringLiteral("P0219"), QStringLiteral("Prekoračenje dopuštenog broja okretaja motora")},
        {QStringLiteral("P0230"), QStringLiteral("Pumpa goriva – kvar primarnog kruga")},
        {QStringLiteral("P0234"), QStringLiteral("Turbo – previsok tlak punjenja (overboost)")},
        {QStringLiteral("P0299"), QStringLiteral("Turbo – prenizak tlak punjenja (underboost)")},
        {QStringLiteral("P0300"), QStringLiteral("Nasumični/višestruki izostanak paljenja")},
        {QStringLiteral("P0301"), QStringLiteral("Izostanak paljenja – cilindar 1")},
        {QStringLiteral("P0302"), QStringLiteral("Izostanak paljenja – cilindar 2")},
        {QStringLiteral("P0303"), QStringLiteral("Izostanak paljenja – cilindar 3")},
        {QStringLiteral("P0304"), QStringLiteral("Izostanak paljenja – cilindar 4")},
        {QStringLiteral("P0335"), QStringLiteral("Senzor položaja radilice A – kvar kruga")},
        {QStringLiteral("P0336"), QStringLiteral("Senzor položaja radilice A – raspon/rad")},
        {QStringLiteral("P0340"), QStringLiteral("Senzor položaja bregaste osovine A – kvar kruga")},
        {QStringLiteral("P0380"), QStringLiteral("Grijači (žarnice) A – kvar kruga")},
        {QStringLiteral("P0400"), QStringLiteral("EGR – kvar protoka")},
        {QStringLiteral("P0401"), QStringLiteral("EGR – nedovoljan protok")},
        {QStringLiteral("P0402"), QStringLiteral("EGR – prevelik protok")},
        {QStringLiteral("P0403"), QStringLiteral("EGR – kvar upravljačkog kruga")},
        {QStringLiteral("P0420"), QStringLiteral("Učinkovitost katalizatora ispod praga (bank 1)")},
        {QStringLiteral("P0470"), QStringLiteral("Senzor tlaka ispuha – kvar kruga")},
        {QStringLiteral("P0471"), QStringLiteral("Senzor tlaka ispuha – raspon/rad")},
        {QStringLiteral("P0480"), QStringLiteral("Ventilator hlađenja 1 – upravljački krug")},
        {QStringLiteral("P0500"), QStringLiteral("Senzor brzine vozila – kvar")},
        {QStringLiteral("P0544"), QStringLiteral("Senzor temperature ispušnih plinova (bank 1, senzor 1) – kvar kruga")},
        {QStringLiteral("P0560"), QStringLiteral("Napon sustava – kvar")},
        {QStringLiteral("P0562"), QStringLiteral("Napon sustava nizak")},
        {QStringLiteral("P0563"), QStringLiteral("Napon sustava visok")},
        {QStringLiteral("P0571"), QStringLiteral("Prekidač kočnice A – kvar kruga")},
        {QStringLiteral("P0600"), QStringLiteral("Kvar serijske komunikacijske veze")},
        {QStringLiteral("P0605"), QStringLiteral("Upravljački modul – greška internog ROM-a")},
        {QStringLiteral("P0606"), QStringLiteral("Upravljački modul – greška procesora")},
        {QStringLiteral("P0641"), QStringLiteral("Referentni napon senzora A – krug prekinut")},
        {QStringLiteral("P0650"), QStringLiteral("Lampica kvara motora (MIL) – upravljački krug")},
        {QStringLiteral("P0670"), QStringLiteral("Modul grijača (žarnica) – upravljački krug")},
        {QStringLiteral("P0700"), QStringLiteral("Sustav upravljanja mjenjačem – kvar (pogledaj greške mjenjača)")},
        {QStringLiteral("P2002"), QStringLiteral("Filtar čestica (DPF) – učinkovitost ispod praga (bank 1)")},
        {QStringLiteral("P242F"), QStringLiteral("Filtar čestica (DPF) – zagušenje pepelom")},
        {QStringLiteral("P2463"), QStringLiteral("Filtar čestica (DPF) – zagušenje čađom")},
        {QStringLiteral("U0001"), QStringLiteral("CAN komunikacija velike brzine – kvar")},
        {QStringLiteral("U0100"), QStringLiteral("Izgubljena komunikacija s modulom motora (ECM/PCM)")},
        {QStringLiteral("U0101"), QStringLiteral("Izgubljena komunikacija s modulom mjenjača (TCM)")},
        {QStringLiteral("U0121"), QStringLiteral("Izgubljena komunikacija s modulom ABS-a")},
        {QStringLiteral("U0155"), QStringLiteral("Izgubljena komunikacija s instrument pločom")},
    };
    return table.value(code);
}

} // namespace dtc
