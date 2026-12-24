#pragma once

#include <QList>
#include <QObject>
#include <QRect>
#include <QWindow>
#include <QtQml/qqmlregistration.h>
#include <memory>

// WindowController manages fullscreen transitions cleanly across platforms.
//
// On macOS and Linux, standard QQuickWindow::showFullScreen()/showNormal() is used.
//
// On Windows, Lekteur uses OpenGL (WGL) for libmpv's Render API. A borderless
// WS_POPUP OpenGL window whose rect matches a monitor's exact bounds causes
// NVIDIA/WGL drivers to promote the window out of Windows DWM composition into
// exclusive fullscreen; losing or regaining focus (e.g. clicking another monitor
// or another app opening a window) then tears down/re-creates the flip path and
// flashes stale backbuffer frames. Extending the fullscreen rect by 1 physical
// pixel onto an unoccupied monitor edge (falling back to WS_BORDER only if all
// four edges border other monitors) keeps WGL permanently inside DWM composition
// with zero visible border and zero focus-change flicker.
class WindowController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by application entry point")
    Q_PROPERTY(bool fullscreen READ isFullscreen NOTIFY fullscreenChanged)

public:
    explicit WindowController(QObject *parent = nullptr);
    ~WindowController() override;

    bool isFullscreen() const { return fullscreen_; }

    Q_INVOKABLE void enterFullscreen(QWindow *window);
    Q_INVOKABLE void exitFullscreen(QWindow *window);
    Q_INVOKABLE void toggleFullscreen(QWindow *window);

    void restoreFromMinimized(QWindow *window);

    // Picks a 1px edge extension that does not overlap any adjacent monitor in
    // allMonitors. Returns true and writes the extended rect to outRect when a
    // free edge exists, or false (leaving outRect == monitorRect) when all four
    // edges touch neighboring monitors so the caller can fall back to WS_BORDER.
    static bool adjustFullscreenRectForDwm(
        const QRect &monitorRect,
        const QList<QRect> &allMonitors,
        QRect &outRect);

signals:
    void fullscreenChanged();

private:
    bool fullscreen_ = false;
#if defined(Q_OS_WIN)
    struct SavedWinState;
    std::unique_ptr<SavedWinState> savedWinState_;
#endif
};
