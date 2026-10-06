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
    s.raw_axes[3]=s.device_axes[3]=.9;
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
    const auto between=*t.sample(std::chrono::microseconds{90000});
    require(between.device_axes[0]>.1&&between.device_axes[0]<.9,"Intermediate trajectory must stay between measured endpoints");
    close(between.device_axes[0]+between.device_axes[5],1);
    close(t.sample(std::chrono::microseconds{100000})->device_axes[0],.9);
    close(t.sample(std::chrono::microseconds{200000})->device_axes[0],.9);
    require(t.clock_regressed("world",1000),"A world-clock restart must be recognized");
    push(t,.2,1000,210000); close(t.sample(std::chrono::microseconds{210000})->device_axes[0],.2);
    push(t,.8,21000,230000,"other-hand"); close(t.sample(std::chrono::microseconds{230000})->device_axes[0],.8);
    t.push(pose(.4),{},std::chrono::microseconds{250000},"unknown","contact");
    require(!t.sample(std::chrono::microseconds{250000}),"Legacy unclocked data must retain its direct path");
    MotionTimeline curve;
    push(curve,.1,0,100000);push(curve,.9,20000,100000);
    push(curve,.1,40000,100000);push(curve,.1,60000,100000);
    double previous=.1;
    for(int i=0;i<=60;++i){
        const auto value=curve.sample(std::chrono::microseconds{100000+i*1000})->device_axes;
        require(value[0]>=.1-1e-12&&value[0]<=.9+1e-12,"Cubic reconstruction must not overshoot observed extrema");
        close(value[0]+value[5],1);close(value[3],.9);
        if(i<=20)require(value[0]>=previous-1e-12,"Rising segment must remain monotonic");
        else require(value[0]<=previous+1e-12,"Falling segment must remain monotonic");
        if(i==20)close(value[0],.9);if(i>=40)close(value[0],.1);
        previous=value[0];
    }
    MotionTimeline smooth;
    push(smooth,.1,0,100000);push(smooth,.9,20000,100000);push(smooth,.1,40000,100000);push(smooth,.1,60000,100000);
    const auto near_peak=smooth.sample(std::chrono::microseconds{119900})->device_axes[0];
    require(.9-near_peak<.0001,"Observed reversal must flatten smoothly at its sampled peak");
    MotionTimeline irregular;
    push(irregular,.1,0,100000);push(irregular,.4,15000,100000);
    push(irregular,.9,40000,100000);push(irregular,.2,60000,100000);
    for(int i=0;i<=60;++i){const auto value=irregular.sample(std::chrono::microseconds{100000+i*1000})->device_axes;
        const auto low=i<=15?.1:i<=40?.4:.2,high=i<=15?.4:.9;
        require(value[0]>=low-1e-12&&value[0]<=high+1e-12,"Uneven capture intervals must preserve each segment's bounds");
        close(value[0]+value[5],1);
    }
    MotionTimeline delayed;
    for(int i=0;i<=62;++i){const auto source=i*20000LL;const auto received=source+(i>=32?100000:0);
        push(delayed,i*.01,source,received);(void)delayed.sample(std::chrono::microseconds{received});}
    push(delayed,.63,1241000,1341000);
    require(delayed.sample(std::chrono::microseconds{1341000})->device_axes[0]>=.62,"A changing arrival offset must never reverse the playback cursor");
    std::cout << "Source timing, batch peaks, shared axes and binding checks passed\n";
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; } }
