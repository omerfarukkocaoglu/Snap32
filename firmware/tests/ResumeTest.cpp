#include "MemFS.h"
#include "Film.h"
#include "KameraDepo.h"
struct Nvs {
  map<string, Bytes> data;
  int writes = 0;
  size_t limit = 4096;
  size_t getBytesLength(const char *k) { return data.count(k) ? data[k].size() : 0; }
  size_t getBytes(const char *k, void *out, size_t n) {
    size_t z = min(n, getBytesLength(k));
    if (z)
      memcpy(out, data[k].data(), z);
    return z;
  }
  size_t putBytes(const char *k, const void *in, size_t n) {
    ++writes;
    n = min(n, limit);
    auto b = (const uint8_t *)in;
    data[k] = Bytes(b, b + n);
    return n;
  }
};
using Snap = Settings41<uint32_t>;
using History = Alternating41<Snap>;
void journal() {
  Nvs prefs;
  History h;
  Snap a{}, out{};
  assert(!h.load(prefs, out));
  a.config = 92;
  a.theme = 1;
  assert(h.save(prefs, a) && h.save(prefs, a) && prefs.writes == 1);
  Session41 s;
  s.plan(871, 1, 4, 2);
  s.write(a);
  assert(h.save(prefs, a));
  assert(prefs.writes == 2);
  auto n = prefs.data.at("cfg41a").size();
  for (size_t cut = 0; cut < n; cut++) {
    Nvs p = prefs;
    History prev, next;
    assert(prev.load(p, out) && out.config == 92 && out.pending == 1);
    p.limit = cut;
    out.config = 94;
    assert(!prev.save(p, out));
    assert(next.load(p, out) && out.config == 92 && out.pending == 1);
    assert(next.fallback == (cut > 0));
  }
  for (size_t i = 0; i < n; i++) {
    Nvs x = prefs;
    x.data["cfg41b"][i] ^= 0x10;
    History r;
    assert(r.load(x, out) && r.fallback && out.config == 92 && !out.pending);
    x.data["cfg41a"][i] ^= 0x1;
    assert(!r.load(x, out));
  }
  History boot;
  assert(boot.load(prefs, out));
  Session41 restored;
  restored.restore(out);
  assert(restored.pending == 1 && restored.interval == 4 && restored.motion == 2 && restored.creative);
  for (int k = 1; k <= 2; k++) {
    restored.plan(871, k, 3, 1);
    for (unsigned id : {0u, 871u, 881u})
      for (int mask = 0; mask < 8; mask++)
        assert(restored.canResume(id, mask & 1, mask & 2, mask & 4) == (id == 871 && mask == 1));
  }
  restored.clearJob();
  restored.write(a);
  assert(boot.save(prefs, a));
  History end;
  assert(end.load(prefs, out) && !out.pending && !out.card && out.creative);
  a.pending = 1;
  assert(!end.save(prefs, a));
  a.card = 123;
  a.interval = 5;
  assert(!end.save(prefs, a));
  printf("PASS settings, %zu write cuts and %zu corruption positions, 48 resume guards, explicit stop\n",
         n, n);
}
const char *marker = "/MobilKamera/PEND.CHK", *tmp = "/MobilKamera/PENDING.TMP",
           *target = "/MobilKamera/P0000002.JPG";
