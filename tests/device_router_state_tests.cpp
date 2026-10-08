#include "device_router.hpp"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QTimer>
#include <QThread>
#include <QWebSocketServer>

#include <cstdlib>
#include <iostream>
#include <functional>
#include <vector>

namespace {

bool deliver_intiface_message(DeviceRouter& router, const QJsonObject& message) {
    const auto payload = QString::fromUtf8(
        QJsonDocument(QJsonArray{message}).toJson(QJsonDocument::Compact));
    return QMetaObject::invokeMethod(
        &router, "on_intiface_message", Qt::DirectConnection, Q_ARG(QString, payload));
}

QJsonObject position_device(const int device_index) {
    return QJsonObject{
        {"DeviceIndex", device_index},
        {"DeviceName", "Test Position Device"},
        {"DeviceFeatures", QJsonObject{{"0", QJsonObject{
            {"FeatureIndex", 0},
            {"Output", QJsonObject{{"HwPositionWithDuration", QJsonObject{
                {"Value", QJsonArray{0, 100}},
                {"Duration", QJsonArray{0, 100000}}
            }}}}
        }}}}
    };
}

QTimer* timed_position_timer(DeviceRouter& router) {
    const auto timers = router.findChildren<QTimer*>(QString(), Qt::FindDirectChildrenOnly);
    for (auto* timer : timers) {
        if (!timer->isSingleShot() &&
            timer->interval() == intiface_protocol::kTimedPositionIntervalMs) {
            return timer;
        }
    }
    return nullptr;
}

bool wait_for(const std::function<bool()>& ready, int maximum_ms=1500) {
    QElapsedTimer elapsed;elapsed.start();
    while(!ready()&&elapsed.elapsed()<maximum_ms){QCoreApplication::processEvents();QThread::msleep(2);}
    return ready();
}

bool slow_timed_transport_test() {
    QWebSocketServer server("MotionBridge local test",QWebSocketServer::NonSecureMode);
    if(!server.listen(QHostAddress::LocalHost,0))return false;
    QWebSocket* peer=nullptr;bool handshake_seen=false;std::vector<int> durations;
    QObject::connect(&server,&QWebSocketServer::newConnection,&server,[&]{
        peer=server.nextPendingConnection();
        QObject::connect(peer,&QWebSocket::textMessageReceived,&server,[&](const QString& payload){
            for(const auto& value:QJsonDocument::fromJson(payload.toUtf8()).array()){
                const auto packet=value.toObject();handshake_seen=true;
                const auto command=packet["OutputCmd"].toObject()["Command"].toObject()["HwPositionWithDuration"].toObject();
                if(!command.isEmpty())durations.push_back(command["Duration"].toInt());
            }
        });
    });
    DeviceRouter router;router.set_mode(DeviceRouter::Mode::Intiface);
    router.set_intiface_url(QUrl(QString("ws://127.0.0.1:%1").arg(server.serverPort())));router.set_armed(true);
    if(!wait_for([&]{return peer&&handshake_seen;}))return false;
    if(!deliver_intiface_message(router,QJsonObject{{"DeviceAdded",position_device(11)}})||!router.armed())return false;
    QElapsedTimer clock;clock.start();
    while(clock.elapsed()<700){
        motion_bridge::Axes axes;axes[0]=.2+.04*clock.elapsed()/1000.0;
        router.send(axes,std::chrono::milliseconds{20});QCoreApplication::processEvents();QThread::msleep(5);
    }
    if(durations.size()<3||durations[1]<150||durations[1]>350||durations[2]<150||durations[2]>350)return false;
    router.set_intiface_target_time(false,65);
    motion_bridge::Axes jump;jump[0]=.9;router.send(jump,std::chrono::milliseconds{20});
    const auto count=durations.size();
    if(!wait_for([&]{return durations.size()>count;})||durations.back()!=65)return false;
    router.emergency_stop();if(peer)peer->deleteLater();
    return true;
}

bool slow_udp_refresh_test() {
    QUdpSocket receiver;if(!receiver.bind(QHostAddress::LocalHost,quint16{0}))return false;
    DeviceRouter router;router.set_mode(DeviceRouter::Mode::Wifi);
    router.set_wifi_endpoint("127.0.0.1",receiver.localPort());router.set_armed(true);
    int previous_position=-1,previous_duration=0;bool slow_segment=false,remaining_segment=false;
    QElapsedTimer clock;clock.start();
    while(clock.elapsed()<450){
        motion_bridge::Axes axes;axes[0]=.2+.001*clock.elapsed()/1000.0;
        router.send(axes,std::chrono::milliseconds{20});QCoreApplication::processEvents();
        while(receiver.hasPendingDatagrams()){
            QByteArray data;data.resize(static_cast<int>(receiver.pendingDatagramSize()));receiver.readDatagram(data.data(),data.size());
            const auto command=QString::fromLatin1(data).section(' ',0,0);
            const int position=command.mid(2,4).toInt(),duration=command.mid(7).toInt();
            if(previous_position>=0&&position!=previous_position){if(duration<70||duration>140)return false;slow_segment=true;}
            if(position==previous_position&&previous_duration>40){if(duration>=previous_duration||duration<20)return false;remaining_segment=true;}
            previous_position=position;previous_duration=duration;
        }
        QThread::msleep(15);
    }
    router.emergency_stop();return slow_segment&&remaining_segment;
}

} // namespace

