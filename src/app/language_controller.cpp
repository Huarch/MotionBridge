#include "language_controller.hpp"

#include "motion_bridge_settings.hpp"

#include <QFont>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlApplicationEngine>

LanguageController::LanguageController(QGuiApplication* application, QObject* parent)
    : QObject(parent), application_(application) {
    auto settings = motion_bridge_settings();
    language_ = normalize(settings.value("ui/language", "auto").toString());
    apply();
}

QString LanguageController::language() const { return language_; }
QString LanguageController::effective_language() const { return effective_language_; }

void LanguageController::set_engine(QQmlApplicationEngine* engine) { engine_ = engine; }

QString LanguageController::normalize(const QString& language) {
    const auto value = language.trimmed().toLower();
    if (value == u"zh" || value == u"zh_cn" || value == u"chinese") return QStringLiteral("zh_CN");
    if (value == u"en" || value == u"english") return QStringLiteral("en");
    return QStringLiteral("auto");
}

void LanguageController::set_language(const QString& language) {
    const auto normalized = normalize(language);
    if (language_ == normalized) return;
    language_ = normalized;
    auto settings = motion_bridge_settings();
    settings.setValue("ui/language", language_);
    settings.sync();
    apply();
    emit languageChanged();
}

void LanguageController::apply() {
    application_->removeTranslator(&translator_);
    effective_language_ = language_ == u"auto"
        ? (QLocale::system().language() == QLocale::Chinese ? QStringLiteral("zh_CN") : QStringLiteral("en"))
        : language_;
    if (effective_language_ == u"zh_CN" && translator_.load(QStringLiteral(":/i18n/motion_bridge_zh_CN.qm"))) {
        application_->installTranslator(&translator_);
    }
    QFont app_font = application_->font();
    if (effective_language_ == u"zh_CN") {
        app_font.setFamilies({QStringLiteral("Microsoft YaHei UI"), QStringLiteral("Segoe UI Variable")});
    } else {
        app_font.setFamilies({QStringLiteral("Segoe UI Variable"), QStringLiteral("Microsoft YaHei UI")});
    }
    app_font.setPixelSize(14);
    application_->setFont(app_font);
    if (engine_ != nullptr) engine_->retranslate();
}
