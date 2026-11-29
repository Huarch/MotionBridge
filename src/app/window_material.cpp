#include "window_material.hpp"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QPlatformSurfaceEvent>
#include <QSettings>
#include <QTimer>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif

WindowMaterial::WindowMaterial(QObject* parent) : QObject(parent) {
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
    update_state(false, false);
    if (target_) {
        target_->installEventFilter(this);
        connect(target_, &QWindow::visibleChanged, this, &WindowMaterial::refresh);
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
    refresh();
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
        const MARGINS frame{-1, -1, -1, -1};
        frame_applied = SUCCEEDED(DwmExtendFrameIntoClientArea(hwnd, &frame));
        owns_frame_ = frame_applied;
        const int rounded = 2; // DWMWCP_ROUND
        DwmSetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(33), &rounded, sizeof(rounded));
    } else if (owns_frame_) {
        const MARGINS frame{};
        DwmExtendFrameIntoClientArea(hwnd, &frame);
        owns_frame_ = false;
    }
    update_state(applied && frame_applied, allowed);
#else
    update_state(false, false);
#endif
}

bool WindowMaterial::eventFilter(QObject* watched, QEvent* event) {
    if (watched == target_ && event->type() == QEvent::PlatformSurface) {
        const auto* surface = static_cast<QPlatformSurfaceEvent*>(event);
        if (surface->surfaceEventType() == QPlatformSurfaceEvent::SurfaceAboutToBeDestroyed) {
            owns_frame_ = false;
            update_state(false, false);
        } else {
            QTimer::singleShot(0, this, &WindowMaterial::refresh);
        }
    }
    return QObject::eventFilter(watched, event);
}

bool WindowMaterial::nativeEventFilter(const QByteArray& type, void* message, qintptr* result) {
    Q_UNUSED(result)
#ifdef Q_OS_WIN
    if (type == "windows_generic_MSG" || type == "windows_dispatcher_MSG") {
        const auto* msg = static_cast<const MSG*>(message);
        if (msg->message == WM_SETTINGCHANGE || msg->message == WM_THEMECHANGED
            || msg->message == WM_DWMCOMPOSITIONCHANGED || msg->message == WM_POWERBROADCAST)
            QTimer::singleShot(0, this, &WindowMaterial::refresh);
    }
#else
    Q_UNUSED(type)
    Q_UNUSED(message)
#endif
    return false;
}
