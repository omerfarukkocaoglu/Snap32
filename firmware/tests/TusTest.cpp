#include <initializer_list>
#include <cassert>
#include <cstdio>
#include "Tus.h"
struct Sim {
  uint32_t t;
  Gesture g;
  Command event = None;
  int count = 0;
  Sim(uint32_t t = 0) : t(t) {}
  void wait(int ms, bool isDown = false) {
    while (ms--) {
      Command c = g.sample(isDown, t++);
      if (c) {
        event = c;
        count++;
      }
    }
  }
  void test(Command expected) {
    assert(count == (expected == None ? 0 : 1));
    assert(event == expected);
  }
};
int main() {
  int cases = 0;
  for (uint32_t start : {0u, 0xfffffccaU}) {
    for (int press :
         {5, 29, 31, 60, 799, 800, 801, 1499, 1500, 1501, 3999, 4000, 4001, 7999, 8000, 12000}) {
      Sim s(start);
      s.wait(100);
      s.wait(press, true);
      s.test(None);
      s.wait(400);
      s.test(press < 30     ? None
             : press < 800  ? One
             : press < 1500 ? Wind
             : press < 4000 ? Menu
             : press < 8000 ? Radio
                            : Sleep);
      cases++;
    }
    for (int clicks = 1; clicks <= 3; clicks++) {
      Sim s(start);
      s.wait(100);
      for (int j = 0; j < clicks; j++) {
        s.wait(6, true);
        s.wait(7);
        s.wait(80, true);
        s.wait(5);
        s.wait(6, true);
        s.wait(90);
      }
      s.wait(400);
      s.test(Command(clicks));
      cases++;
    }
    Sim boot(start);
    boot.wait(10000, true);
    boot.wait(500);
    boot.test(None);
    boot.wait(150, true);
    boot.wait(500);
    boot.test(One);
    cases += 2;
    Sim hold(start);
    hold.wait(100);
    hold.wait(110, true);
    hold.wait(80);
    hold.wait(2100, true);
    hold.wait(500);
    hold.test(Menu);
    cases++;
  }
  printf("Gesture: %d scenarios OK\n", cases);
}
