#include "WindowController.h"

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shobjidl.h>
#endif

#if defined(Q_OS_WIN)
struct WindowController::SavedWinState {
    LONG_PTR style = 0;
    LONG_PTR exStyle = 0;
    WINDOWPLACEMENT placement{};
    bool valid = false;
};

namespace {

BOOL CALLBACK collectMonitorRectProc(HMONITOR /*hMon*/, HDC /*hdc*/, LPRECT lprcMonitor, LPARAM dwData) {
    if (lprcMonitor && dwData) {
        auto *rects = reinterpret_cast<QList<QRect> *>(dwData);
        rects->push_back(QRect(
            lprcMonitor->left,
            lprcMonitor->top,
            lprcMonitor->right - lprcMonitor->left,
            lprcMonitor->bottom - lprcMonitor->top));
    }
    return TRUE;
}

void markTaskbarFullscreen(HWND hwnd, bool fullscreen) {
    if (!hwnd) {
        return;
    }

    ITaskbarList2 *taskbar = nullptr;
    HRESULT hr = CoCreateInstance(
        CLSID_TaskbarList,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_ITaskbarList2,
        reinterpret_cast<void **>(&taskbar));
    bool needUninit = false;
    if (hr == CO_E_NOTINITIALIZED) {
        hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (SUCCEEDED(hr)) {
            needUninit = true;
            hr = CoCreateInstance(
                CLSID_TaskbarList,
                nullptr,
                CLSCTX_INPROC_SERVER,
                IID_ITaskbarList2,
                reinterpret_cast<void **>(&taskbar));
        }
    }

    if (SUCCEEDED(hr) && taskbar) {
        if (SUCCEEDED(taskbar->HrInit())) {
            taskbar->MarkFullscreenWindow(hwnd, fullscreen ? TRUE : FALSE);
        }
        taskbar->Release();
    }

    if (needUninit) {
        CoUninitialize();
    }
}

} // namespace
#endif

WindowController::WindowController(QObject *parent)
    : QObject(parent)
#if defined(Q_OS_WIN)
      ,
      savedWinState_(std::make_unique<SavedWinState>())
#endif
{}

WindowController::~WindowController() = default;

bool WindowController::adjustFullscreenRectForDwm(
    const QRect &monitorRect,
    const QList<QRect> &allMonitors,
    QRect &outRect) {
    outRect = monitorRect;
    if (!monitorRect.isValid() || monitorRect.width() <= 0 || monitorRect.height() <= 0) {
        return false;
    }

    const int x1 = monitorRect.x();
    const int y1 = monitorRect.y();
    const int x2 = x1 + monitorRect.width();
    const int y2 = y1 + monitorRect.height();

    bool bottomBlocked = false;
    bool topBlocked = false;
    bool rightBlocked = false;
    bool leftBlocked = false;

    for (const QRect &other : allMonitors) {
        if (other == monitorRect || !other.isValid()) {
            continue;
        }
        const int ox1 = other.x();
        const int oy1 = other.y();
        const int ox2 = ox1 + other.width();
        const int oy2 = oy1 + other.height();

        const bool horizOverlap = (ox1 < x2) && (ox2 > x1);
        const bool vertOverlap = (oy1 < y2) && (oy2 > y1);

        if (horizOverlap && oy1 <= y2 && oy2 > y2) {
            bottomBlocked = true;
        }
        if (horizOverlap && oy1 < y1 && oy2 >= y1) {
            topBlocked = true;
        }
        if (vertOverlap && ox1 <= x2 && ox2 > x2) {
            rightBlocked = true;
        }
        if (vertOverlap && ox1 < x1 && ox2 >= x1) {
            leftBlocked = true;
        }
    }

    if (!bottomBlocked) {
        outRect = QRect(x1, y1, monitorRect.width(), monitorRect.height() + 1);
        return true;
    }
    if (!topBlocked) {
        outRect = QRect(x1, y1 - 1, monitorRect.width(), monitorRect.height() + 1);
        return true;
    }
    if (!rightBlocked) {
        outRect = QRect(x1, y1, monitorRect.width() + 1, monitorRect.height());
        return true;
    }
    if (!leftBlocked) {
        outRect = QRect(x1 - 1, y1, monitorRect.width() + 1, monitorRect.height());
        return true;
    }
    return false;
}

