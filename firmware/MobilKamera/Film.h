#pragma once
#include "Kayit.h"
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

// Two independent metadata slots. Only fully published JPEGs count as exposures.
struct Reel {
  uint32_t magic, seq, id, unlock, dates[36];
  uint8_t count, limit, pair, manual, armed, deck, sealed, reserved;
  char title[49], first[25], second[25];
  uint8_t pad[1];
  uint32_t crc;
  bool full() const { return count >= limit; }
  bool ready(uint32_t now) const { return sealed && (!unlock || (now > 1704067200UL && now >= unlock)); }
  bool visible(unsigned i, uint32_t now) const { return ready(now) && i >= 1 && i <= count; }
  uint32_t checksum() const {
    uint32_t v = ~0u;
    for (size_t i = 0; i < offsetof(Reel, crc); i++) {
      v ^= reinterpret_cast<const uint8_t *>(this)[i];
      for (int j = 0; j < 8; j++)
        v = (v >> 1) ^ ((v & 1) ? 0xEDB88320u : 0);
    }
    return ~v;
  }
  static bool lengthOK(bool sd, bool together, int n) {
    return sd ? (n == 12 || n == 24 || (!together && n == 27) || n == 36) : n == (together ? 4 : 3);
  }
  bool valid(uint32_t k) const {
    return magic == 0x344B4D52 && id == k && k > 0 && k <= 9999999 && seq && count <= limit &&
           lengthOK(true, pair, limit) && pair <= 1 && manual <= 1 && armed <= 1 && sealed <= 1 &&
           deck <= 5 && !title[48] && !first[24] && !second[24] && checksum() == crc;
  }
  bool canShoot() const { return id && !sealed && !full() && (!manual || armed); }
  bool advance() {
    if (!id || sealed || full() || !manual || armed)
      return false;
    armed = 1;
    return true;
  }
  bool commitFrame(uint32_t stamp) {
    if (!canShoot())
      return false;
    dates[count++] = stamp;
    armed = !manual;
    return true;
  }
  bool closeRoll(uint32_t when, uint32_t now) {
    if (!id || sealed || (when && (!count || now <= 1704067200UL || when <= now || when > 2147483646u)))
      return false;
    sealed = 1;
    unlock = when;
    return true;
  }
};
static_assert(offsetof(Reel, crc) + 4 == sizeof(Reel), "metadata layout");
#ifndef REEL_TEST
class FilmStore {
  uint8_t *demo[4] = {};
  size_t sizes[4] = {};
  uint32_t newest = 0;
  bool loaded = false;
  void clearRam() {
    for (int i = 0; i < 4; i++) {
      free(demo[i]);
      demo[i] = nullptr;
      sizes[i] = 0;
    }
  }
  static void path(char *p, uint32_t k, const char *suffix = "") {
    snprintf(p, 48, "/MK4/R%07lu%s", (unsigned long)k, suffix);
  }
  static void image(char *p, uint32_t k, int n) {
    char leaf[16];
    snprintf(leaf, sizeof(leaf), "/F%02d.JPG", n);
    path(p, k, leaf);
  }
  static uint32_t dirID(const char *s) {
    const char *p = strrchr(s, '/');
    if (p)
      s = p + 1;
    if (strlen(s) != 8 || s[0] != 'R')
      return 0;
    uint32_t k = 0;
    for (int i = 1; i <= 7; i++) {
      if (s[i] < '0' || s[i] > '9')
        return 0;
      k = k * 10 + s[i] - '0';
    }
    return k;
  }
  static bool slot(uint32_t k, int i, Reel &out) {
    char p[48];
    path(p, k, i ? "/B.DAT" : "/A.DAT");
    if (!SD_MMC.exists(p))
      return false;
    File f = SD_MMC.open(p, FILE_READ);
    return f && f.size() == sizeof(out) && f.read((uint8_t *)&out, sizeof(out)) == sizeof(out) &&
           out.valid(k);
  }
  bool commit(Reel &next) {
    if (sd) {
      ++next.seq;
      next.crc = next.checksum();
      char p[48];
      path(p, next.id, (next.seq & 1) ? "/B.DAT" : "/A.DAT");
      File f = SD_MMC.open(p, FILE_WRITE);
      if (!f || f.write((uint8_t *)&next, sizeof(next)) != sizeof(next))
        return false;
      f.flush();
      f.close();
      Reel test{};
      if (!slot(next.id, next.seq & 1, test) || test.seq != next.seq || test.crc != next.crc)
        return false;
    }
    cur = next;
    return true;
  }

public:
  Reel cur{};
  bool sd = false, fault = false, selected = false;
  uint8_t recovery = 0;
  // Keep byte layout of v4.0, which always set reserved to zero.
  bool select(bool shoot) {
    if (!active()) {
      selected = false;
      return !shoot;
    }
    if (fault) {
      selected = false;
      return !shoot;
    }
    if (cur.reserved != uint8_t(!shoot)) {
      Reel r = cur;
      r.reserved = !shoot;
      if (!commit(r)) {
        fault = true;
        selected = false;
        return false;
      }
    }
    selected = shoot;
    return true;
  }
  bool active() const { return cur.id && !cur.sealed; }
  bool shooting() const { return selected && active(); }
  bool get(uint32_t k, Reel &out) const {
    if (!k || k > 9999999)
      return false;
    if (k == cur.id) {
      out = cur;
      return true;
    }
    if (!sd)
      return false;
    Reel b{};
    bool a = slot(k, 0, out), ok = slot(k, 1, b);
    if (ok && (!a || b.seq > out.seq))
      out = b;
    return ok || a;
  }
  size_t page(uint32_t before, uint32_t *ids, size_t cap) const {
    if (!cap)
      return 0;
    if (!sd) {
      if (cur.id && (!before || cur.id < before)) {
        ids[0] = cur.id;
        return 1;
      }
      return 0;
    }
    File d = SD_MMC.open("/MK4");
    if (!d)
      return 0;
    size_t n = 0;
    for (File f = d.openNextFile(); f; f = d.openNextFile()) {
      uint32_t id = f.isDirectory() ? dirID(f.name()) : 0;
      f.close();
      if (!id || (before && id >= before))
        continue;
      size_t j = 0;
      while (j < n && ids[j] > id)
        j++;
      if (j < cap) {
        if (n < cap)
          n++;
        for (size_t i = n - 1; i > j; i--)
          ids[i] = ids[i - 1];
        ids[j] = id;
      }
    }
    return n;
  }
  void mount(bool card) {
    sd = card;
    loaded = true;
    if (!sd)
      return;
    if (!SD_MMC.exists("/MK4") && !SD_MMC.mkdir("/MK4")) {
      fault = true;
      return;
    }
    uint32_t k;
    if (!page(0, &k, 1))
      return;
    newest = k;
    Reel a{};
    if (!get(k, a)) {
      fault = true;
      return;
    }
    cur = a;
    selected = active() && !a.reserved;
    if (!active())
      return;
    char p[48], tmp[48], marker[48];
    path(tmp, k, "/FRAME.TMP");
    path(marker, k, "/FRAME.CHK");
    Staged::Mark m{};
    bool has = Staged::readMark(marker, m);
    // A completed and indexed JPEG stays counted. Stop on a damaged latest file.
    if (a.count) {
      image(p, k, a.count);
      if (!Staged::check(p, has && m.id == a.count ? &m : nullptr)) {
        fault = true;
        recovery = 3;
        selected = false;
        return;
      }
    }
    image(p, k, a.count + 1);
    bool match = !a.full() && m.id == unsigned(a.count + 1) && has;
    recovery = Staged::restore(tmp, p, match ? &m : nullptr);
    if (recovery == 3) {
      fault = true;
      selected = false;
      return;
    }
    if (!a.full() && SD_MMC.exists(p)) {
      // A 4.0 orphan may predate the integrity sidecar.
      if (!Staged::check(p, match ? &m : nullptr)) {
        recovery = Staged::isolate(p);
        if (recovery == 3) {
          fault = true;
          selected = false;
        }
        return;
      }
      a.armed = 1;
      if (!a.commitFrame(match ? m.stamp : 0) || !commit(a)) {
        fault = true;
        selected = false;
        recovery = 3;
      } else if (!recovery)
        recovery = 1;
    }
  }
  bool start(const char *name, const char *a, const char *b, bool pair, bool manual, int n, int deck,
             bool discard) {
    if (!loaded || fault || active() || newest >= 9999999 || deck < 0 || deck > 5 ||
        !Reel::lengthOK(sd, pair, n) || (!sd && cur.count && !discard) || strlen(name) > 48 ||
        strlen(a) > 24 || strlen(b) > 24)
      return false;
    Reel r{};
    r.magic = 0x344B4D52;
    r.id = newest + 1;
    r.limit = n;
    r.pair = pair;
    r.manual = manual;
    r.armed = !manual;
    r.deck = deck;
    strcpy(r.title, name);
    strcpy(r.first, a);
    strcpy(r.second, b);
    if (sd) {
      char p[48];
      path(p, r.id);
      if (SD_MMC.exists(p) || !SD_MMC.mkdir(p))
        return false;
      if (!commit(r)) {
        fault = true;
        return false;
      }
    } else {
      clearRam();
      cur = r;
    }
    newest = r.id;
    selected = true;
    return true;
  }
  bool advance() {
    Reel r = cur;
    if (!shooting() || fault || !r.advance())
      return false;
    if (!commit(r)) {
      fault = true;
      return false;
    }
    return true;
  }
  bool save(const uint8_t *data, size_t bytes, uint32_t now) {
    Reel r = cur;
    if (!shooting() || fault || !r.commitFrame(now))
      return false;
    if (sd) {
      char p[48], tmp[48];
      image(p, r.id, r.count);
      path(tmp, r.id, "/FRAME.TMP");
      if (SD_MMC.exists(p)) {
        fault = true;
        return false;
      }
      char marker[48];
      path(marker, r.id, "/FRAME.CHK");
      if (!Staged::publish(tmp, p, marker, r.count, data, bytes, now)) {
        if (SD_MMC.exists(tmp))
          fault = true;
        return false;
      }
      if (!commit(r)) {
        fault = true;
        return false;
      }
    } else {
      if (bytes > 200000 || cur.count >= 4)
        return false;
      uint8_t *p = (uint8_t *)ps_malloc(bytes);
      if (!p)
        return false;
      memcpy(p, data, bytes);
      demo[cur.count] = p;
      sizes[cur.count] = bytes;
      cur = r;
    }
    return true;
  }
  bool seal(uint32_t stamp, uint32_t now) {
    Reel r = cur;
    if (!active() || fault || !r.closeRoll(stamp, now))
      return false;
    if (!commit(r)) {
      fault = true;
      return false;
    }
    selected = false;
    return true;
  }
  File frame(uint32_t id, int n) {
    char p[48];
    image(p, id, n);
    return SD_MMC.open(p, FILE_READ);
  }
  const uint8_t *ram(int i, size_t &n) const {
    n = i >= 1 && i <= 4 ? sizes[i - 1] : 0;
    return n ? demo[i - 1] : nullptr;
  }
} films;
#endif
