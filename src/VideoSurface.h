#pragma once

#include "PlayerEngine.h"

#include <QPointer>
#include <QQuickFramebufferObject>
#include <QtQml/qqmlregistration.h>
#include <memory>
#include <mutex>

// VideoSurface is the sole graphics-API boundary in the application.
// Today it renders libmpv frames into Qt Quick via the OpenGL Render API
// (QQuickFramebufferObject + mpv_render_context) for rock-solid translucent
// overlays across macOS, Linux, and Windows.
//
// When libmpv exposes a stable Vulkan/libplacebo render API, only this class
// needs to be swapped (e.g. to QQuickRhiItem) to enable native Metal/Vulkan/D3D11
// HDR output without touching any QML UI, playlist, or playback logic.
class VideoSurface : public QQuickFramebufferObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(PlayerEngine *player READ player WRITE setPlayer NOTIFY playerChanged)

public:
    struct CallbackGuard {
        std::mutex mutex;
        QPointer<VideoSurface> surface;
    };

    explicit VideoSurface(QQuickItem *parent = nullptr);
    ~VideoSurface() override;

    Renderer *createRenderer() const override;

    PlayerEngine *player() const { return player_; }
    void setPlayer(PlayerEngine *player);

    std::shared_ptr<CallbackGuard> callbackGuard() const { return callbackGuard_; }

signals:
    void playerChanged();

public slots:
    void onMpvUpdate();
    void requestRedraw();

private:
    QPointer<PlayerEngine> player_;
    std::shared_ptr<CallbackGuard> callbackGuard_;
};
