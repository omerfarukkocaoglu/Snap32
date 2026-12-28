#pragma once
#include "Durum.h"
// Sidecar for exactly one in-flight JPEG per folder. No user files are overwritten on recovery.
namespace Staged {
struct Mark {
  uint32_t tag, id, bytes, stamp, sum, crc;
  bool valid() const {
    return tag == 0x4134504au && id && id <= 9999999 && bytes >= 4 && bytes <= 4194304 &&
           crc == mkCrc(this, offsetof(Mark, crc));
  }
};
inline bool readMark(const char *name, Mark &m) {
  if (!SD_MMC.exists(name))
    return false;
  File f = SD_MMC.open(name, FILE_READ);
  return f && f.size() == sizeof(m) && f.read((uint8_t *)&m, sizeof(m)) == sizeof(m) && m.valid();
}
inline bool header(const char *name, uint32_t id, const uint8_t *p, size_t n, uint32_t ts) {
  if (n < 4 || n > 4194304 || p[0] != 255 || p[1] != 216 || p[n - 2] != 255 || p[n - 1] != 217)
    return false;
  Mark m{0x4134504au, id, (uint32_t)n, ts, mkCrc(p, n), 0};
  m.crc = mkCrc(&m, offsetof(Mark, crc));
  File f = SD_MMC.open(name, FILE_WRITE);
  if (!f || f.write((uint8_t *)&m, sizeof(m)) != sizeof(m))
    return false;
  f.flush();
  f.close();
  Mark test{};
  return readMark(name, test) && test.crc == m.crc;
}
// Read in small blocks. A .TMP without a matching length and checksum is never published.
inline bool check(const char *path, const Mark *expected = nullptr) {
  if (!SD_MMC.exists(path))
    return false;
  File f = SD_MMC.open(path, FILE_READ);
  if (!f || f.isDirectory())
    return false;
  size_t left = f.size();
  if (left < 4 || left > 4194304 || (expected && expected->bytes != left))
    return false;
  uint32_t v = ~0u;
  uint8_t buf[768], a = 0, b = 0;
  bool first = true;
  while (left) {
    size_t n = left < sizeof(buf) ? left : sizeof(buf);
    if (f.read(buf, n) != n)
      return false;
    if (first && (buf[0] != 255 || buf[1] != 216))
      return false;
    first = false;
    if (expected)
      v = mkCrcStep(v, buf, n);
    a = n > 1 ? buf[n - 2] : b;
    b = buf[n - 1];
    left -= n;
  }
  return a == 255 && b == 217 && (!expected || ~v == expected->sum);
}
// 0 clean, 1 recovered, 2 incomplete file isolated, 3 unresolved, block further writes.
inline uint8_t isolate(const char *path) {
  char name[64];
  const char *s = strrchr(path, '/');
  if (!s || s - path > 44)
    return 3;
  for (int i = 0; i < 32; i++) {
    snprintf(name, sizeof(name), "%.*s/LOST%02d.BAD", int(s - path), path, i);
    if (!SD_MMC.exists(name))
      return SD_MMC.rename(path, name) ? 2 : 3;
  }
  return 3;
}
inline uint8_t restore(const char *tmp, const char *dest, const Mark *m) {
  if (!SD_MMC.exists(tmp))
    return 0;
  if (!m || !m->valid() || SD_MMC.exists(dest) || !check(tmp, m))
    return isolate(tmp);
  return SD_MMC.rename(tmp, dest) ? 1 : 3;
}
inline bool publish(const char *tmp, const char *dest, const char *mark, uint32_t id, const uint8_t *p,
                    size_t n, uint32_t ts) {
  if (SD_MMC.exists(tmp) || SD_MMC.exists(dest) || !header(mark, id, p, n, ts))
    return false;
  File f = SD_MMC.open(tmp, FILE_WRITE);
  if (!f)
    return false;
  size_t wrote = f.write(p, n);
  f.flush();
  f.close();
  if (wrote != n) {
    isolate(tmp);
    return false;
  }
  return SD_MMC.rename(tmp, dest);
}
} // namespace Staged
