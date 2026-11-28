#pragma once

#include "elm/ObdMessages.h"

#include <QList>
#include <QString>
#include <QStringList>

// OBD-II diagnostic trouble codes (SAE J2012 / ISO 15031-6).
namespace dtc {

// Two raw bytes -> "P0401". The top two bits select the system letter
// (P/C/B/U), the remaining 14 bits are printed as one digit and three hex digits.
QString decode(quint8 a, quint8 b);

// Codes from the responses of one ECU to service 03, 07 or 0A.
// `responseSid` is 0x43, 0x47 or 0x4A. On CAN the first byte after the SID
// is the number of codes; on K-line/J1850 every message carries exactly
// three code slots, padded with 00 00.
QStringList parseResponse(const QList<obd::Message> &messages, quint8 responseSid, bool can);

// Description in Croatian for generic codes. Empty if the code is unknown,
// which is always the case for manufacturer-specific codes (P1xxx, ...).
QString description(const QString &code);

bool isManufacturerSpecific(const QString &code);

// "Pogon", "Šasija", "Karoserija", "Mreža".
QString systemName(const QString &code);

} // namespace dtc
