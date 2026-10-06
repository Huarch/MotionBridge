#include "motion_bridge/motion_timeline.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace motion_bridge;
namespace {
void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
void close(double a, double b) { require(std::abs(a-b)<1e-8,"Timeline value differs"); }
EngineSnapshot pose(double stroke) {
    EngineSnapshot s; s.state=MotionState::Active; s.contact.valid=true; s.contact.rotation_valid=true;
    s.raw_axes[0]=s.device_axes[0]=stroke;
    s.raw_axes[5]=s.device_axes[5]=1-stroke;
    return s;
}
void push(MotionTimeline& t, double value, std::int64_t source, std::int64_t received, const char* binding="contact") {
    t.push(pose(value),source,std::chrono::microseconds{received},"world",binding,20000);
}
}
int main() { try {
    MotionTimeline t;
    push(t,.1,0,40000); push(t,.9,20000,40000);
    close(t.sample(std::chrono::microseconds{40000})->device_axes[0],.1);
    close(t.sample(std::chrono::microseconds{60000})->device_axes[0],.9);
    push(t,.1,40000,80000); push(t,.9,60000,80000);
    close(t.sample(std::chrono::microseconds{80000})->device_axes[0],.1);
    close(t.sample(std::chrono::microseconds{100000})->device_axes[0],.9);
    const auto between=*t.sample(std::chrono::microseconds{90000});
    close(between.device_axes[0],.5); close(between.device_axes[5],.5);
    close(t.sample(std::chrono::microseconds{200000})->device_axes[0],.9);
    require(t.clock_regressed("world",1000),"A world-clock restart must be recognized");
    push(t,.2,1000,210000); close(t.sample(std::chrono::microseconds{210000})->device_axes[0],.2);
    push(t,.8,21000,230000,"other-hand"); close(t.sample(std::chrono::microseconds{230000})->device_axes[0],.8);
    t.push(pose(.4),{},std::chrono::microseconds{250000},"unknown","contact");
    require(!t.sample(std::chrono::microseconds{250000}),"Legacy unclocked data must retain its direct path");
    std::cout << "Source timing, batch peaks, shared axes and binding checks passed\n";
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; } }
