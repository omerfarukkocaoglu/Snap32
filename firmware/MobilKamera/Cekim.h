#pragma once
#include "Ekran.h"
#include "Film.h"
#include "Gorev.h"
uint8_t theme = 0;
bool usePanel = false;
uint32_t windAt = 0;
uint32_t stampNow() {
  time_t t = time(nullptr);
  return t > 1704067200L ? (uint32_t)t : 0;
}
enum Field {
  Size,
  Flash,
  Timer,
  Burst,
  Effect,
  Light,
  Grid,
  Zoom,
  Grain,
  Stamp,
  Film,
  Blind,
  Idle,
  Interval,
  Motion,
  Signal,
  Count
};
struct Item {
  const char *key, *title, *values;
  uint8_t initial;
};
const Item fields[Count] = {
    {"size", "Cozunurluk", "QVGA|VGA|SVGA|XGA|UXGA|QXGA", 2},
    {"flash", "Flas", "Kapali|Acik|Otomatik", 0},
    {"timer", "Zamanlayici", "3 sn|5 sn|10 sn", 1},
    {"burst", "Seri cekim", "3 kare|5 kare|10 kare", 1},
    {"effect", "Filtre", "Normal|Negatif|Siyah beyaz|Kirmizi|Yesil|Mavi|Sepya", 0},
    {"light", "Parlaklik", "-2|-1|0|+1|+2", 2},
    {"grid", "Izgara", "Kapali|Acik", 0},
    {"zoom", "Dijital zoom", "1x|1.5x|2x", 0},
    {"grain", "Gren", "Kapali|Hafif|Yogun", 0},
    {"stamp", "Tarih", "Kapali|Acik", 0},
    {"film", "Film sayaci", "Sinirsiz|24 kare|36 kare", 0},
    {"blind", "Kor cekim", "Kapali|Acik", 0},
    {"idle", "Ekran uyku", "15 sn|30 sn|60 sn|Surekli", 1},
    {"interval", "Aralik", "5 sn|10 sn|30 sn|60 sn|5 dk", 1},
    {"motion", "Hassasiyet", "Dusuk|Orta|Yuksek", 1},
    {"signal", "LED onayi", "Kapali|Kisa|Uzun + kisa", 2}};
constexpr int times[] = {3, 5, 10}, zooms[] = {100, 150, 200}, limits[] = {0, 24, 36},
              idles[] = {15, 30, 60, 0}, intervals[] = {5, 10, 30, 60, 300};
constexpr int NC = sizeof(controls) / sizeof(controls[0]);
struct Config {
  uint8_t v[Count];
  int16_t advanced[NC];
  uint8_t used;
  bool wifi;
} cfg = {};
Preferences pref;
using Snapshot41 = Settings41<Config>;
Alternating41<Snapshot41> history41;
Session41 session41;
bool memOK = false, saveError = false, fellBack = false, showOffer = false, priorBoot = false;
uint32_t bootToken = 0;

int maxSize = 5;
uint32_t dirty = 0;
bool clockOK() { return time(nullptr) > 1704067200; }
int options(int i) {
  if (i == Size)
    return maxSize + 1;
  int n = 1;
  for (auto s = fields[i].values; *s; s++)
    if (*s == '|')
      n++;
  return n;
}
String valueText(int i, int n) {
  String v = fields[i].values;
  int p = 0;
  while (n--)
    p = v.indexOf('|', p) + 1;
  int q = v.indexOf('|', p);
  return v.substring(p, q < 0 ? v.length() : q);
}
bool saveNow() {
  if (!dirty)
    return !saveError;
  Snapshot41 next{};
  next.config = cfg;
  next.theme = theme;
  next.panel = usePanel;
  session41.write(next);
  saveError = !memOK || !history41.save(pref, next);
  dirty = saveError ? (millis() | 1u) : 0;
  return !saveError;
}
void changed() {
  dirty = millis();
  if (!dirty)
    dirty = 1;
}
bool full() {
  if (films.shooting())
    return films.cur.full();
  return cfg.v[Film] && cfg.used >= limits[cfg.v[Film]];
}
bool software() {
  if (films.shooting())
    return false;
  return cfg.v[Grain] || cfg.v[Zoom] || (cfg.v[Stamp] && clockOK());
}
bool advanced(int k, int v) {
  auto &c = controls[k];
  if (!camera || v < c.minimum || v > c.maximum || !(camera->*c.set) || (camera->*c.set)(camera, v) != 0)
    return false;
  cfg.advanced[k] = v;
  changed();
  return true;
}
bool change(int i, int v) {
  if (i < 0 || i >= Count || v < 0 || v >= options(i))
    return false;
  if (i == Effect && !advanced(6, films.shooting() ? 0 : v))
    return false;
  if (i == Light && !advanced(1, v - 2))
    return false;
  cfg.v[i] = v;
  changed();
  return true;
}
bool retro() {
  return change(Effect, 6) && change(Grain, 1) && change(Stamp, 1) && change(Film, 1) &&
         change(Blind, 1);
}
void loadConfig() {
  memOK = pref.begin("snap32", false);
  bootToken = (esp_random() & 0x7fffffffUL) | 1;
  Snapshot41 lastState{};
  priorBoot = memOK && history41.load(pref, lastState);
  fellBack = history41.fallback;
  bool valid = priorBoot;
  if (priorBoot) {
    cfg = lastState.config;
    theme = lastState.theme;
    usePanel = lastState.panel;
    session41.restore(lastState);
  } else if (memOK) {
    valid = pref.getBytesLength("v3") == sizeof(cfg) &&
            pref.getBytes("v3", &cfg, sizeof(cfg)) == sizeof(cfg);
    theme = pref.getUChar("theme", 0) % 3;
    usePanel = pref.getBool("panel", true);
  }
  saveError = !memOK;
  if (!valid)
    cfg.wifi = false;
  for (int i = 0; i < Count; i++)
    if (!valid || cfg.v[i] >= options(i))
      cfg.v[i] = min(int(fields[i].initial), options(i) - 1);
  if (camera) {
    for (int k = 0; k < NC; k++) {
      auto &c = controls[k];
      if (k == 6 || k == 1)
        continue;
      if (!valid || (k == 12 && cfg.advanced[10]) || (k == 14 && cfg.advanced[13]) ||
          !advanced(k, cfg.advanced[k]))
        cfg.advanced[k] = constrain(c.get(camera->status), c.minimum, c.maximum);
    }
    change(Effect, cfg.v[Effect]);
    change(Light, cfg.v[Light]);
    dirty = 0;
  }
}
enum Mode { Live, Settings, Choice, Gallery, Remove, Connect, Address, Space, NewRoll };
enum AutoMode { Manual, Lapse, Detect };
Mode mode = Live;
AutoMode running = Manual;
bool online = false, sdError = false;
uint32_t lastTime = 0;
uint32_t lastUse = 0, nextShot = 0, reviewUntil = 0, msgEnd = 0, version = 0, sdId = 0, galId = 0,
         nextAuto = 0;
