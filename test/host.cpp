// Native regression tests, no Arduino dependencies or attached hardware.
#include <stdio.h>
#include <stdlib.h>
#include "Controls.h"
#include "Power.h"
#include "Factory.h"

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL line %d: %s\n",__LINE__,#x); exit(1); } } while (0)

static void tap(Controls &d, uint32_t start, uint32_t duration=70) {
    d.tick(start,true,false);
    d.tick(start+duration,false,false);
}
static Controls awake() {
    Controls d;
    tap(d,0);
    d.tick(1070,false,false);
    CHECK(d.phase==Phase::Playing && d.scene.volume==1000);
    return d;
}
static void gestures() {
    Controls s;
    CHECK(s.idle() && !s.scene.volume);
    tap(s,0,1000);
    CHECK(s.idle());
    tap(s,1200,999);
    s.tick(2699,false,false);
    CHECK(s.scene.volume==500 && s.scene.rgb[0]==500);
    for (int i=0; i<4; ++i) {
        uint32_t t=4000+i*2000;
        tap(s,t);
        s.tick(t+370,false,false);
        CHECK(s.settings.mode==i);
        s.tick(t+371,false,false);
        CHECK(s.settings.mode==(i+1)%4);
        s.tick(t+621,false,false);
        CHECK(s.scene.song==i && s.scene.volume==500);
        s.tick(t+871,false,false);
        CHECK(s.scene.song==(i+1)%4 && !s.scene.volume);
        s.tick(t+1371,false,false);
        CHECK(s.phase==Phase::Playing && s.scene.volume==1000);
    }
    const uint32_t intervals[] = {299,300,301};
    for (uint32_t gap : intervals) {
        Controls d=awake();
        tap(d,2000);
        tap(d,2070+gap);
        if (gap<=300) CHECK(d.phase==Phase::Closing && d.settings.mode==0);
        else CHECK(d.phase==Phase::Changing && d.settings.mode==1);
    }
    Controls d=awake();
    tap(d,2000);
    tap(d,2200,1500);
    CHECK(d.active() && d.settings.mode==0 && d.settings.level==850);
    tap(d,4000,5000);
    CHECK(d.settings.level==1000 && !d.settings.up);
    tap(d,10000,4000);
    CHECK(d.settings.level==100 && d.settings.up);
    d.tick(15000,false,false);
    CHECK(d.settings.mode==0);
    Controls wrap=awake();
    tap(wrap,UINT32_MAX-150);
    tap(wrap,100);
    CHECK(wrap.phase==Phase::Closing);
}

static void memory() {
    Controls d=awake();
    tap(d,2000);
    d.tick(2371,false,false);
    tap(d,4000,2334);
    CHECK(d.settings.level==600 && d.settings.up && d.settings.mode==1);
    uint32_t before=d.settings.encode();
    tap(d,6500);
    tap(d,6700);
    d.tick(7270,false,false);
    CHECK(d.scene.volume==300 && d.scene.rgb[2]==300);
    d.tick(7770,false,false);
    CHECK(d.idle() && d.settings.encode()==before && !d.scene.volume);
    d.tick(7800,false,true);
    d.tick(7900,false,false);
    CHECK(d.idle());
    Controls cold;
    CHECK(!cold.settings.restore(0) && !cold.settings.restore(0xA10103ff));
    CHECK(cold.settings.restore(before) && cold.idle());
    tap(cold,8000);
    CHECK(cold.scene.song==1 && cold.scene.volume==0);
    cold.tick(9070,false,false);
    CHECK(cold.scene.song==1 && cold.scene.volume==600 && cold.settings.up);
    tap(cold,9200,2000);
    CHECK(cold.settings.level==900 && !cold.settings.up);
}

