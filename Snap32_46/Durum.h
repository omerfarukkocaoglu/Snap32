#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// CRC of raw packed data, used only for accidental write corruption.
inline uint32_t mkCrcStep(uint32_t v, const uint8_t *p, size_t n) {
  while (n--) {
    v ^= *p++;
    for (int i = 0; i < 8; i++)
      v = (v >> 1) ^ ((v & 1) ? 0xedb88320u : 0);
  }
  return v;
}
inline uint32_t mkCrc(const void *p, size_t n) { return ~mkCrcStep(~0u, (const uint8_t *)p, n); }

// Settings and automation intent share one commit. Two slots, no active-pointer write.
template <class ConfigT> struct Settings41 {
  ConfigT config;
  uint8_t theme, panel, creative, pending;
  uint8_t interval, motion;
  uint32_t card;
  bool valid() const {
    return theme < 3 && panel <= 1 && creative <= 1 && pending <= 2 && interval < 5 && motion < 3 &&
           (!pending || card);
  }
};
template <class T> class Alternating41 {
  struct Record {
    uint32_t tag, seq;
    T value;
    uint32_t crc;
    bool valid() const {
      return tag == 0x314b4d41u && mkCrc(this, offsetof(Record, crc)) == crc && value.valid();
    }
  };
  Record latest{};
  int current = -1;
  static const char *key(int i) { return i ? "cfg41b" : "cfg41a"; }
  template <class S> bool read(S &store, int i, Record &r) {
    return store.getBytesLength(key(i)) == sizeof(r) &&
           store.getBytes(key(i), &r, sizeof(r)) == sizeof(r) && r.valid();
  }

public:
  bool fallback = false;
  template <class S> bool load(S &store, T &out) {
    current = -1;
    fallback = false;
    for (int i = 0; i < 2; i++) {
      Record r{};
      if (read(store, i, r)) {
        if (current < 0 || int32_t(r.seq - latest.seq) > 0) {
          current = i;
          latest = r;
        }
      } else if (store.getBytesLength(key(i)))
        fallback = true;
    }
    if (current < 0)
      return false;
    out = latest.value;
    return true;
  }
  template <class S> bool save(S &store, const T &value) {
    if (!value.valid())
      return false;
    if (current >= 0 && !fallback && !memcmp(&value, &latest.value, sizeof(value)))
      return true;
    Record r{};
    r.tag = 0x314b4d41u;
    r.seq = current < 0 ? 1 : latest.seq + 1;
    r.value = value;
    r.crc = mkCrc(&r, offsetof(Record, crc));
    int next = current == 0 ? 1 : 0;
    if (store.putBytes(key(next), &r, sizeof(r)) != sizeof(r))
      return false;
    Record check{};
    if (!read(store, next, check) || check.seq != r.seq || check.crc != r.crc)
      return false;
    current = next;
    latest = check;
    fallback = false;
    return true;
  }
};
// A remembered job never starts the shutter at boot. The job is a proposal only.
struct Session41 {
  uint32_t card = 0;
  uint8_t pending = 0, interval = 0, motion = 0;
  bool creative = false;
  void clearJob() {
    card = 0;
    pending = interval = motion = 0;
  }
  void plan(uint32_t medium, uint8_t kind, uint8_t gap, uint8_t sense) {
    card = medium;
    pending = kind;
    interval = gap;
    motion = sense;
    creative = true;
  }
  bool canResume(uint32_t medium, bool sensor, bool film, bool blocked) const {
    return pending >= 1 && pending <= 2 && card && card == medium && sensor && !film && !blocked;
  }
  template <class T> void restore(const T &x) {
    card = x.card;
    pending = x.pending;
    interval = x.interval;
    motion = x.motion;
    creative = x.creative;
  }
  template <class T> void write(T &x) const {
    x.card = card;
    x.pending = pending;
    x.interval = interval;
    x.motion = motion;
    x.creative = creative;
  }
};
