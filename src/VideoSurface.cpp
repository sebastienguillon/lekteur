#include "VideoSurface.h"

#include <QByteArray>
#include <QDebug>
#include <QGuiApplication>
#include <QMetaObject>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>
#include <mpv/render_gl.h>
#include <vector>

namespace {

void *getProcAddress(void * /*ctx*/, const char *name) {
    QOpenGLContext *glctx = QOpenGLContext::currentContext();
    if (!glctx || !name) {
        return nullptr;
    }
    return reinterpret_cast<void *>(glctx->getProcAddress(QByteArray(name)));
}

void onMpvRenderUpdate(void *ctx) {
    auto *guard = static_cast<VideoSurface::CallbackGuard *>(ctx);
    if (!guard) {
        return;
    }
    std::lock_guard<std::mutex> lock(guard->mutex);
    if (guard->surface) {
        QMetaObject::invokeMethod(guard->surface, &VideoSurface::onMpvUpdate, Qt::QueuedConnection);
    }
}

class VideoSurfaceRenderer : public QQuickFramebufferObject::Renderer {
public:
    explicit VideoSurfaceRenderer(std::shared_ptr<VideoSurface::CallbackGuard> guard)
        : guard_(std::move(guard)) {}

    ~VideoSurfaceRenderer() override {
        cleanupRenderContext();
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override {
        return new QOpenGLFramebufferObject(size);
    }

    void synchronize(QQuickFramebufferObject *item) override {
        auto *surface = static_cast<VideoSurface *>(item);
        if (!surface) {
            return;
        }
        player_ = surface->player();
        mpv_handle *nextHandle = player_ ? player_->mpvHandle() : nullptr;
        if (nextHandle != mpv_) {
            cleanupRenderContext();
            mpv_ = nextHandle;
        }
    }

    void render() override {
        if (!mpv_) {
            return;
        }
        if (!renderCtx_ && !initRenderContext()) {
            return;
        }

        // Drain any pending update flags before drawing.
        mpv_render_context_update(renderCtx_);

        QOpenGLFramebufferObject *fbo = framebufferObject();
        if (!fbo) {
            return;
        }

        mpv_opengl_fbo mpfbo{
            .fbo = static_cast<int>(fbo->handle()),
            .w = fbo->width(),
            .h = fbo->height(),
            .internal_format = 0,
        };
        int flipY = 0;
        int blockForTargetTime = 0;

        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_OPENGL_FBO, &mpfbo},
            {MPV_RENDER_PARAM_FLIP_Y, &flipY},
            {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &blockForTargetTime},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };

        mpv_render_context_render(renderCtx_, params);
        QQuickOpenGLUtils::resetOpenGLState();
    }

private:
    bool initRenderContext() {
        if (!mpv_ || !QOpenGLContext::currentContext()) {
            return false;
        }

        mpv_opengl_init_params glInitParams{
            .get_proc_address = &getProcAddress,
            .get_proc_address_ctx = nullptr,
        };

        std::vector<mpv_render_param> params;
        params.reserve(5);
        params.push_back({MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)});
        params.push_back({MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInitParams});

#if defined(Q_OS_LINUX)
        // Pass native X11/Wayland display handle so libmpv can enable zero-copy VA-API hwdec.
        if (qGuiApp) {
#if defined(QT_FEATURE_xcb) && QT_CONFIG(xcb)
            if (auto *x11App = qGuiApp->nativeInterface<QNativeInterface::QX11Application>()) {
                if (void *display = x11App->display()) {
                    params.push_back({MPV_RENDER_PARAM_X11_DISPLAY, display});
                }
            }
#endif
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0) && defined(QT_FEATURE_wayland) && QT_CONFIG(wayland)
            if (auto *wlApp = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
                if (void *display = wlApp->display()) {
                    params.push_back({MPV_RENDER_PARAM_WL_DISPLAY, display});
                }
            }
#endif
        }
#endif

        params.push_back({MPV_RENDER_PARAM_INVALID, nullptr});

        const int err = mpv_render_context_create(&renderCtx_, mpv_, params.data());
        if (err < 0) {
            qWarning() << "Failed to create mpv OpenGL render context:" << mpv_error_string(err);
            renderCtx_ = nullptr;
            return false;
        }

        mpv_render_context_set_update_callback(renderCtx_, &onMpvRenderUpdate, guard_.get());
        if (player_) {
            QMetaObject::invokeMethod(player_, &PlayerEngine::markRenderReady, Qt::QueuedConnection);
        }
        return true;
    }

    void cleanupRenderContext() {
        if (renderCtx_) {
            mpv_render_context_set_update_callback(renderCtx_, nullptr, nullptr);
            mpv_render_context_free(renderCtx_);
            renderCtx_ = nullptr;
        }
    }

    std::shared_ptr<VideoSurface::CallbackGuard> guard_;
    QPointer<PlayerEngine> player_;
    mpv_handle *mpv_ = nullptr;
    mpv_render_context *renderCtx_ = nullptr;
};

} // namespace

VideoSurface::VideoSurface(QQuickItem *parent)
    : QQuickFramebufferObject(parent),
      callbackGuard_(std::make_shared<CallbackGuard>()) {
    callbackGuard_->surface = this;
}

VideoSurface::~VideoSurface() {
    std::lock_guard<std::mutex> lock(callbackGuard_->mutex);
    callbackGuard_->surface = nullptr;
}

QQuickFramebufferObject::Renderer *VideoSurface::createRenderer() const {
    return new VideoSurfaceRenderer(callbackGuard_);
}

void VideoSurface::setPlayer(PlayerEngine *player) {
    if (player_ == player) {
        return;
    }
    player_ = player;
    emit playerChanged();
    update();
}

void VideoSurface::onMpvUpdate() {
    if (isVisible() && opacity() > 0.0) {
        update();
    }
}

void VideoSurface::requestRedraw() {
    if (isVisible()) {
        update();
    }
}
