#pragma once
// A power cycle never replays a timer, burst, sleep command, or unconfirmed shutter.
bool waitingJob() { return running == Manual && session41.pending != 0; }
bool canContinue() {
  return waitingJob() &&
         session41.canResume(storage.card, camera != nullptr, films.shooting(),
                             !storage.ready() || sdError || full() || films.fault || leftShots);
}
void dismissJob() {
  showOffer = false;
  if (session41.pending) {
    session41.clearJob();
    changed();
    saveNow();
  }
}
void stopAuto() {
  running = Manual;
  leftShots = 0;
  dismissJob();
  notice("Durduruldu");
}
bool startAuto(AutoMode m, bool continuing = false) {
  if (films.shooting() || films.fault || !storage.ready() || !storage.card || sdError || full() ||
      !camera || leftShots || running != Manual || m == Manual || (!continuing && waitingJob())) {
    notice("SD / FILM KONTROL");
    return false;
  }
  Session41 old = session41;
  if (continuing) {
    if (!canContinue() || session41.pending != m)
      return false;
    cfg.v[Interval] = session41.interval;
    cfg.v[Motion] = session41.motion;
  }
  session41.plan(storage.card, m, cfg.v[Interval], cfg.v[Motion]);
  changed();
  if (!saveNow()) {
    session41 = old;
    notice("HAFIZA HATASI");
    return false;
  }
  showOffer = false;
  mode = Live;
  prior = false;
  running = m;
  reviewUntil = 0;
  nextAuto =
      millis() + (m == Lapse ? (continuing ? intervals[cfg.v[Interval]] * 1000UL : 1000UL) : 3000UL);
  return true;
}
bool continueJob() {
  if (!canContinue()) {
    notice("KART / KAMERA KONTROL");
    return false;
  }
  return startAuto(AutoMode(session41.pending), true);
}
void tickShot() {
  if (running == Lapse && !leftShots && due(nextAuto))
    schedule(1);
  if (!leftShots || !due(nextShot))
    return;
  bool ok = shoot();
  leftShots--;
  if (!ok || !sdId || full()) {
    leftShots = 0;
    running = Manual;
    dismissJob();
  }
  if (leftShots)
    nextShot = millis() + 160;
  else if (running != Manual) {
    nextAuto = millis() + (running == Lapse ? intervals[cfg.v[Interval]] * 1000UL : 5000UL);
    prior = false;
  }
}
