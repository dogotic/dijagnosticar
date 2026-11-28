#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <functional>

// OBD-II service 01 parameters (SAE J1979) that the app can decode.
namespace pids {

// Not a real PID: battery voltage measured by the ELM327 itself (ATRV).
constexpr int kAdapterVoltage = 0x100;

struct PidDef
{
    int key;        // PID number (0x00-0xFF) or kAdapterVoltage
    int bytes;      // data bytes in the response (A, B, ...)
    QString name;   // Croatian
    QString unit;
    int decimals;
    double rangeMin; // for the bar in the UI
    double rangeMax;
    std::function<double(const QByteArray &data)> decode;
};

const QList<PidDef> &table();
const PidDef *find(int key);

// Bitmap of PIDs (base+1 .. base+0x20) from the 4 data bytes of a
// "41 <base> A B C D" response. PID base+0x20 set means the next range exists.
QList<int> decodeSupported(quint8 base, const QByteArray &bitmap);

QString format(const PidDef &def, double value);

} // namespace pids
