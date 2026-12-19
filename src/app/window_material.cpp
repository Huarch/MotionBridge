#include "window_material.hpp"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QPlatformSurfaceEvent>
#include <QQuickWindow>
#include <QSettings>
#include <QTimer>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif

WindowMaterial::WindowMaterial(QObject* parent) : QObject(parent) {
    refresh_timer_.setSingleShot(true);
    refresh_timer_.setInterval(0);
    connect(&refresh_timer_, &QTimer::timeout, this, &WindowMaterial::refresh);
    QCoreApplication::instance()->installNativeEventFilter(this);
}

WindowMaterial::~WindowMaterial() {
    if (auto* app = QCoreApplication::instance()) app->removeNativeEventFilter(this);
}

void WindowMaterial::set_target(QWindow* window) {
    if (target_ == window) return;
    if (target_) {
        target_->removeEventFilter(this);
        disconnect(target_, nullptr, this, nullptr);
    }
    target_ = window;
    owns_frame_ = false;
    rebind_backdrop_ = true;
    refresh_after_frame_ = true;
    refresh_timer_.stop();
    update_state(false, false);
    if (target_) {
        target_->installEventFilter(this);
        connect(target_, &QWindow::visibleChanged, this, [this](bool visible) {
            if (visible) schedule_refresh();
        });
        if (auto* quick = qobject_cast<QQuickWindow*>(target_.data())) {
            connect(quick, &QQuickWindow::sceneGraphInitialized, this,
                    &WindowMaterial::schedule_refresh, Qt::QueuedConnection);
            connect(quick, &QQuickWindow::frameSwapped, this, [this] {
                if (!refresh_after_frame_) return;
                refresh_after_frame_ = false;
                rebind_backdrop_ = true;
                refresh();
            }, Qt::QueuedConnection);
        }
    }
    emit targetChanged();
    refresh();
}

void WindowMaterial::set_dark(bool value) {
    if (dark_ == value) return;
    dark_ = value;
    emit darkChanged();
    refresh();
}

void WindowMaterial::update_state(bool active, bool allowed) {
    if (active_ == active && transparency_allowed_ == allowed) return;
    active_ = active;
    transparency_allowed_ = allowed;
    emit materialChanged();
}

void WindowMaterial::set_material(const QString& value) {
    if (value != "acrylic" && value != "mica" && value != "none") return;
    if (material_ == value) return;
    material_ = value;
    emit materialSelectionChanged();
    rebind_backdrop_ = true;
    refresh();
}

void WindowMaterial::prepareBeforeShow() {
#ifdef Q_OS_WIN
    if (!target_ || QGuiApplication::platformName() != "windows") return;
    if (!target_->handle()) target_->create();
    rebind_backdrop_ = false;
    refresh_after_frame_ = true;
    refresh();
#endif
}

void WindowMaterial::schedule_rebind() {
    rebind_backdrop_ = true;
    refresh_after_frame_ = true;
    schedule_refresh();
}

void WindowMaterial::schedule_refresh() {
    if (!refresh_timer_.isActive()) refresh_timer_.start();
}

