#include <cassert>
#include <cstdio>
#include "Durum.h"
enum AutoMode { Manual, Lapse, Detect };
enum { Interval, Motion, Live };
AutoMode running = Manual;
struct CameraSettings {
  uint8_t v[2];
} cfg{};
const unsigned intervals[] = {5, 10, 30, 60, 300};
struct {
  uint32_t card = 23;
  bool ready() { return card != 0; }
} storage;
struct {
  bool fault = false;
  bool enabled = false;
  bool shooting() { return enabled; }
} films;
using Snapshot = Settings41<CameraSettings>;
Session41 session41;
Snapshot saved{};
bool sdError = false, showOffer = false, prior = false, saveFail = false, shotOK = true, limit = false;
int mode = Live, sensor = 1, *camera = &sensor, count = 0;
uint32_t clockMS = 0, nextAuto = 0, nextShot = 0, sdId = 1, reviewUntil = 0;
uint8_t leftShots = 0;
uint32_t millis() { return clockMS; }
bool due(uint32_t t) { return (int32_t)(clockMS - t) >= 0; }
void notice(const char *) {}
bool full() { return limit; }
void changed() {}
bool saveNow() {
  if (saveFail)
    return false;
  saved.config = cfg;
  session41.write(saved);
  return true;
}
void schedule(uint8_t n) {
  leftShots = n;
  nextShot = clockMS;
}
bool shoot() {
  ++count;
  return shotOK;
}
#include "Otomatik.h"
void cycle() {
  running = Manual;
  leftShots = 0;
  clockMS = 0;
  nextAuto = nextShot = 0;
  session41 = Session41{};
  session41.restore(saved);
  cfg = saved.config;
  showOffer = true;
  prior = false;
}
int main() {
  for (int i = 0; i < 5; i++) {
    cfg.v[Interval] = i;
    cfg.v[Motion] = 2;
    assert(startAuto(Lapse));
    cycle();
    count = 0;
    assert(waitingJob() && canContinue() && saved.creative);
    clockMS = 390000;
    tickShot();
    assert(!count);
    storage.card = 0;
    assert(!continueJob());
    storage.card = 81;
    assert(!continueJob() && !startAuto(Detect));
    storage.card = 23;
    camera = nullptr;
    assert(!continueJob());
    camera = &sensor;
    films.fault = true;
    assert(!continueJob());
    films.fault = false;
    limit = true;
    assert(!continueJob());
    limit = false;
    sdError = true;
    assert(!continueJob());
    sdError = false;
    cfg.v[Interval] = 0;
    clockMS = 0xfffffe00;
    assert(continueJob() && running == Lapse && !waitingJob() && !showOffer);
    assert(!continueJob() && !startAuto(Lapse));
    clockMS += intervals[i] * 1000 - 1;
    tickShot();
    assert(count == 0);
    clockMS++;
    tickShot();
    assert(count == 1);
    clockMS += intervals[i] * 1000;
    tickShot();
    assert(count == 2);
    stopAuto();
    cycle();
    assert(!waitingJob());
  }
  assert(startAuto(Detect));
  cycle();
  assert(waitingJob());
  cfg.v[Motion] = 0;
  assert(continueJob() && cfg.v[Motion] == 2 && !prior && running == Detect);
  clockMS += 10000;
  tickShot();
  assert(count == 2);
  cycle();
  dismissJob();
  cycle();
  assert(!waitingJob());
  saveFail = true;
  assert(!startAuto(Detect) && !waitingJob() && running == Manual);
  saveFail = false;
  assert(startAuto(Lapse));
  shotOK = false;
  clockMS += 1200;
  tickShot();
  assert(running == Manual && !waitingJob() && !saved.pending);
  puts("PASS firmware scheduler, 5 intervals incl. millis wrap, motion and failed save");
}
