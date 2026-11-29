#include "motion_bridge_settings.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <cstdlib>
#include <iostream>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

int main(int argc, char** argv) {
    QCoreApplication application(argc, argv);
    QTemporaryDir temporary;
    if (!temporary.isValid()) return 1;
    const auto root = QDir(temporary.path()).filePath("portable folder/便携版");
    const auto runtime = QDir(root).filePath("cache/runtime/build-one");
    QDir().mkpath(runtime);
    QFile marker(QDir(runtime).filePath("portable.mode"));
    if (!marker.open(QIODevice::WriteOnly)) return 2;
    marker.close();
    const auto previous = qgetenv("MOTIONBRIDGE_PORTABLE_ROOT");
#ifdef Q_OS_WIN
    SetEnvironmentVariableW(L"MOTIONBRIDGE_PORTABLE_ROOT", reinterpret_cast<LPCWSTR>(root.utf16()));
#else
    qputenv("MOTIONBRIDGE_PORTABLE_ROOT", root.toUtf8());
#endif
    auto settings = motion_bridge_settings(runtime);
    const auto expected = QDir(root).filePath("config/motion-bridge.ini");
    if (QDir::cleanPath(settings.fileName()) != QDir::cleanPath(expected)) {
        std::cerr << "Settings root mismatch: " << settings.fileName().toStdString() << " expected " << expected.toStdString() << '\n';
        return 3;
    }
    settings.clear();
    settings.setValue("portable-test", "preserved");
    settings.sync();
    const auto second_runtime = QDir(root).filePath("cache/runtime/build-two");
    QDir().mkpath(second_runtime);
    if (!QFile::copy(marker.fileName(), QDir(second_runtime).filePath("portable.mode"))) return 4;
    if (motion_bridge_settings(second_runtime).value("portable-test").toString() != u"preserved") return 5;
    qunsetenv("MOTIONBRIDGE_PORTABLE_ROOT");
    auto legacy = motion_bridge_settings(runtime);
    if (QDir::cleanPath(legacy.fileName()) != QDir::cleanPath(QDir(runtime).filePath("config/motion-bridge.ini"))) return 6;
    if (!previous.isNull()) qputenv("MOTIONBRIDGE_PORTABLE_ROOT", previous);
    std::cout << "Portable root, Unicode path, upgrade retention and legacy layout passed.\n";
}
