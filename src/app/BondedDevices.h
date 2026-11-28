#pragma once

#include <QList>
#include <QString>

struct BondedDevice
{
    QString name;
    QString address;
};

// Bluetooth devices already paired in Android settings. Qt's discovery agent
// does not list them unless they happen to be discoverable, and most ELM327
// adapters are paired once and then used by address. Empty on non-Android.
QList<BondedDevice> bondedBluetoothDevices();
