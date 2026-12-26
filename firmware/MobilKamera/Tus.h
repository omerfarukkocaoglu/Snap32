#pragma once
#include <stdint.h>
// Tüm zamanlar milisaniye. Taşma durumunda da farklar unsigned hesaplanır.
enum Command : uint8_t { None, One, Two, Three, Menu, Radio, Sleep, Wind };
struct Gesture {
  bool raw = false, down = false, armed = false;
  uint32_t changed = 0, start = 0, released = 0;
  uint8_t clicks = 0;
  static Command hold(uint32_t t) {
    return t >= 8000 ? Sleep : t >= 4000 ? Radio : t >= 1500 ? Menu : t >= 800 ? Wind : None;
  }
  Command sample(bool input, uint32_t now) {
    if (raw != input) {
      raw = input;
      changed = now;
    }
    if (!armed) {
      if (!raw && now - changed >= 60)
        armed = true;
      return None;
    }
    if (raw != down && now - changed >= 30) {
      down = raw;
      if (down)
        start = changed;
      else {
        Command c = hold(changed - start);
        if (c) {
          clicks = 0;
          return c;
        }
        released = changed;
        if (++clicks == 3) {
          clicks = 0;
          return Three;
        }
      }
    }
    if (!raw && !down && clicks && now - released >= 310) {
      Command c = clicks == 1 ? One : Two;
      clicks = 0;
      return c;
    }
    return None;
  }
};
