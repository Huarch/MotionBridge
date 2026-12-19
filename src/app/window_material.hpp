#pragma once

#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QWindow>

class WindowMaterial : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
    Q_PROPERTY(QWindow* target READ target WRITE set_target NOTIFY targetChanged)
    Q_PROPERTY(bool dark READ dark WRITE set_dark NOTIFY darkChanged)
    Q_PROPERTY(QString material READ material WRITE set_material NOTIFY materialSelectionChanged)
    Q_PROPERTY(bool alwaysOnTop READ always_on_top WRITE set_always_on_top NOTIFY alwaysOnTopChanged)
    Q_PROPERTY(bool active READ active NOTIFY materialChanged)
    Q_PROPERTY(bool transparencyAllowed READ transparency_allowed NOTIFY materialChanged)
public:
    explicit WindowMaterial(QObject* parent = nullptr);
    ~WindowMaterial() override;
    QWindow* target() const { return target_; }
    void set_target(QWindow* window);
    bool dark() const { return dark_; }
    void set_dark(bool value);
    QString material() const { return material_; }
    void set_material(const QString& value);
    bool always_on_top() const { return always_on_top_; }
    void set_always_on_top(bool value);
    bool active() const { return active_; }
    bool transparency_allowed() const { return transparency_allowed_; }
    Q_INVOKABLE void prepareBeforeShow();
    bool nativeEventFilter(const QByteArray& type, void* message, qintptr* result) override;
signals:
    void targetChanged();
    void darkChanged();
    void materialSelectionChanged();
    void alwaysOnTopChanged();
    void materialChanged();
protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
private:
    void schedule_rebind();
    void schedule_refresh();
    void refresh();
    void update_caption_color();
    void update_topmost();
    void update_state(bool active, bool allowed);
    QPointer<QWindow> target_;
    bool dark_ = true;
    QString material_{"acrylic"};
    bool always_on_top_ = false;
    bool active_ = false;
    bool transparency_allowed_ = false;
    bool owns_frame_ = false;
    bool rebind_backdrop_ = true;
    bool refresh_after_frame_ = false;
    QTimer refresh_timer_;
};