void WindowMaterial::refresh() {
#ifdef Q_OS_WIN
    // Never create a native window for offscreen tests or before Qt owns its surface.
    if (!target_ || !target_->handle() || QGuiApplication::platformName() != "windows") {
        update_state(false, false);
        return;
    }
    HIGHCONTRASTW contrast{};
    contrast.cbSize = sizeof(contrast);
    const bool high_contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0)
        && (contrast.dwFlags & HCF_HIGHCONTRASTON);
    SYSTEM_POWER_STATUS power{};
    const bool energy_saver = GetSystemPowerStatus(&power) && power.SystemStatusFlag == 1;
    QSettings settings("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                       QSettings::NativeFormat);
    BOOL composition = FALSE;
    const bool allowed = material_ != "none" && SUCCEEDED(DwmIsCompositionEnabled(&composition)) && composition
        && settings.value("EnableTransparency", 1).toBool() && !high_contrast && !energy_saver;
    const auto hwnd = reinterpret_cast<HWND>(target_->winId());
    bool frame_changed = false;
    // Standard Win11 frameless DWM backdrop pattern (QWindowKit / PyQt-Frameless-Window):
    // restore native DWM frame style bits (WS_CAPTION | WS_THICKFRAME | min/max)
    // and hide the system title bar via WM_NCCALCSIZE so DWMWA_SYSTEMBACKDROP_TYPE
    // attaches reliably on first show instead of falling back to opaque gray.
    const auto style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    const LONG_PTR native_frame = WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU;
    if ((style & native_frame) != native_frame || (style & WS_POPUP) != 0) {
        SetWindowLongPtrW(hwnd, GWL_STYLE, (style & ~static_cast<LONG_PTR>(WS_POPUP)) | native_frame);
        frame_changed = true;
    }
    const bool rebinding = allowed && rebind_backdrop_;
    if (rebinding) {
        DWM_BLURBEHIND disable_blur{};
        disable_blur.dwFlags = DWM_BB_ENABLE;
        disable_blur.fEnable = FALSE;
        DwmEnableBlurBehindWindow(hwnd, &disable_blur);
        const int none = 1; // DWMSBT_NONE
        DwmSetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(38), &none, sizeof(none));
        if (owns_frame_) {
            const MARGINS frame{};
            DwmExtendFrameIntoClientArea(hwnd, &frame);
            owns_frame_ = false;
        }
        DwmFlush();
        frame_changed = true;
    }
    const BOOL dark = dark_ ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(20), &dark, sizeof(dark));
    // Public Windows 11 22H2 system-backdrop API. Unsupported systems return an
    // error; QML then paints the complete opaque fallback, including the frame.
    const int backdrop = !allowed ? 1 /* DWMSBT_NONE */
        : material_ == "mica" ? 2 /* DWMSBT_MAINWINDOW */ : 3 /* DWMSBT_TRANSIENTWINDOW (desktop acrylic) */;
    const bool applied = SUCCEEDED(DwmSetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(38),
                                                       &backdrop, sizeof(backdrop))) && allowed;
    bool frame_applied = false;
    if (applied) {
        DWM_BLURBEHIND disable_blur{};
        disable_blur.dwFlags = DWM_BB_ENABLE;
        disable_blur.fEnable = FALSE;
        DwmEnableBlurBehindWindow(hwnd, &disable_blur);
        const MARGINS frame{-1, -1, -1, -1};
        frame_applied = SUCCEEDED(DwmExtendFrameIntoClientArea(hwnd, &frame));
        if (owns_frame_ != frame_applied) frame_changed = true;
        owns_frame_ = frame_applied;
        const int corner = target_->visibility() == QWindow::Maximized
            ? 1 /* DWMWCP_DONOTROUND */
            : 2 /* DWMWCP_ROUND */;
        DwmSetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(33), &corner, sizeof(corner));
    } else if (owns_frame_) {
        const MARGINS frame{};
        DwmExtendFrameIntoClientArea(hwnd, &frame);
        owns_frame_ = false;
        frame_changed = true;
    }
    if (frame_changed) {
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER
                     | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        if (auto* quick = qobject_cast<QQuickWindow*>(target_.data())) quick->update();
    }
    update_state(applied && frame_applied, allowed);
    rebind_backdrop_ = false;
#else
    update_state(false, false);
#endif
}

bool WindowMaterial::eventFilter(QObject* watched, QEvent* event) {
    if (watched == target_ && event->type() == QEvent::PlatformSurface) {
        const auto* surface = static_cast<QPlatformSurfaceEvent*>(event);
        if (surface->surfaceEventType() == QPlatformSurfaceEvent::SurfaceAboutToBeDestroyed) {
            owns_frame_ = false;
            rebind_backdrop_ = true;
            refresh_after_frame_ = false;
            refresh_timer_.stop();
            update_state(false, false);
        } else {
            schedule_refresh();
        }
    } else if (watched == target_ && event->type() == QEvent::Hide) {
        rebind_backdrop_ = true;
        refresh_after_frame_ = true;
    } else if (watched == target_ && (event->type() == QEvent::Show
               || event->type() == QEvent::WindowStateChange || event->type() == QEvent::WinIdChange)) {
        schedule_refresh();
    }
    return QObject::eventFilter(watched, event);
}

bool WindowMaterial::nativeEventFilter(const QByteArray& type, void* message, qintptr* result) {
#ifdef Q_OS_WIN
    if (type == "windows_generic_MSG" || type == "windows_dispatcher_MSG") {
        const auto* msg = static_cast<const MSG*>(message);
        const bool own_window = target_ && target_->handle()
            && msg->hwnd == reinterpret_cast<HWND>(target_->winId());
        if (own_window && msg->message == WM_NCCALCSIZE && msg->wParam) {
            if (IsZoomed(msg->hwnd)) {
                auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(msg->lParam);
                const int pad = GetSystemMetrics(SM_CXPADDEDBORDER);
                const int fx = GetSystemMetrics(SM_CXSIZEFRAME) + pad;
                const int fy = GetSystemMetrics(SM_CYSIZEFRAME) + pad;
                params->rgrc[0].left += fx;
                params->rgrc[0].right -= fx;
                params->rgrc[0].top += fy;
                params->rgrc[0].bottom -= fy;
            }
            if (result) *result = 0;
            return true;
        }
        const bool system_change = msg->message == WM_SETTINGCHANGE || msg->message == WM_THEMECHANGED
            || msg->message == WM_DWMCOMPOSITIONCHANGED || msg->message == WM_POWERBROADCAST;
        if (msg->message == WM_DWMCOMPOSITIONCHANGED) rebind_backdrop_ = true;
        const bool restored = own_window && ((msg->message == WM_SHOWWINDOW && msg->wParam)
            || (msg->message == WM_ACTIVATE && LOWORD(msg->wParam) != WA_INACTIVE)
            || msg->message == WM_DWMNCRENDERINGCHANGED);
        if (system_change || restored) schedule_refresh();
    }
#else
    Q_UNUSED(type)
    Q_UNUSED(message)
    Q_UNUSED(result)
#endif
    return false;
}
