#include "AndroidUtils.h"

#include <QtGlobal>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

void setKeepScreenOn(bool on)
{
#ifdef Q_OS_ANDROID
    // Window flags may only be changed on the Android UI thread.
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([on] {
        constexpr jint kFlagKeepScreenOn = 0x00000080; // WindowManager.LayoutParams
        const QJniObject activity(QNativeInterface::QAndroidApplication::context().object());
        if (!activity.isValid())
            return;
        const QJniObject window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
        if (window.isValid()) {
            if (on)
                window.callMethod<void>("addFlags", "(I)V", kFlagKeepScreenOn);
            else
                window.callMethod<void>("clearFlags", "(I)V", kFlagKeepScreenOn);
        }
        QJniEnvironment env;
        env.checkAndClearExceptions();
    });
#else
    Q_UNUSED(on)
#endif
}
