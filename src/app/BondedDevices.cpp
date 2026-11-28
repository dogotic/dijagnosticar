#include "BondedDevices.h"

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#endif

QList<BondedDevice> bondedBluetoothDevices()
{
    QList<BondedDevice> devices;
#ifdef Q_OS_ANDROID
    QJniEnvironment env;

    const QJniObject adapter = QJniObject::callStaticObjectMethod(
        "android/bluetooth/BluetoothAdapter", "getDefaultAdapter",
        "()Landroid/bluetooth/BluetoothAdapter;");
    if (env.checkAndClearExceptions() || !adapter.isValid())
        return devices;

    // Throws SecurityException without BLUETOOTH_CONNECT (Android 12+).
    const QJniObject bonded = adapter.callObjectMethod("getBondedDevices", "()Ljava/util/Set;");
    if (env.checkAndClearExceptions() || !bonded.isValid())
        return devices;

    const QJniObject array = bonded.callObjectMethod("toArray", "()[Ljava/lang/Object;");
    if (env.checkAndClearExceptions() || !array.isValid())
        return devices;

    const auto jarray = array.object<jobjectArray>();
    const jsize count = env->GetArrayLength(jarray);
    for (jsize i = 0; i < count; ++i) {
        const QJniObject device = QJniObject::fromLocalRef(env->GetObjectArrayElement(jarray, i));
        const QString name = device.callObjectMethod("getName", "()Ljava/lang/String;").toString();
        const QString address =
            device.callObjectMethod("getAddress", "()Ljava/lang/String;").toString();
        if (env.checkAndClearExceptions())
            continue;
        devices.append({name, address});
    }
#endif
    return devices;
}
