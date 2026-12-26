#include "MemFS.h"
#include "Film.h"
#include "Gorev.h"
int main() {
  uint32_t t = 1800000000;
  uint8_t jpeg[] = {255, 216, 123, 255, 217};
  size_t count = 0;
  for (bool card : {true, false})
    for (bool pair : {true, false})
      for (bool manual : {false, true})
        for (int n : {-1, 0, 3, 4, 12, 24, 27, 36, 37}) {
          dirs.clear();
          files.clear();
          FilmStore f;
          f.mount(card);
          bool expected =
              card ? (n == 12 || n == 24 || n == 36 || (!pair && n == 27)) : n == (pair ? 4 : 3);
          assert(f.start("Bir", "A", "B", pair, manual, n, 2, false) == expected);
          ++count;
          if (!expected)
            continue;
          assert(f.shooting());
          assert(!f.start("Yeni", "A", "B", pair, manual, n, 2, true));
          for (int i = 0; i < n; i++) {
            if (manual) {
              assert(!f.save(jpeg, 5, t));
              assert(f.advance());
              assert(!f.advance());
            }
            if (card) {
              FilmStore reload;
              reload.mount(true);
              assert(reload.cur.count == i && reload.cur.armed && reload.shooting());
              f = reload;
            }
            assert(f.save(jpeg, 5, t));
            assert(f.cur.count == i + 1);
            assert(!f.cur.visible(1, t));
            if (card) {
              auto frame = f.frame(f.cur.id, i + 1);
              assert(frame && frame.size() == 5);
            } else {
              size_t z;
              auto data = f.ram(i + 1, z);
              assert(data && z == 5 && !memcmp(data, jpeg, 5));
            }
          }
          assert(!f.advance() && !f.save(jpeg, 5, t));
          assert(!f.seal(t - 1, t));
          assert(f.seal(card ? t + 60 : 0, t));
          assert(!f.shooting());
          assert(!f.cur.visible(0, t + 61));
          assert(!f.cur.visible(n + 1, t + 61));
          if (card) {
            FilmStore reload;
            reload.mount(true);
            assert(!reload.active() && !reload.cur.visible(1, 0) && !reload.cur.visible(1, t + 59) &&
                   reload.cur.visible(n, t + 60));
            assert(reload.start("yeni", "a", "b", false, false, 12, 1, false));
            Reel old{};
            assert(reload.get(1, old));
            assert(old.count == n && old.dates[n - 1] == t && old.ready(t + 60));
            assert(!reload.get(0, old));
            old.count ^= 1;
            assert(!old.valid(1));
          } else {
            assert(f.cur.visible(n, 0));
            assert(!f.start("Yeni", "A", "B", false, false, 3, 1, false));
            assert(f.start("Yeni", "A", "B", false, false, 3, 1, true));
          }
        }
  dirs.clear();
  files.clear();
  FilmStore e;
  e.mount(true);
  assert(e.start("test", "A", "B", false, false, 24, 1, false));
  shortFrame = true;
  assert(!e.save(jpeg, 5, t) && !e.cur.count);
  shortFrame = false;
  powerLoss = true;
  assert(!e.save(jpeg, 5, t));
  powerLoss = false;
  FilmStore r;
  r.mount(true);
  assert(r.cur.count == 1 && !r.fault);
  assert(r.save(jpeg, 5, t));
  assert(!r.seal(t + 15, 0));
  assert(r.seal(0, t));
  for (int i = 0; i < 14; i++) {
    assert(r.start("n", "a", "b", false, false, 12, 0, false));
    assert(r.seal(0, t));
  }
  uint32_t ids[6];
  assert(r.page(0, ids, 6) == 6 && ids[0] == 15 && ids[5] == 10);
  assert(r.page(10, ids, 6) == 6 && ids[0] == 9 && ids[5] == 4);
  for (int deck = 0; deck <= 5; deck++)
    for (int i = 0; i < 36; i++)
      assert(strlen(taskAt(deck, i)) < 28);
  printf(
      "Roll matrix %zu cases + interrupted writes, CRC, power cycle, pagination, clock and tasks PASS\n",
      count);
}