Bytes data(size_t n) {
  Bytes b(n, 42);
  b[0] = 255;
  b[1] = 216;
  b[n - 2] = 255;
  b[n - 1] = 217;
  return b;
}
void digital() {
  int total = 0;
  for (size_t n : {5, 767, 768, 769, 1536, 1537, 81941})
    for (int k = 0; k < 8; k++) {
      files.clear();
      dirs.clear();
      auto b = data(n);
      KameraDepo initial;
      assert(initial.mount() && initial.card);
      assert(initial.append(b.data(), n, 12) == 1);
      assert(Staged::header(marker, 2, b.data(), n, 13));
      files[tmp] = b;
      if (k == 1)
        files[tmp].pop_back();
      if (k == 2)
        files[tmp][n / 2] ^= 0x08;
      if (k == 3)
        files[marker][1] ^= 0x10;
      if (k == 4)
        files.erase(marker);
      if (k == 5)
        files[target] = b;
      if (k == 6)
        files.erase(tmp);
      if (k == 7)
        files["/MobilKamera/P0000001.JPG"].pop_back();
      KameraDepo boot;
      assert(boot.mount());
      assert(boot.card == initial.card);
      assert(!files.count(tmp));
      assert(boot.latest() == ((k == 0 || k == 5 || k == 7) ? 2 : 1));
      if (k == 0 || k == 7)
        assert(boot.recovery == 1 && boot.latestTime == 13 && files[target] == b);
      else if (k == 6)
        assert(boot.recovery == 0);
      else
        assert(boot.recovery == 2 && files.count("/MobilKamera/LOST00.BAD"));
      if (k == 5)
        assert(files[target] == b);
      KameraDepo again;
      assert(again.mount() && again.recovery == 0 && again.latest() == boot.latest());
      assert(again.append(b.data(), n) == boot.latest() + 1);
      total++;
    }
  files.clear();
  dirs.clear();
  KameraDepo one;
  assert(one.mount());
  auto b = data(12000);
  assert(one.append(b.data(), b.size()) == 1);
  files["/MobilKamera/P0000001.JPG"][50] ^= 1;
  KameraDepo broken;
  assert(broken.mount() && broken.recovery == 3 && !broken.latest() &&
         !broken.append(b.data(), b.size()));
  files["/MobilKamera/MEDIA.ID"][0] ^= 1;
  KameraDepo mismatch;
  assert(mismatch.mount() && !mismatch.card);
  printf("PASS %d digital interruptions, damaged last frame and card identity\n", total);
}
void film() {
  for (int k = 0; k < 5; k++) {
    files.clear();
    dirs.clear();
    auto b = data(1537);
    FilmStore f;
    f.mount(true);
    assert(f.start("Bir", "A", "B", true, true, 24, 2, false));
    for (int i = 0; i < 7; i++) {
      assert(f.advance());
      assert(f.save(b.data(), b.size(), 1800000000 + i));
    }
    assert(f.select(false));
    FilmStore pause;
    pause.mount(true);
    assert(pause.active() && !pause.shooting() && pause.cur.count == 7 && !pause.cur.armed);
    assert(pause.select(true) && pause.advance());
    FilmStore r;
    r.mount(true);
    assert(r.shooting() && r.cur.armed);
    string root = "/MK4/R0000001/";
    assert(Staged::header((root + "FRAME.CHK").c_str(), 8, b.data(), b.size(), 1800000007));
    files[root + "FRAME.TMP"] = b;
    if (k == 1)
      files[root + "FRAME.TMP"][510] ^= 1;
    if (k == 2)
      files[root + "FRAME.TMP"].resize(120);
    if (k == 3)
      files.erase(root + "FRAME.CHK");
    if (k == 4) {
      files[root + "F08.JPG"] = b;
      files.erase(root + "FRAME.TMP");
    }
    FilmStore q;
    q.mount(true);
    assert(!q.fault && q.shooting());
    bool ok = k == 0 || k == 4;
    if (ok)
      assert(q.recovery == 1 && q.cur.count == 8 && q.cur.dates[7] == 1800000007 && !q.cur.armed);
    else {
      assert(q.recovery == 2 && q.cur.count == 7 && q.cur.armed && files.count(root + "LOST00.BAD"));
      assert(q.save(b.data(), b.size(), 1800000007));
    }
    FilmStore last;
    last.mount(true);
    assert(last.cur.count == 8 && !last.fault && !last.recovery);
  }
  puts(
      "PASS film pause, resume, manual winding, damaged and complete frame recovery, idempotent reboot");
}
int main() {
  journal();
  digital();
  film();
  puts("RESUME PASS");
}
