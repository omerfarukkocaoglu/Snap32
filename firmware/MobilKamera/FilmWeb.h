#pragma once
String safeName(String name, size_t size) {
  name.trim();
  if (name.length() > size || !name.length())
    return "";
  for (unsigned i = 0; i < name.length(); i++)
    if ((uint8_t)name[i] < 32 || strchr("\\\"<>&", name[i]))
      return "";
  return name;
}
String quotedName(const char *p) {
  String s = "\"";
  while (*p) {
    if (*p == '"' || *p == '\\')
      s += '\\';
    if ((uint8_t)*p >= 32)
      s += *p;
    p++;
  }
  return s + "\"";
}
void describe(String &s, const Reel &r, bool details) {
  s += "{\"id\":";
  s += r.id;
  s += ",\"n\":";
  s += r.count;
  s += ",\"max\":";
  s += r.limit;
  s += ",\"pair\":";
  s += r.pair;
  s += ",\"manual\":";
  s += r.manual;
  s += ",\"armed\":";
  s += r.armed;
  s += ",\"deck\":";
  s += r.deck;
  s += ",\"sealed\":";
  s += r.sealed;
  s += ",\"unlock\":";
  s += r.unlock;
  s += ",\"open\":";
  s += int(r.ready(stampNow()));
  s += ",\"name\":";
  s += quotedName(r.title);
  s += ",\"a\":";
  s += quotedName(r.first);
  s += ",\"b\":";
  s += quotedName(r.second);
  if (details) {
    s += ",\"dates\":[";
    for (int i = 0; i < r.count; i++) {
      if (i)
        s += ',';
      s += r.dates[i];
    }
    s += ']';
  }
  s += '}';
}
void filmAction() {
  String op = server.arg("op");
  if (server.header("X-Mobil") != "4") {
    answer(403, "Sayfayı yenile.");
    return;
  }
  if (leftShots || running != Manual || waitingJob() || ota.restarting()) {
    answer(409, "Çekim sürüyor.");
    return;
  }
  auto number = [](const char *k) -> long {
    String v = server.arg(k);
    long x = v.toInt();
    return String(x) == v ? x : -1L;
  };
  bool ok = false;
  if (op == "create") {
    String name = safeName(server.arg("name"), 48), a = safeName(server.arg("a"), 24),
           b = safeName(server.arg("b"), 24);
    bool pair = server.arg("pair") == "1";
    int n = number("n"), deck = number("deck");
    if (!camera || films.fault || !name.length() || (pair && (!a.length() || !b.length() || a == b)) ||
        !Reel::lengthOK(films.sd, pair, n) || deck < 0 || deck > 5) {
      answer(400, "Kamera, kart, film uzunluğu ve isimleri kontrol et.");
      return;
    }
    if (!films.sd && films.cur.count && (number("replace") != long(films.cur.id))) {
      answer(409, "Önce RAM filmini indirip değişimi onayla.");
      return;
    }
    if (!films.active() && selectFilm(false)) {
      if (!disableTestPattern() || camera->set_special_effect(camera, 0) != 0) {
        answer(409, "Sensör normal renge geçemedi.");
        return;
      }
      ok = films.start(name.c_str(), a.c_str(), b.c_str(), pair, server.arg("manual") == "1", n, deck,
                       true);
      if (!ok)
        selectFilm(false);
    }
  } else if (op == "digital") {
    ok = selectFilm(false);
    if (ok) {
      session41.creative = server.arg("creative") == "1";
      changed();
    }
  } else if (number("id") == long(films.cur.id) && films.active()) {
    if (op == "resume")
      ok = selectFilm(true);
    else if (op == "wind") {
      ok = films.advance();
      if (ok) {
        windAt = millis();
        notice("FILM SARILDI", 1000);
      }
    } else if (op == "seal" && number("count") == films.cur.count && server.arg("confirm") == "1") {
      long t = number("until");
      if (t >= 0 && (!t || films.sd) && films.seal(t, stampNow())) {
        selectFilm(false);
        ok = true;
        notice("FILM KAPANDI");
      }
    }
  }
  if (ok) {
    showOffer = false;
    if (dirty)
      saveNow();
    mode = Live;
    reviewUntil = 0;
    wake();
    redraw = true;
  }
  answer(ok ? 200 : 409, ok ? "Tamam" : "Film değişti veya işlem uygun değil. Tekrar kontrol et.");
}
void filmRoutes() {
  server.on("/film", HTTP_POST, filmAction);
  server.on("/rolls", HTTP_GET, []() {
    uint32_t ids[6];
    size_t n = films.page(server.arg("before").toInt(), ids, 6);
    String list;
    list.reserve(3200);
    list = "{\"items\":[";
    bool first = true;
    for (size_t i = 0; i < n; i++) {
      Reel x{};
      if (!films.get(ids[i], x))
        continue;
      if (!first)
        list += ',';
      first = false;
      describe(list, x, false);
    }
    list += "],\"before\":";
    list += n == 6 ? ids[5] : 0u;
    list += "}";
    json(list);
  });
  server.on("/roll", HTTP_GET, []() {
    Reel x{};
    long k = server.arg("id").toInt();
    if (k < 1 || !films.get(k, x)) {
      answer(404, "Albüm bulunamadı.");
      return;
    }
    String data;
    data.reserve(840);
    describe(data, x, true);
    json(data);
  });
  server.on("/frame", HTTP_GET, []() {
    Reel x{};
    long i = server.arg("i").toInt(), k = server.arg("id").toInt();
    if (k < 1 || i < 1 || !films.get(k, x) || !x.visible(i, stampNow())) {
      answer(403, "Kare henüz açık değil.");
      return;
    }
    if (films.sd) {
      File f = films.frame(k, i);
      if (!f) {
        answer(404, "Kare kartta bulunamadı.");
        return;
      }
      server.sendHeader("Cache-Control", "no-store");
      server.streamFile(f, "image/jpeg");
      f.close();
    } else {
      size_t n = 0;
      auto p = films.ram(i, n);
      jpeg(p, n);
    }
  });
}