static void battery() {
    // Arbitrary test units. Never use these for a real cell.
    Power bench;
    bench.update(1,0,true);
    CHECK(!bench.calibrated() && !bench.blocked && !bench.full);
    Power p({100,150,180,200, 200,200,500,300,1000});
    Controls d=awake();
    d.settings.level=640;
    d.settings.mode=2;
    uint32_t before=d.settings.encode();
    for (int t=2000; t<=2600; t+=100) {
        p.update(t,210,t<2500);
        d.tick(t,false,p.blocked);
        if (t==2400) CHECK(p.full);
    }
    CHECK(!p.full && !p.white(2600) && d.active() && p.scale==1000);
    for (int t=2700; t<=4300; t+=100) p.update(t,120,false);
    CHECK(!p.blocked && p.scale<1000 && p.scale>=100);
    p.update(4400,90,false);
    p.update(4500,130,false);
    CHECK(!p.blocked);
    for (int t=4600; t<=4800; t+=100) p.update(t,90,false);
    d.tick(4800,false,p.blocked);
    CHECK(p.blocked && !p.scale && d.phase==Phase::Low && !d.scene.volume);
    for (int t=4900; t<=8500; t+=100) p.update(t,210,false);
    CHECK(p.blocked);
    for (int t=8600; t<=9000; t+=100) p.update(t,210,true);
    CHECK(p.blocked);
    p.update(9100,210,true);
    d.tick(9100,false,p.blocked);
    d.tick(10100,false,p.blocked);
    CHECK(!p.blocked && d.active() && d.settings.encode()==before && d.scene.volume==640);
    p.update(10200,0,true);
    CHECK(p.blocked);
}

static void touchAndFixture() {
    Touch pad;
    for (unsigned i=0; i<cfg::baselineSamples; ++i) pad.sample(i*10,1000);
    pad.sample(1000,1300);
    pad.sample(1039,1300);
    CHECK(!pad.down);
    pad.sample(1040,1300);
    pad.sample(1100,1170);
    CHECK(pad.down);
    pad.sample(1200,1000);
    pad.sample(1240,1000);
    CHECK(!pad.down);
    Factory f;
    CHECK(f.command("LED_RED",1,true,false)==Reply::Ignored);
    CHECK(f.command("FACTORY ENTER",2,false,false)==Reply::Busy);
    CHECK(f.command("FACTORY ENTER",3,true,false)==Reply::Entered);
    CHECK(f.command("MODE_4",5,true,false)==Reply::Started && f.mode==3);
    CHECK(f.command("MODE_5",6,true,false)==Reply::Bad && f.test==Test::Off);
    CHECK(f.command("MOTOR_TEST",7,true,false)==(cfg::motorQualified?Reply::Started:Reply::Locked));
    f.command("AUDIO_LEFT",8,true,false);
    CHECK(f.test==Test::Left && !f.tick(9,false));
    CHECK(f.tick(8+cfg::toneMs,false) && f.test==Test::Off);
    CHECK(f.tick(8+cfg::factoryTimeoutMs,false) && !f.enabled);
    f.command("FACTORY ENTER",70000,true,false);
    f.command("LED_BLUE",70001,true,false);
    CHECK(f.tick(70002,true) && !f.enabled && f.test==Test::Off);
}

static void interruptions() {
    Controls d=awake();
    tap(d,1200);
    tap(d,1400);
    d.tick(1500,false,true);
    d.tick(4500,false,false);
    CHECK(d.idle()); // cutoff must not undo an intentional shutdown
    d.tick(5000,true,true);
    d.tick(6000,true,false);
    d.tick(6100,false,false);
    CHECK(d.idle());
    tap(d,6200);
    d.tick(6500,false,false);
    CHECK(d.active() && d.scene.volume==230);
    d.tick(6600,true,false);
    d.tick(7600,true,false);
    d.tick(8100,true,false);
    CHECK(d.holding() && d.settings.level==850);
    d.tick(8200,true,true);
    CHECK(!d.holding() && !d.active() && d.scene.volume==0);
    d.tick(8300,true,false);
    d.tick(8400,false,false);
    d.tick(9400,false,false);
    CHECK(d.settings.level==850 && d.settings.mode==0 && d.scene.volume==850);
    d.abort(false);
    CHECK(d.idle() && !d.scene.volume);
    Power p({100,150,180,200, 200,200,500,300,1000});
    p.update(0,150,false);
    p.update(200,150,false);
    CHECK(p.scale<1000);
    p.update(210,100,false);
    p.update(409,100,false);
    CHECK(!p.blocked);
    p.update(410,100,false);
    CHECK(p.blocked);
    for (int i=500; i<=5000; i+=100) p.update(i,180,true);
    CHECK(!p.blocked && p.scale==1000 && !p.full);
    for (int i=5100; i<=9500; i+=100) p.update(i,200,true);
    CHECK(p.full);
    p.update(9600,180,true);
    CHECK(p.full);
    p.update(9700,180,false);
    CHECK(!p.full);
}
int main() {
    gestures();
    memory();
    battery();
    touchAndFixture();
    interruptions();
    printf("PASS %d checks\n",checks);
}
