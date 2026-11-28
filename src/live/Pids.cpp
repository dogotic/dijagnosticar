#include "Pids.h"

namespace pids {

namespace {

double a(const QByteArray &d) { return quint8(d[0]); }
double ab(const QByteArray &d) { return quint8(d[0]) * 256.0 + quint8(d[1]); }
double percent(const QByteArray &d) { return a(d) * 100.0 / 255.0; }
double temperature(const QByteArray &d) { return a(d) - 40.0; }
double fuelTrim(const QByteArray &d) { return (a(d) - 128.0) * 100.0 / 128.0; }
double torquePercent(const QByteArray &d) { return a(d) - 125.0; }

} // namespace

const QList<PidDef> &table()
{
    // Formulas from SAE J1979 / ISO 15031-5. Names in Croatian.
    static const QList<PidDef> defs = {
        {0x04, 1, QStringLiteral("Opterećenje motora"), QStringLiteral("%"), 0, 0, 100, percent},
        {0x05, 1, QStringLiteral("Temperatura rashladne tekućine"), QStringLiteral("°C"), 0, -40, 130, temperature},
        {0x06, 1, QStringLiteral("Kratkoročna korekcija goriva (bank 1)"), QStringLiteral("%"), 1, -100, 100, fuelTrim},
        {0x07, 1, QStringLiteral("Dugoročna korekcija goriva (bank 1)"), QStringLiteral("%"), 1, -100, 100, fuelTrim},
        {0x0A, 1, QStringLiteral("Tlak goriva"), QStringLiteral("kPa"), 0, 0, 765,
         [](const QByteArray &d) { return a(d) * 3.0; }},
        {0x0B, 1, QStringLiteral("Apsolutni tlak usisa (MAP)"), QStringLiteral("kPa"), 0, 0, 255, a},
        {0x0C, 2, QStringLiteral("Okretaji motora"), QStringLiteral("o/min"), 0, 0, 6000,
         [](const QByteArray &d) { return ab(d) / 4.0; }},
        {0x0D, 1, QStringLiteral("Brzina vozila"), QStringLiteral("km/h"), 0, 0, 220, a},
        {0x0E, 1, QStringLiteral("Predpaljenje"), QStringLiteral("°"), 1, -64, 64,
         [](const QByteArray &d) { return a(d) / 2.0 - 64.0; }},
        {0x0F, 1, QStringLiteral("Temperatura usisnog zraka"), QStringLiteral("°C"), 0, -40, 100, temperature},
        {0x10, 2, QStringLiteral("Protok zraka (MAF)"), QStringLiteral("g/s"), 1, 0, 200,
         [](const QByteArray &d) { return ab(d) / 100.0; }},
        {0x11, 1, QStringLiteral("Položaj zaklopke gasa"), QStringLiteral("%"), 0, 0, 100, percent},
        {0x1F, 2, QStringLiteral("Vrijeme rada od paljenja"), QStringLiteral("s"), 0, 0, 3600, ab},
        {0x21, 2, QStringLiteral("Prijeđeno s upaljenom lampicom (MIL)"), QStringLiteral("km"), 0, 0, 1000, ab},
        {0x22, 2, QStringLiteral("Tlak goriva u rampi (rel. vakuumu)"), QStringLiteral("kPa"), 0, 0, 5177,
         [](const QByteArray &d) { return ab(d) * 0.079; }},
        // 10 kPa per bit; shown in bar (1 bar = 100 kPa).
        {0x23, 2, QStringLiteral("Tlak goriva u rampi"), QStringLiteral("bar"), 0, 0, 2000,
         [](const QByteArray &d) { return ab(d) * 10.0 / 100.0; }},
        {0x2C, 1, QStringLiteral("Zadani EGR"), QStringLiteral("%"), 0, 0, 100, percent},
        {0x2D, 1, QStringLiteral("Greška EGR-a"), QStringLiteral("%"), 1, -100, 100, fuelTrim},
        {0x2F, 1, QStringLiteral("Razina goriva"), QStringLiteral("%"), 0, 0, 100, percent},
        {0x30, 1, QStringLiteral("Zagrijavanja od brisanja grešaka"), QString(), 0, 0, 255, a},
        {0x31, 2, QStringLiteral("Prijeđeno od brisanja grešaka"), QStringLiteral("km"), 0, 0, 10000, ab},
        {0x33, 1, QStringLiteral("Atmosferski tlak"), QStringLiteral("kPa"), 0, 0, 120, a},
        {0x42, 2, QStringLiteral("Napon upravljačkog modula"), QStringLiteral("V"), 2, 0, 16,
         [](const QByteArray &d) { return ab(d) / 1000.0; }},
        {0x43, 2, QStringLiteral("Apsolutno opterećenje"), QStringLiteral("%"), 0, 0, 100,
         [](const QByteArray &d) { return ab(d) * 100.0 / 255.0; }},
        {0x45, 1, QStringLiteral("Relativni položaj zaklopke"), QStringLiteral("%"), 0, 0, 100, percent},
        {0x46, 1, QStringLiteral("Temperatura okoline"), QStringLiteral("°C"), 0, -40, 60, temperature},
        {0x47, 1, QStringLiteral("Apsolutni položaj zaklopke B"), QStringLiteral("%"), 0, 0, 100, percent},
        {0x49, 1, QStringLiteral("Položaj papučice gasa D"), QStringLiteral("%"), 0, 0, 100, percent},
        {0x4A, 1, QStringLiteral("Položaj papučice gasa E"), QStringLiteral("%"), 0, 0, 100, percent},
        {0x4C, 1, QStringLiteral("Zadani položaj zaklopke"), QStringLiteral("%"), 0, 0, 100, percent},
        {0x4D, 2, QStringLiteral("Vrijeme rada s upaljenom lampicom"), QStringLiteral("min"), 0, 0, 1000, ab},
        {0x4E, 2, QStringLiteral("Vrijeme od brisanja grešaka"), QStringLiteral("min"), 0, 0, 10000, ab},
        {0x5C, 1, QStringLiteral("Temperatura ulja"), QStringLiteral("°C"), 0, -40, 150, temperature},
        {0x5E, 2, QStringLiteral("Potrošnja goriva"), QStringLiteral("L/h"), 1, 0, 50,
         [](const QByteArray &d) { return ab(d) / 20.0; }},
        {0x61, 1, QStringLiteral("Zahtijevani moment (vozač)"), QStringLiteral("%"), 0, -125, 130, torquePercent},
        {0x62, 1, QStringLiteral("Stvarni moment motora"), QStringLiteral("%"), 0, -125, 130, torquePercent},
        {0x63, 2, QStringLiteral("Referentni moment motora"), QStringLiteral("Nm"), 0, 0, 1000, ab},
        {kAdapterVoltage, 0, QStringLiteral("Napon akumulatora (adapter)"), QStringLiteral("V"), 1, 10, 16,
         nullptr},
    };
    return defs;
}

const PidDef *find(int key)
{
    for (const PidDef &d : table()) {
        if (d.key == key)
            return &d;
    }
    return nullptr;
}

QList<int> decodeSupported(quint8 base, const QByteArray &bitmap)
{
    QList<int> out;
    for (int i = 0; i < 32 && i / 8 < bitmap.size(); ++i) {
        if (quint8(bitmap[i / 8]) & (0x80 >> (i % 8)))
            out << base + 1 + i;
    }
    return out;
}

QString format(const PidDef &def, double value)
{
    return QString::number(value, 'f', def.decimals);
}

} // namespace pids
