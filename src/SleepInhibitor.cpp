#include "SleepInhibitor.h"

#include <QDebug>

#if defined(Q_OS_MACOS)
#include <IOKit/pwr_mgt/IOPMLib.h>
#elif defined(Q_OS_WIN)
#include <windows.h>
#elif defined(Q_OS_LINUX) && defined(LEKTEUR_HAS_DBUS)
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#endif

SleepInhibitor::SleepInhibitor(QObject *parent)
    : QObject(parent) {}

SleepInhibitor::~SleepInhibitor() {
    release();
}

void SleepInhibitor::setInhibited(bool inhibit) {
    if (inhibited_ == inhibit) {
        return;
    }
    if (inhibit) {
        acquire();
    } else {
        release();
    }
}

void SleepInhibitor::acquire() {
    if (inhibited_) {
        return;
    }

#if defined(Q_OS_MACOS)
    IOPMAssertionID assertionId = kIOPMNullAssertionID;
    const IOReturn res = IOPMAssertionCreateWithName(
        kIOPMAssertionTypePreventUserIdleDisplaySleep,
        kIOPMAssertionLevelOn,
        CFSTR("Lekteur video playback"),
        &assertionId);
    if (res == kIOReturnSuccess) {
        platformCookie_ = static_cast<uint32_t>(assertionId);
        inhibited_ = true;
    } else {
        qWarning() << "SleepInhibitor: IOPMAssertionCreateWithName failed with" << res;
    }
#elif defined(Q_OS_WIN)
    const EXECUTION_STATE prev = SetThreadExecutionState(
        ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
    if (prev != 0) {
        inhibited_ = true;
    }
#elif defined(Q_OS_LINUX) && defined(LEKTEUR_HAS_DBUS)
    QDBusInterface iface(
        QStringLiteral("org.freedesktop.ScreenSaver"),
        QStringLiteral("/org/freedesktop/ScreenSaver"),
        QStringLiteral("org.freedesktop.ScreenSaver"),
        QDBusConnection::sessionBus());
    if (iface.isValid()) {
        QDBusReply<uint32_t> reply = iface.call(
            QStringLiteral("Inhibit"),
            QStringLiteral("Lekteur"),
            QStringLiteral("Video playback"));
        if (reply.isValid()) {
            platformCookie_ = reply.value();
            inhibited_ = true;
        }
    }
#else
    inhibited_ = true;
#endif
}

void SleepInhibitor::release() {
    if (!inhibited_) {
        return;
    }

#if defined(Q_OS_MACOS)
    if (platformCookie_ != 0) {
        IOPMAssertionRelease(static_cast<IOPMAssertionID>(platformCookie_));
        platformCookie_ = 0;
    }
#elif defined(Q_OS_WIN)
    SetThreadExecutionState(ES_CONTINUOUS);
#elif defined(Q_OS_LINUX) && defined(LEKTEUR_HAS_DBUS)
    if (platformCookie_ != 0) {
        QDBusInterface iface(
            QStringLiteral("org.freedesktop.ScreenSaver"),
            QStringLiteral("/org/freedesktop/ScreenSaver"),
            QStringLiteral("org.freedesktop.ScreenSaver"),
            QDBusConnection::sessionBus());
        if (iface.isValid()) {
            iface.call(QStringLiteral("UnInhibit"), platformCookie_);
        }
        platformCookie_ = 0;
    }
#endif

    inhibited_ = false;
}