void WindowController::enterFullscreen(QWindow *window) {
    if (!window) {
        return;
    }

#if defined(Q_OS_WIN)
    if (fullscreen_) {
        return;
    }

    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd) {
        window->showFullScreen();
        return;
    }

    HMONITOR hMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(MONITORINFO);
    if (!hMon || !GetMonitorInfoW(hMon, &mi)) {
        window->showFullScreen();
        return;
    }

    const QRect monitorRect(
        mi.rcMonitor.left,
        mi.rcMonitor.top,
        mi.rcMonitor.right - mi.rcMonitor.left,
        mi.rcMonitor.bottom - mi.rcMonitor.top);

    QList<QRect> allMonitors;
    EnumDisplayMonitors(nullptr, nullptr, &collectMonitorRectProc, reinterpret_cast<LPARAM>(&allMonitors));

    QRect targetRect;
    const bool usedEdgeExtension = adjustFullscreenRectForDwm(monitorRect, allMonitors, targetRect);

    savedWinState_->style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    savedWinState_->exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    savedWinState_->placement = WINDOWPLACEMENT{};
    savedWinState_->placement.length = sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(hwnd, &savedWinState_->placement);
    savedWinState_->valid = true;

    // Mark fullscreen before SetWindowPos so synchronous WM_MOVE/WM_SIZE events
    // do not persist the fullscreen geometry as windowed bounds.
    fullscreen_ = true;
    emit fullscreenChanged();

    LONG_PTR fsStyle = (savedWinState_->style
        & ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX
            | WS_BORDER | WS_DLGFRAME | WS_MAXIMIZE))
        | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_SYSMENU;
    if (!usedEdgeExtension) {
        // Fallback when surrounded on all 4 sides by adjacent monitors.
        fsStyle |= WS_BORDER;
    }
    const LONG_PTR fsExStyle = savedWinState_->exStyle
        & ~(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE);

    SetWindowLongPtrW(hwnd, GWL_STYLE, fsStyle);
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, fsExStyle);
    SetWindowPos(
        hwnd,
        HWND_TOP,
        targetRect.x(),
        targetRect.y(),
        targetRect.width(),
        targetRect.height(),
        SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
    markTaskbarFullscreen(hwnd, true);
#else
    window->showFullScreen();
#endif
}

void WindowController::exitFullscreen(QWindow *window) {
    if (!window) {
        return;
    }

#if defined(Q_OS_WIN)
    if (!fullscreen_) {
        if (window->visibility() == QWindow::FullScreen) {
            window->showNormal();
        }
        return;
    }

    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (hwnd) {
        markTaskbarFullscreen(hwnd, false);
        if (savedWinState_ && savedWinState_->valid) {
            SetWindowLongPtrW(hwnd, GWL_STYLE, savedWinState_->style & ~static_cast<LONG_PTR>(WS_MAXIMIZE));
            SetWindowLongPtrW(hwnd, GWL_EXSTYLE, savedWinState_->exStyle);
            SetWindowPlacement(hwnd, &savedWinState_->placement);
            SetWindowPos(
                hwnd,
                nullptr,
                0,
                0,
                0,
                0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            savedWinState_->valid = false;
        } else {
            window->showNormal();
        }
    }

    fullscreen_ = false;
    emit fullscreenChanged();
#else
    window->showNormal();
#endif
}

void WindowController::toggleFullscreen(QWindow *window) {
    if (!window) {
        return;
    }
#if defined(Q_OS_WIN)
    if (fullscreen_) {
        exitFullscreen(window);
    } else {
        enterFullscreen(window);
    }
#else
    if (window->visibility() == QWindow::FullScreen) {
        exitFullscreen(window);
    } else {
        enterFullscreen(window);
    }
#endif
}

void WindowController::restoreFromMinimized(QWindow *window) {
    if (!window) {
        return;
    }
#if defined(Q_OS_WIN)
    if (fullscreen_) {
        if (HWND hwnd = reinterpret_cast<HWND>(window->winId())) {
            ShowWindow(hwnd, SW_RESTORE);
            return;
        }
    }
#endif
    window->showNormal();
}
