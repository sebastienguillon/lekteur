#pragma once

#include "PlayerEngine.h"

#include <QObject>
#include <QPointer>
#include <functional>

// Bridges Lekteur playback state and controls to the host OS media session:
// - macOS: MediaPlayer.framework (MPNowPlayingInfoCenter + MPRemoteCommandCenter)
// - Linux: MPRIS2 over session D-Bus (org.mpris.MediaPlayer2.lekteur)
// - Windows: WM_APPCOMMAND hardware media key handler via QAbstractNativeEventFilter
class MediaSession : public QObject {
    Q_OBJECT

public:
    explicit MediaSession(
        PlayerEngine *player,
        std::function<void()> raiseWindow = {},
        std::function<void()> quitApp = {},
        QObject *parent = nullptr);
    ~MediaSession() override;

    MediaSession(const MediaSession &) = delete;
    MediaSession &operator=(const MediaSession &) = delete;

    void syncNowPlaying();

private:
    void initPlatform();
    void shutdownPlatform();
    void updatePlatformNowPlaying();

    QPointer<PlayerEngine> player_;
    std::function<void()> raiseWindow_;
    std::function<void()> quitApp_;
    double lastSyncedPos_ = -1.0;
    void *platformState_ = nullptr;
};
