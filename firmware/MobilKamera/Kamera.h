#pragma once
#include "Menu.h"
void answer(int code, String text) { server.send(code, "text/plain; charset=utf-8", text); }
void json(String data) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", data);
}
void jpeg(const uint8_t *p, size_t n) {
  if (!p || !n) {
    answer(404, "Henüz fotoğraf yok.");
    return;
  }
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(n);
  server.send(200, "image/jpeg", "");
  auto client = server.client();
  while (n) {
    size_t sent = client.write(p, min(n, size_t(4096)));
    if (!sent)
      break;
    p += sent;
    n -= sent;
  }
}
#include "FilmWeb.h"
void state() {
  String s;
  s.reserve(2100);
  s = "{";
  auto add = [&](String key, int v) { s += "\"" + key + "\":" + String(v) + ","; };
  for (int i = 0; i < Count; i++)
    add(fields[i].key, cfg.v[i]);
  for (int k = 0; k < NC; k++)
    if (k != 1 && k != 6)
      add(controls[k].name, cfg.advanced[k]);
  add("camera", camera != nullptr);
  add("theme", theme);
  add("panel", usePanel);
  add("heap", ESP.getFreeHeap());
  add("psram", ESP.getFreePsram());
  add("fw", 4);
  add("minor", 1);
  add("boot", bootToken);
  add("creative", session41.creative);
  add("pending", waitingJob() ? session41.pending : 0);
  add("canResume", canContinue());
  add("pendingGap", intervals[session41.interval]);
  add("pendingSense", session41.motion);
  add("offer", showOffer);
  add("nvsError", saveError);
  add("fallback", fellBack);
  add("recovery", storage.recovery);
  add("filmRecovery", films.recovery);
  add("mediumOK", storage.card != 0);
  add("cardMatch", storage.card && storage.card == session41.card);

  add("now", stampNow());
  add("filmFault", films.fault);
  add("selected", films.shooting());
  s += "\"roll\":";
  if (films.cur.id)
    describe(s, films.cur, false);
  else
    s += "null";
  s += ',';
  add("lcd", lcdOn);
  add("maxSize", maxSize);
  add("sd", storage.ready());
  add("error", sdError);
  add("id", sdId);
  add("version", version);
  add("lastTime", lastTime);
  add("free", freeMB);
  add("total", sdMB);
  add("auto", running);
  add("left", leftShots);
  add("remain", leftShots && !due(nextShot) ? (nextShot - millis() + 999) / 1000 : 0);
  add("used", cfg.used);
  add("processed", software());
  add("sync", clockOK());
  add("ota", ota.enabled() ? ota.maximum() : 0);
  add("ram", lastBytes > 0);
  s += "\"message\":\"" + msg + "\"}";
  json(s);
}
void action() {
  if (server.header("X-Mobil") != "4") {
    answer(403, "İstek doğrulanamadı.");
    return;
  }
  String op = server.arg("op"), key = server.arg("key"), arg = server.arg("v");
  long v = arg.toInt();
  if (op == "clock" && v > 1704067200) {
    timeval tv{v, 0};
    settimeofday(&tv, nullptr);
    answer(200, "Saat eşlendi.");
    return;
  }
  if (op == "continue" || op == "dismiss") {
    if (server.arg("boot") != String(bootToken) || running != Manual || leftShots || ota.restarting() ||
        server.arg("v") != String((int)session41.pending) || (!showOffer && !waitingJob())) {
      answer(409, "Durum değişti. Sayfayı yenile.");
      return;
    }
    if (op == "continue" && waitingJob()) {
      if (!continueJob()) {
        answer(409, "Önce aynı kartı, sayacı ve kamerayı kontrol et.");
        return;
      }
      wake();
    } else
      dismissJob();
    answer(200, "Tamam");
    return;
  }
  if (waitingJob() && op != "panel" && op != "wake") {
    answer(409, "Önce bekleyen çekimi sürdür veya bitir.");
    return;
  }
  if (op == "stop") {
    stopAuto();
    mode = Live;
    answer(200, "Durduruldu.");
    return;
  }
  if (leftShots || running != Manual || ota.restarting()) {
    answer(409, "Önce çekimi durdur.");
    return;
  }
  if (films.shooting() &&
      ((op == "set" && (key == "film" || key == "blind" || key == "zoom" || key == "grain" ||
                        key == "stamp" || key == "effect" || key == "colorbar")) ||
       op == "preset" || op == "retro" || op == "roll" || op == "delete" || op == "run")) {
    answer(409, "Önce dijital moda dön.");
    return;
  }
  bool ok = false;
  if (op == "shot" && v >= 1 && v <= 3) {
    if (server.arg("target") != String(films.shooting() ? films.cur.id : 0u)) {
      answer(409, "Mod değişti, tekrar dene.");
      return;
    }
    mode = Live;
    wake();
    reviewUntil = 0;
    ok = schedule(v == 3 ? times[cfg.v[Burst]] : 1, v == 2 ? times[cfg.v[Timer]] : 0);
  } else if (op == "run" && (v == 1 || v == 2)) {
    mode = Live;
    wake();
    ok = startAuto(AutoMode(v));
  } else if (op == "set" && String(v) == arg && v >= -2 && v <= 1200) {
    for (int i = 0; i < Count; i++)
      if (key == fields[i].key)
        ok = change(i, v);
    for (int k = 0; k < NC; k++)
      if (k != 1 && k != 6 && key == controls[k].name)
        ok = advanced(k, v);
    redraw = true;
  } else if (op == "preset" && key == "save") {
    ok = pref.putBytes("preset", &cfg, sizeof(cfg)) == sizeof(cfg);
  } else if (op == "preset" && key == "recall") {
    Config old;
    if (pref.getBytesLength("preset") == sizeof(old) &&
        pref.getBytes("preset", &old, sizeof(old)) == sizeof(old)) {
      for (int i = 0; i < Count; i++)
        change(i, old.v[i]);
      for (int k = 0; k < NC; k++)
        if (k != 1 && k != 6 && !(k == 12 && old.advanced[10]) && !(k == 14 && old.advanced[13]))
          advanced(k, old.advanced[k]);
      ok = true;
    }
  } else if (op == "retro") {
    ok = retro();
  } else if (op == "roll" && key == "confirm") {
    cfg.used = 0;
    changed();
    ok = true;
  } else if (op == "delete" && key == "confirm" && v > 0 && String(v) == arg && storage.erase(v)) {
    if (sdId == uint32_t(v)) {
      sdId = 0;
      free(last);
      last = nullptr;
      lastBytes = 0;
      lastTime = 0;
      version++;
    }
    if (galId == uint32_t(v)) {
      galId = 0;
      mode = Live;
    }
    capacity();
    ok = true;
  } else if (op == "theme" && String(v) == arg && v >= 0 && v < 3) {
    theme = v;
    changed();
    wake();
    ok = true;
  } else if (op == "panel" && String(v) == arg && (v == 0 || v == 1)) {
    ok = configurePanel(v);
    if (ok)
      changed();
    if (usePanel)
      wake();
  } else if (op == "wake") {
    wake();
    redraw = true;
    ok = true;
  }
  if (ok && dirty)
    saveNow();
  answer(ok ? 200 : 409, ok ? "Tamam" : ((op == "run" || op == "shot") ? msg : "İşlem uygulanamadı."));
}
void routes() {
  server.on("/", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    server.sendHeader("Content-Encoding", "gzip");
    server.send_P(200, "text/html; charset=utf-8", (const char *)html, sizeof(html));
  });
  filmRoutes();
  server.on("/state", HTTP_GET, state);
  server.on("/do", HTTP_POST, action);
  server.on("/live", HTTP_GET, []() {
    if (!camera || leftShots || ota.restarting() || films.shooting()) {
      answer(503, "Bekle");
      return;
    }
    camera_fb_t *f = esp_camera_fb_get();
    if (!f) {
      answer(503, "Kamera");
      return;
    }
    jpeg(f->buf, f->len);
    esp_camera_fb_return(f);
  });
  server.on("/photo", HTTP_GET, []() {
    long id = server.arg("id").toInt();
    if (server.hasArg("dl"))
      server.sendHeader("Content-Disposition",
                        String("attachment; filename=Mobil-") + String(id > 0 ? id : version) + ".jpg");
    if (id <= 0) {
      jpeg(last, lastBytes);
      return;
    }
    File f = storage.photo(id);
    if (!f) {
      answer(404, "Dosya bulunamadı.");
      return;
    }
    server.sendHeader("Cache-Control", "no-store");
    server.streamFile(f, "image/jpeg");
    f.close();
  });
  server.on("/album", HTTP_GET, []() {
    capacity();
    uint32_t ids[9];
    size_t n = storage.page(server.arg("before").toInt(), ids, 9);
    String s = "[";
    for (size_t i = 0; i < n; i++) {
      if (i)
        s += ",";
      s += String(ids[i]);
    }
    json(s + "]");
  });
  ota.registerRoute();
}
void setup() {
  esp_log_level_set("*", ESP_LOG_NONE);
  rtc_gpio_deinit(GPIO_NUM_13);
  pinMode(SHUTTER_PIN, INPUT_PULLUP);
  pinMode(FLASH_LED_PIN, OUTPUT);
  digitalWrite(FLASH_LED_PIN, LOW);
  setenv("TZ", "TRT-3", 1);
  tzset();
  // DAT3 düşükken kart yanlış moda geçebilir. Uyandırma tuşu bırakılana kadar bekle.
  uint32_t t = millis(), start = t;
  while (millis() - t < 100 && millis() - start < 7000) {
    if (!digitalRead(13))
      t = millis();
    delay(5);
  }
  if (millis() - t >= 100)
    storage.mount();
  films.mount(storage.ready());
  capacity();
  pinMode(SHUTTER_PIN, INPUT_PULLUP);
  if (psramFound()) {
    initCamera(FRAMESIZE_QXGA);
    if (!camera) {
      delay(150);
      maxSize = 4;
      initCamera(FRAMESIZE_UXGA);
    }
    if (camera && camera->id.PID != OV3660_PID)
      maxSize = 4;
  }
  initFlashLed();
  loadConfig();
  if (memOK) previewLoad = snap32::checked(pref.getUChar("snapLoad", 1));
  configurePanel(usePanel);
  sdId = storage.latest();
  lastTime = storage.latestTime;
  sdError = storage.recovery == 3;
  if (films.shooting() && !selectFilm(true))
    films.selected = false;
  showOffer = priorBoot || films.active() || waitingJob() || sdId;
  routes();
  WiFi.mode(WIFI_OFF);
  cfg.wifi = false;
  if (camera && memOK) {
    changed();
    saveNow();
  } else
    dirty = 0;

  if (cfg.v[Flash] == 2)
    preview();
  buttons = xQueueCreate(6, sizeof(Command));
  if (!buttons || xTaskCreate(buttonTask, "Tus", 2560, nullptr, 2, nullptr) != pdPASS) {
    wifiSet(true);
    notice("TUS HATASI");
  }
  lastUse = millis();
}
void loop() {
  ota.tick();
  if (online)
    server.handleClient();
  if (ota.restarting()) {
    delay(2);
    return;
  }
  Command c;
  if (buttons && xQueueReceive(buttons, &c, 0) == pdTRUE) {
    event(c);
    if (dirty)
      saveNow();
  }
  if (sleeping) {
    sleepNow();
    delay(10);
    return;
  }
  if (dirty && int32_t(millis() - dirty) > 4000)
    saveNow();
  uint32_t hold = held;
  static uint32_t lastPaint = 0;
  if (hold > 450) {
    wake();
    if (lcdOn && millis() - lastPaint > 90) {
      progress(hold);
      lastPaint = millis();
      redraw = true;
    }
  } else {
    tickShot();
    if (mode != Live && millis() - lastUse > 60000) {
      mode = Live;
      redraw = true;
    }
    if (lcdOn && mode == Live && !leftShots && idles[cfg.v[Idle]] &&
        millis() - lastUse > idles[cfg.v[Idle]] * 1000UL)
      screenPower(false);
    if (mode != Live) {
      if (lcdOn && redraw) {
        renderMenu();
        redraw = false;
      }
    } else if ((!reviewUntil || due(reviewUntil)) &&
               ((windAt && millis() - windAt < 500) ? millis() - lastPaint > 45u : snap32::ready(previewLoad, millis(), lastPaint))) {
      reviewUntil = 0;
      preview();
      lastPaint = millis();
    }
  }
  delay(2);
}