int main(int argc, char** argv) {
    QCoreApplication application(argc, argv);
    QUdpSocket state_sink;
    QWebSocketServer state_server("MotionBridge isolated state test",QWebSocketServer::NonSecureMode);
    if(!state_sink.bind(QHostAddress::LocalHost,quint16{0})||!state_server.listen(QHostAddress::LocalHost,0))return EXIT_FAILURE;
    DeviceRouter router;
    router.set_wifi_endpoint("127.0.0.1",state_sink.localPort());
    router.set_intiface_url(QUrl(QString("ws://127.0.0.1:%1").arg(state_server.serverPort())));

    router.set_mode(DeviceRouter::Mode::Usb);
    router.set_armed(true);
    if (router.armed() || router.arming()) {
        std::cerr << "USB without a selected port was not reported as failed\n";
        return EXIT_FAILURE;
    }

    router.set_usb_port(QStringLiteral("MOTIONBRIDGE_TEST_MISSING_PORT"));
    router.set_armed(true);
    if (router.armed() || !router.arming()) {
        std::cerr << "Unavailable USB port did not enter automatic reconnect\n";
        return EXIT_FAILURE;
    }
    router.set_auto_reconnect(false);
    if (router.armed() || router.arming()) {
        std::cerr << "Disabling USB automatic reconnect did not disarm output\n";
        return EXIT_FAILURE;
    }
    router.set_auto_reconnect(true);

    router.set_mode(DeviceRouter::Mode::Wifi);
    router.set_armed(true);
    if (!router.armed() || router.arming()) {
        std::cerr << "Connectionless Wi-Fi UDP output was not reported as locally armed\n";
        return EXIT_FAILURE;
    }
    if (!QMetaObject::invokeMethod(
            &router, "on_wifi_error", Qt::DirectConnection,
            Q_ARG(QAbstractSocket::SocketError, QAbstractSocket::NetworkError)) ||
        router.armed() || !router.arming()) {
        std::cerr << "Wi-Fi socket error did not enter automatic reconnect\n";
        return EXIT_FAILURE;
    }
    router.emergency_stop();

    router.set_mode(DeviceRouter::Mode::Intiface);
    router.set_armed(true);
    if (router.armed() || !router.arming()) {
        std::cerr << "Intiface was reported ARMED before device discovery completed\n";
        return EXIT_FAILURE;
    }

    const QJsonObject unsupported_device{
        {"DeviceAdded", QJsonObject{
            {"DeviceIndex", 3},
            {"DeviceName", "Input Only Device"},
            {"DeviceFeatures", QJsonObject{}}
        }}
    };
    if (!deliver_intiface_message(router, unsupported_device) ||
        router.armed() || !router.arming()) {
        std::cerr << "Unsupported Intiface device incorrectly cancelled discovery\n";
        return EXIT_FAILURE;
    }

    const auto supported_device = position_device(7);
    if (!deliver_intiface_message(router, QJsonObject{{"DeviceAdded", supported_device}}) ||
        !router.armed() || router.arming()) {
        std::cerr << "Compatible Intiface position device did not complete arming\n";
        return EXIT_FAILURE;
    }
    const auto* output_timer = timed_position_timer(router);
    if (output_timer == nullptr || !output_timer->isActive() ||
        output_timer->timerType() != Qt::PreciseTimer) {
        std::cerr << "Timed Intiface device did not start its precise 20 Hz clock\n";
        return EXIT_FAILURE;
    }

    if (!deliver_intiface_message(router, QJsonObject{{"DeviceRemoved", QJsonObject{{"DeviceIndex", 7}}}}) ||
        router.armed() || !router.arming()) {
        std::cerr << "Removing the selected Intiface device did not enter automatic reconnect\n";
        return EXIT_FAILURE;
    }
    if (output_timer->isActive()) {
        std::cerr << "Timed Intiface clock remained active after device removal\n";
        return EXIT_FAILURE;
    }

    if (!deliver_intiface_message(router, QJsonObject{{"DeviceAdded", supported_device}}) ||
        !router.armed() || router.arming()) {
        std::cerr << "Reappearing Intiface device did not resume requested output\n";
        return EXIT_FAILURE;
    }

    if (!QMetaObject::invokeMethod(&router, "on_intiface_disconnected", Qt::DirectConnection) ||
        router.armed() || !router.arming()) {
        std::cerr << "Unexpected Intiface server disconnect did not schedule reconnect\n";
        return EXIT_FAILURE;
    }

    router.emergency_stop();
    if (!deliver_intiface_message(router, QJsonObject{{"DeviceAdded", supported_device}}) ||
        router.armed() || router.arming()) {
        std::cerr << "Intiface DeviceAdded rearmed output after an explicit stop\n";
        return EXIT_FAILURE;
    }

    router.set_armed(true);
    if (!deliver_intiface_message(router, QJsonObject{{"DeviceAdded", supported_device}}) ||
        !router.armed() || router.arming()) {
        std::cerr << "Compatible Intiface device did not rearm for reconnect-disabled test\n";
        return EXIT_FAILURE;
    }
    router.set_auto_reconnect(false);
    if (!QMetaObject::invokeMethod(&router, "on_intiface_disconnected", Qt::DirectConnection) ||
        router.armed() || router.arming()) {
        std::cerr << "Disabled automatic reconnect did not leave output disarmed\n";
        return EXIT_FAILURE;
    }

    router.set_auto_reconnect(true);
    router.set_armed(true);
    router.emergency_stop();
    if (!deliver_intiface_message(router, QJsonObject{{"DeviceAdded", supported_device}}) ||
        router.armed() || router.arming()) {
        std::cerr << "Intiface DeviceAdded rearmed output after an explicit stop\n";
        return EXIT_FAILURE;
    }

    std::cout << "Device router state tests passed\n";
    if(!slow_timed_transport_test()||!slow_udp_refresh_test()){
        std::cerr<<"Slow transport duration or repeated-target deadline test failed\n";return EXIT_FAILURE;
    }
    std::cout << "Slow transport timing and manual duration checks passed\n";
    return EXIT_SUCCESS;
}
