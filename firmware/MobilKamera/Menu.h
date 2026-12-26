#pragma once
#include "Cekim.h"
#include "Profile.h"
snap32::Load previewLoad = snap32::Balanced;
QueueHandle_t buttons;
volatile uint32_t held = 0;
bool sleeping = false;
void buttonTask(void *) {
  Gesture g;
  for (;;) {
    uint32_t t = millis();
    Command c = g.sample(!digitalRead(SHUTTER_PIN), t);
    held = g.down ? t - g.start : 0;
    if (c)
      xQueueSend(buttons, &c, 0);
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}
void wifiSet(bool on) {
  if (online == on)
    return;
  if (on) {
    WiFi.mode(WIFI_AP);
    online = WiFi.softAP(AP_NAME, AP_PASSWORD, 1, 0, 2);
    if (online)
      server.begin();
  } else {
    server.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    online = false;
  }
  cfg.wifi = online;
  changed();
  notice(online ? "Wi-Fi ACIK" : "Wi-Fi KAPALI");
}
void sleepNow() {
  if (!digitalRead(SHUTTER_PIN))
    return;
  saveNow();
  setFlash(false);
  screenPower(false);
  if (online) {
    server.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
  }
  if (storage.ready())
    SD_MMC.end();
  if (camera)
    esp_camera_deinit();
  pinMode(32, OUTPUT);
  digitalWrite(32, HIGH);
  rtc_gpio_init(GPIO_NUM_13);
  rtc_gpio_set_direction(GPIO_NUM_13, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pulldown_dis(GPIO_NUM_13);
  rtc_gpio_pullup_en(GPIO_NUM_13);
  esp_sleep_enable_ext0_wakeup(GPIO_NUM_13, 0);
  esp_deep_sleep_start();
}
enum Entry {
  Back = Count,
  Album,
  Link,
  AutoTime,
  AutoMove,
  Remaining,
  ResetRoll,
  Wireless,
  Nap,
  Retro,
  FilmToggle,
  Theme,
  LoadItem,
  Entries
};
const int orderMenu[] = {Back, LoadItem, FilmToggle, Theme,    Album,     Flash,    Timer,     Burst,
                         Size,   Effect,     Light,    Grid,      Zoom,     Grain,     Stamp,
                         Film,   Blind,      Retro,    ResetRoll, AutoTime, Interval,  AutoMove,
                         Motion, Link,       Wireless, Idle,      Signal,   Remaining, Nap};
static_assert(sizeof(orderMenu) / sizeof(int) == Entries, "menu");
int pos = 0, choice = 0;
bool redraw = true;
String itemName(int k) {
  if (k < Count)
    return fields[k].title;
  switch (k) {
  case LoadItem: return snap32::title(previewLoad);
  case Back:
    return "Cekime don";
  case FilmToggle:
    return films.shooting() ? "Dijitale don" : films.active() ? "Filme devam" : "Analog 24";
  case Theme:
    return theme == 0 ? "Tema: Modern" : theme == 1 ? "Tema: Film" : "Tema: Kalp";
  case Album:
    return "Galeri";
  case Link:
    return "Wi-Fi QR";
  case AutoTime:
    return "Timelapse";
  case AutoMove:
    return "Hareket";
  case Remaining:
    return "SD alan";
  case ResetRoll:
    return "Yeni film";
  case Retro:
    return "Retro 24";
  case Wireless:
    return online ? "Wi-Fi kapat" : "Wi-Fi ac";
  default:
    return "Uyku";
  }
}
void drawAlbum() {
  uint8_t *buf = last;
  size_t n = lastBytes;
  if (galId) {
    File file = storage.photo(galId);
    n = file ? file.size() : 0;
    buf = n && n <= 1200000 ? (uint8_t *)ps_malloc(n) : nullptr;
    if (buf && file.read(buf, n) != n)
      n = 0;
    file.close();
  }
  Raster r;
  if (buf && n && r.decode(buf, n, JPG_SCALE_4X))
    r.display();
  else
    label(18, 92, "Fotograf yok");
  if (galId)
    free(buf);
  label(10, 7, galId ? String("SD  #") + galId : "RAM", GOLD);
  label(6, 215, "1 Eski 2 Yeni 3 Sil Tut:Cik");
}
void renderMenu() {
  rect(0, 0, 240, 240, DARK);
  int k = orderMenu[pos];
  switch (mode) {
  case Settings:
    label(8, 6, "AYARLAR", GOLD, 2);
    label(184, 11, String(pos + 1) + "/" + Entries);
    for (int d = -2; d <= 2; d++) {
      int a = orderMenu[(pos + d + Entries) % Entries], y = 42 + (d + 2) * 33;
      if (!d)
        rect(5, y, 230, 32, GOLD);
      label(12, y + 2, itemName(a), !d ? BLACK : WHITE, 2);
    }
    label(8, 218, "1 Ileri  2 Geri  Tut:Sec");
    break;
  case Choice:
    label(12, 14, itemName(k), GOLD, 2);
    label(12, 85, valueText(k, choice), WHITE, 2);
    label(12, 150,
          k == Stamp && !clockOK()                  ? "Telefondan saati esle"
          : (k == Zoom || k == Grain || k == Stamp) ? "Islenmis JPEG <= 800 px"
                                                    : "",
          GOLD);
    label(8, 210, "1/2 Degis  Tut:Kaydet 3:Cik");
    break;
  case Gallery:
    drawAlbum();
    break;
  case Remove:
  case NewRoll:
    label(8, 46, mode == Remove ? "Kare silinsin?" : "Yeni film?", GOLD, 2);
    label(8, 95, mode == Remove ? String("SD #") + galId : "Fotograflar silinmez");
    label(8, 160, "Basili tut: Onay", WHITE);
    label(8, 184, "Kisa bas: Vazgec");
    break;
  case Connect:
    label(12, 80, AP_NAME, WHITE, 2);
    label(12, 140, "Bas: adres QR", GOLD);
    return;
  case Address:
    showQR(qrLink, "2  http://192.168.4.1");
    return;
  case Space:
    label(8, 12, "DEPOLAMA", GOLD, 2);
    label(8, 78, storage.ready() ? String(freeMB) + " MB bos" : "SD yok", WHITE, 2);
    label(8, 120, storage.ready() ? String(sdMB) + " MB toplam" : "RAM: Son kare");
    label(8, 190, "Bas: Geri");
    break;
  default:
    return;
  }
  push();
}
void event(Command c) {
  if (c == Wind && (!films.shooting() || mode != Live))
    c = One;
  if (!usePanel && c == Menu) {
    if (!configurePanel(true)) {
      notice("LCD HATASI");
      return;
    }
    changed();
  }
  bool off = !lcdOn && lcd && usePanel;
  wake();
  reviewUntil = 0;
  redraw = true;
  if (off && c == One && running == Manual && !leftShots)
    return;
  if (c == Sleep) {
    if (!films.sd && films.cur.count && films.active()) {
      notice("RAM FILM - UYKU YOK");
      return;
    }
    stopAuto();
    mode = Live;
    sleeping = true;
    return;
  }
  if (c == Radio) {
    wifiSet(!online);
    mode = Live;
    return;
  }
  if (waitingJob()) {
    if (!lcdOn) {
      notice("TELEFONDAN ONAYLA");
      return;
    }
    // Only an explicit double press resumes the automatic shutter.
    if (c == Two)
      continueJob();
    else if (c == Three)
      dismissJob();
    return;
  }
  if (running != Manual || leftShots) {
    stopAuto();
    mode = Live;
    return;
  }
  int k = orderMenu[pos], dir = c == Two ? -1 : 1;
  switch (mode) {
  case Live:
    if (c == Menu) {
      pos = 0;
      mode = Settings;
    } else if (films.shooting() && c == Wind) {
      if (films.advance()) {
        windAt = millis();
        notice("FILM SARILDI", 900);
      } else
        notice(films.cur.full() ? "FILM BITTI" : "SARMA GEREKMIYOR");
    } else if (films.shooting() && c == Three) {
      notice(String("FILM #") + films.cur.id + "  " + films.cur.count + "/" + films.cur.limit);
    } else
      schedule(c == Three ? times[cfg.v[Burst]] : 1, c == Two ? times[cfg.v[Timer]] : 0);
    break;
  case Settings:
    if (c == Three || (c == Menu && k == Back)) {
      mode = Live;
      break;
    }
    if (c != Menu) {
      pos = (pos + dir + Entries) % Entries;
      break;
    }
    if (films.shooting() &&
        (k == Zoom || k == Grain || k == Stamp || k == Film || k == Blind || k == Effect || k == Album ||
         k == Burst || k == AutoTime || k == AutoMove || k == ResetRoll || k == Retro)) {
      mode = Live;
      notice("DIJITAL MODA GEC");
      break;
    }
    if (k < Count) {
      choice = cfg.v[k];
      mode = Choice;
      break;
    }
    switch (k) {
    case LoadItem: {
      auto requested = snap32::next(previewLoad);
      if (memOK && pref.putUChar("snapLoad", requested) == 1)
        previewLoad = requested;
      else
        label(6, 214, "KAYIT HATASI", RED);
      break;
    }
    case Theme:
      theme = (theme + 1) % 3;
      changed();
      mode = Live;
      break;
    case FilmToggle: {
      bool toFilm = !films.shooting();
      if (!films.active()) {
        if (!camera || !films.sd || !films.start("Analog", "A", "B", false, false, 24, 0, false)) {
          mode = Live;
          notice("TELEFONDAN BASLAT");
          break;
        }
      }
      if (!selectFilm(toFilm)) {
        films.selected = false;
        notice("FILM SECILEMEDI");
      }
      break;
    }
    case Album:
      galId = !sdId && last ? 0 : storage.neighbor(0, false);
      mode = Gallery;
      break;
    case Link:
      wifiSet(true);
      mode = Connect;
      break;
    case Wireless:
      wifiSet(!online);
      mode = Live;
      break;
    case AutoTime:
    case AutoMove:
      startAuto(k == AutoTime ? Lapse : Detect);
      mode = Live;
      break;
    case Remaining:
      capacity();
      mode = Space;
      break;
    case ResetRoll:
      mode = NewRoll;
      break;
    case Retro:
      notice(retro() ? "RETRO 24" : "FILTRE HATASI");
      mode = Live;
      break;
    case Nap:
      if (!films.sd && films.cur.count && films.active()) {
        mode = Live;
        notice("RAM FILM - UYKU YOK");
      } else
        sleeping = true;
      break;
    }
    break;
  case Choice:
    if (c == Menu) {
      if (!change(k, choice))
        notice("AYAR HATASI");
      mode = Settings;
    } else if (c == Three)
      mode = Settings;
    else
      choice = (choice + dir + options(k)) % options(k);
    break;
  case Gallery:
    if (c == Menu)
      mode = Live;
    else if (c == Three) {
      if (galId)
        mode = Remove;
    } else {
      uint32_t id = storage.neighbor(galId, c == Two);
      if (id)
        galId = id;
    }
    break;
  case Remove:
    if (c == Menu && galId) {
      if (storage.erase(galId)) {
        if (galId == sdId) {
          sdId = 0;
          lastBytes = 0;
          free(last);
          last = nullptr;
          version++;
        }
        galId = storage.neighbor(0, false);
      } else {
        notice("SILINEMEDI");
        mode = Live;
        break;
      }
    }
    mode = Gallery;
    break;
  case NewRoll:
    if (c == Menu) {
      cfg.used = 0;
      changed();
    }
    mode = Settings;
    break;
  case Connect:
    mode = c == One ? Address : Live;
    break;
  case Address:
    mode = Live;
    break;
  case Space:
    mode = Settings;
    break;
  }
}
void progress(uint32_t duration) {
  if (films.shooting() && mode == Live && duration < 1500) {
    rect(0, 157, 240, 83, BLACK);
    label(10, 171, duration >= 800 ? "SAR: BIRAK" : "FILM SAR", GOLD, 2);
    for (int j = 0; j < 8; j++)
      rect(10 + j * 28, 215, 22, 8, duration >= 100u * (j + 1) ? GOLD : GREY);
    push();
    return;
  }
  Command c = Gesture::hold(duration);
  rect(0, 165, 240, 75, DARK);
  String hint = c == Sleep   ? "UYKU"
                : c == Radio ? "Wi-Fi"
                : c == Menu  ? (mode == Live      ? "MENU"
                                : mode == Gallery ? "CIK"
                                                  : "SEC / ONAY")
                             : "BASILI TUT";
  label(10, 174, hint, GOLD, 2);
  rect(10, 214, 220, 6, GREY);
  rect(10, 214, min(duration, 8000u) * 220 / 8000, 6, GOLD);
  push();
}
void filmFace() {
  const Reel &r = films.cur;
  bool film = films.shooting();
  bool cute = theme == 2;
  uint16_t accent = cute ? 0xFCB8 : GOLD;
  int count = film ? r.count : cfg.v[Film] ? cfg.used : version % 1000;
  int limit = film ? r.limit : limits[cfg.v[Film]];
  rect(0, 0, 240, 240, DARK);
  for (int j = 6; j < 240; j += 21) {
    rect(j, 5, 12, 7, GREY);
    rect(j, 228, 12, 7, GREY);
  }
  label(10, 22, film ? (r.pair ? "BIRLIKTE" : "ANALOG") : "SAYAC", accent, 2);
  label(170, 26, storage.ready() ? "SD" : "RAM", WHITE);
  label(200, 26, online ? "WiFi" : "OFF", online ? GREEN : GREY);
  if (cute) {
    const int bits[] = {102, 255, 255, 126, 60, 24};
    for (int y = 0; y < 6; ++y)
      for (int x = 0; x < 8; ++x)
        if (bits[y] & (1 << x))
          rect(142 + 3 * x, 24 + y * 3, 3, 3, accent);
  }
  char a[12];
  snprintf(a, sizeof(a), "%02d", count);
  uint32_t age = millis() - windAt;
  int dy = windAt && age < 450 ? (450 - age) / 55 : 0;
  int scale = count > 99 ? 5 : 6;
  label(15, 50 + dy, a, WHITE, scale);
  label(151, 83, limit ? String("/ ") + limit : "---", accent, 2);
  for (int j = 0; j < 8; j++)
    rect(10 + j * 28, 141, 22, 6, !film || r.armed || r.full() ? accent : GREY);
  if (film && !r.full()) {
    label(9, 158,
          r.pair     ? (r.count % 2 ? "SIRA: B" : "SIRA: A")
          : r.manual ? "MANUEL"
                     : "OTOMATIK",
          accent);
    label(9, 178, taskAt(r.deck, r.count), WHITE);
  }
  String tip = leftShots && !due(nextShot) ? String("ZAMAN  ") + (nextShot - millis() + 999) / 1000
               : !due(msgEnd)              ? msg
               : full()                    ? "FILM BITTI / TELEFON"
               : film && !r.armed          ? "SAR / 0.8 sn bas"
                                           : "CEKIME HAZIR";
  label(9, 204, tip, accent);
  push();
}
void preview() {
  if (waitingJob()) {
    if (lcdOn) {
      rect(0, 0, 240, 240, DARK);
      label(12, 16, "SNAP32", GOLD);
      label(12, 54, session41.pending == 1 ? "ARALIKLI" : "HAREKET", WHITE, 2);
      label(12, 95,
            session41.pending == 1 ? String(intervals[session41.interval]) + " sn"
                                   : String("Hassasiyet ") + (session41.motion + 1),
            GOLD);
      label(12, 123, canContinue() ? "CEKIM DURAKLATILDI" : "SD / KAMERA KONTROL",
            canContinue() ? WHITE : RED);
      if (canContinue())
        label(12, 166, "2 BAS   DEVAM", GREEN);
      label(12, 193, "3 BAS   BITIR", WHITE);
      push();
    }
    return;
  }

  bool dial = films.shooting() || (theme == 1 && running == Manual);
  if (dial && lcdOn && cfg.v[Flash] != 2) {
    filmFace();
    return;
  }
  if (!lcdOn && running != Detect && cfg.v[Flash] != 2)
    return;
  if (camera) {
    camera_fb_t *f = esp_camera_fb_get();
    if (f) {
      Raster r;
      if (r.decode(f->buf, f->len, JPG_SCALE_2X)) {
        analyze(r);
        if (lcdOn)
          r.display(zooms[cfg.v[Zoom]], cfg.v[Grid]);
        if (running == Detect && due(nextAuto) && movement > 24 - 7 * cfg.v[Motion] && !leftShots)
          schedule(1);
      }
      esp_camera_fb_return(f);
    }
  } else {
    rect(0, 0, 240, 240, DARK);
    label(12, 86, hasPsram ? "KAMERA HATASI" : "PSRAM HATASI", RED, 2);
  }
  if (!lcdOn)
    return;
  if (dial) {
    filmFace();
    return;
  }
  rect(0, 0, 240, 29, BLACK);
  rect(0, 211, 240, 29, BLACK);
  label(6, 7, online ? "Wi-Fi" : "OFF", online ? GREEN : GREY);
  label(65, 7, storage.ready() && !sdError ? "SD" : "RAM", storage.ready() && !sdError ? GREEN : GOLD);
  label(107, 7, valueText(Size, cfg.v[Size]) + (software() ? "*" : ""), WHITE);
  label(170, 7, cfg.v[Film] ? String(cfg.used) + "/" + limits[cfg.v[Film]] : String("#") + version,
        GOLD);
  String status = !due(msgEnd)        ? msg
                  : full()            ? "FILM BITTI"
                  : running == Lapse  ? "TIMELAPSE - Bas:Durdur"
                  : running == Detect ? "HAREKET - Bas:Durdur"
                  : cfg.v[Stamp] && !clockOK()
                      ? "SAATI TELEFONDAN ESLE"
                      : valueText(Effect, cfg.v[Effect]) + "   " + valueText(Zoom, cfg.v[Zoom]) + "  " +
                            valueText(Flash, cfg.v[Flash]);
  label(5, 218, status, theme == 2 ? 0xFCB8 : GOLD);
  if (theme == 2) {
    const int heart[] = {102, 255, 255, 126, 60, 24};
    for (int y = 0; y < 6; y++)
      for (int x = 0; x < 8; x++)
        if (heart[y] & (1 << x))
          rect(208 + x * 3, 36 + y * 3, 3, 3, 0xFAD6);
  }
  if (leftShots && !due(nextShot)) {
    rect(80, 85, 80, 65, BLACK);
    label(89, 90, String((nextShot - millis() + 999) / 1000), WHITE, 4);
  }
  push();
}