uint8_t leftShots = 0;
String msg = "Hazir";
uint8_t *last = nullptr;
size_t lastBytes = 0;
uint32_t sdMB = 0, freeMB = 0;
bool due(uint32_t t) { return int32_t(millis() - t) >= 0; }
void notice(String s, uint32_t ms = 2000) {
  msg = s;
  msgEnd = millis() + ms;
}
bool configurePanel(bool enable) {
  // LCD tamponunu ilk kullanımda ayır.
  if (enable && !lcd && psramFound())
    initLCD();
  usePanel = enable && lcd != nullptr;
  screenPower(usePanel);
  if (!usePanel)
    mode = Live;
  return usePanel == enable;
}
bool disableTestPattern() {
  // Deneme deseninin kullanıcıdan gizlenen pozlara kaydolmasını engelle.
  for (int k = 0; k < NC; k++)
    if (!strcmp(controls[k].name, "colorbar") && cfg.advanced[k])
      return advanced(k, 0);
  return true;
}
bool selectFilm(bool active) {
  if (active && (!films.active() || films.fault || !disableTestPattern()))
    return false;
  if (camera && (!camera->set_special_effect ||
                 camera->set_special_effect(camera, active ? 0 : cfg.v[Effect]) != 0))
    return false;
  if (!films.select(active))
    return false;
  if (session41.creative) {
    session41.creative = false;
    changed();
  }
  showOffer = false;
  reviewUntil = 0;
  mode = Live;
  return true;
}
void wake() {
  lastUse = millis();
  if (usePanel)
    screenPower(true);
}
void capacity() {
  if (!storage.ready())
    return;
  uint64_t bytes = SD_MMC.totalBytes(), used = SD_MMC.usedBytes();
  sdMB = bytes >> 20;
  freeMB = bytes >= used ? (bytes - used) >> 20 : 0;
}
bool cachePhoto(const uint8_t *data, size_t n) {
  if (n > 900000)
    return false;
  uint8_t *buf = (uint8_t *)heap_caps_realloc(last, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!buf)
    return false;
  last = buf;
  lastBytes = n;
  memcpy(last, data, n);
  return true;
}
void blink(int ms) {
  setFlash(true);
  delay(ms);
  setFlash(false);
}
void flushFrames(int count) {
  while (count--) {
    camera_fb_t *f = esp_camera_fb_get();
    if (f)
      esp_camera_fb_return(f);
  }
}
int luma = -1;
bool savePhoto(const uint8_t *d, size_t n) {
  if (n < 4 || d[0] != 255 || d[1] != 216)
    return false;
  // Bazı kamera sürücülerinde EOI işaretinden sonra dolgu kalabilir.
  size_t end = n;
  while (end >= 4 && n - end < 1024 && !(d[end - 2] == 255 && d[end - 1] == 217))
    end--;
  if (end < 4 || d[end - 2] != 255 || d[end - 1] != 217)
    return false;
  n = end;
  if (films.shooting()) {
    if (!films.save(d, n, stampNow()))
      return false;
    if (films.sd)
      capacity();
    notice(films.cur.full() ? "FILM BITTI - TELEFON"
           : films.sd       ? "FILME KAYIT OK"
                            : "DENEME / RAM",
           1200);
    return true;
  }
  sdId = storage.append(d, n, stampNow());
  sdError = storage.ready() && !sdId;
  bool kept = cachePhoto(d, n);
  if (!kept) {
    free(last);
    last = nullptr;
    lastBytes = 0;
  }
  if (!kept && !sdId)
    return false;
  lastTime = stampNow();
  version++;
  if (cfg.v[Film] && (sdId || !storage.ready())) {
    cfg.used++;
    changed();
    saveNow();
  }
  notice(sdId ? "SD KAYIT OK" : (sdError ? "SD HATA - SADECE RAM" : "YALNIZ RAM"), 2300);
  return true;
}
void review(const uint8_t *d, size_t n, bool saved) {
  if (!lcdOn || !lcd)
    return;
  rect(0, 0, 240, 240, DARK);
  if (saved && !cfg.v[Blind] && !films.shooting()) {
    Raster r;
    if (r.decode(d, n, JPG_SCALE_4X))
      r.display();
  }
  rect(0, 0, 240, 26, saved ? ((films.shooting() ? films.sd : bool(sdId)) ? GREEN : GOLD) : RED);
  label(8, 6, saved ? msg : "KAYIT BASARISIZ", BLACK);
  label(8, 216, saved ? String("KARE ") + (films.shooting() ? films.cur.count : version) : "TEKRAR DENE",
        WHITE);
  push();
  reviewUntil = millis() + (films.shooting() ? 550 : 2000);
}
bool shoot() {
  if (!camera || full())
    return false;
  int i = films.shooting() && !films.sd ? 1 : cfg.v[Size];
  bool light = cfg.v[Flash] == 1 || (cfg.v[Flash] == 2 && luma >= 0 && luma < 72);
  if (cfg.v[Signal] == 2 && running == Manual && leftShots == 1 && !light && reviewUntil == 0) {
    blink(650);
    delay(150);
  }
  if (lcdOn) {
    rect(0, 0, 240, 240, WHITE);
    push();
  }
  if (light) {
    setFlash(true);
    delay(180);
  }
  bool switched = resolutions[i] != FRAMESIZE_VGA;
  bool ok = !switched || camera->set_framesize(camera, resolutions[i]) == 0;
  if (ok)
    flushFrames(switched ? 2 : 1);
  camera_fb_t *f = ok ? esp_camera_fb_get() : nullptr;
  setFlash(false);
  ok = false;
  if (f) {
    const uint8_t *data = f->buf;
    size_t len = f->len;
    JpegOut out;
    if (software()) {
      Raster r;
      jpg_scale_t scale =
          f->width <= 800 ? JPG_SCALE_NONE : (f->width <= 1600 ? JPG_SCALE_2X : JPG_SCALE_4X);
      if (r.decode(data, len, scale) &&
          out.encode(r, zooms[cfg.v[Zoom]], cfg.v[Grain], cfg.v[Stamp] && clockOK())) {
        data = out.data;
        len = out.size;
      } else
        len = 0;
    }
    ok = len && savePhoto(data, len);
    review(data, len, ok);
    esp_camera_fb_return(f);
  } else
    review(nullptr, 0, false);
  if (switched)
    camera->set_framesize(camera, FRAMESIZE_VGA);
  if (ok && cfg.v[Signal])
    blink(120);
  if (sdId && leftShots <= 1 && (!running || version % 10 == 0))
    capacity();
  if (!ok)
    notice("KAYIT HATASI");
  return ok;
}
bool schedule(int count, int seconds = 0) {
  if (films.shooting() && (films.fault || count != 1 || !films.cur.canShoot())) {
    notice(films.fault        ? "SD HATASI"
           : films.cur.full() ? "FILM BITTI"
           : count != 1       ? "FILM: TEK KARE"
                              : "ONCE FILMI SAR");
    return false;
  }
  if (leftShots || !camera || full()) {
    notice(full() ? "FILM BITTI" : "MESGUL / KAMERA YOK");
    return false;
  }
  if (count > 1 && (!storage.ready() || sdError)) {
    notice("SERI ICIN SD GEREKLI");
    return false;
  }
  showOffer = false;
  leftShots = count;
  nextShot = millis() + 1000 * seconds;
  reviewUntil = 0;
  return true;
}
int movement = 0;
bool prior = false;
uint8_t referenceGrid[108];
void analyze(Raster &r) {
  int sum = 0, diff = 0;
  for (int y = 0; y < 9; y++)
    for (int x = 0; x < 12; x++) {
      int k = y * 12 + x;
      uint16_t c = r.p[((2 * y + 1) * r.h / 18) * r.w + (2 * x + 1) * r.w / 24];
      int v = (((c >> 11) * 8) * 3 + (((c >> 5) & 63) * 4) * 6 + ((c & 31) * 8)) / 10;
      sum += v;
      diff += abs(v - referenceGrid[k]);
      referenceGrid[k] = v;
    }
  luma = sum / 108;
  movement = prior ? diff / 108 : 0;
  prior = true;
}
#include "Otomatik.h"
