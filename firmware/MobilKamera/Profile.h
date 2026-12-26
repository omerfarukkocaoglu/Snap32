#pragma once
#include <stdint.h>
namespace snap32 {
enum Load : uint8_t { Low, Balanced, High };
inline Load checked(unsigned n) { return n <= High ? Load(n) : Balanced; }
inline Load next(Load n) { return checked((n + 1) % 3); }
inline const char *title(Load n) {
  return n == Low ? "Yuk: Dusuk" : n == High ? "Yuk: Yuksek" : "Yuk: Orta";
}
// Minimum rest after each preview. Never queue overdue frames.
inline uint32_t rest(Load n) { return n == Low ? 900u : n == High ? 150u : 400u; }
inline bool ready(Load n, uint32_t now, uint32_t last) { return now-last >= rest(n); }
}
