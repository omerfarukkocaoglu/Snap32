#pragma once

#include <FS.h>
#include <SD_MMC.h>
#include "Kayit.h"

class KameraDepo {
  static constexpr uint32_t maxId = 9999999;
  bool mounted = false;
  uint32_t lastId = 0;

  static bool parseName(const char *name, uint32_t &id) {
    const char *slash = strrchr(name, '/');
    name = slash ? slash + 1 : name;
    if (strlen(name) != 12 || name[0] != 'P' || strcmp(name + 8, ".JPG") != 0)
      return false;
    id = 0;
    for (int i = 1; i < 8; ++i) {
      if (name[i] < '0' || name[i] > '9')
        return false;
      id = id * 10 + (name[i] - '0');
    }
    return id > 0;
  }

  static void nameFor(uint32_t id, char *path, size_t size) {
    snprintf(path, size, "/MobilKamera/P%07lu.JPG", (unsigned long)id);
  }

public:
  uint8_t recovery = 0;
  uint32_t card = 0, latestTime = 0;
  uint32_t latest() const { return recovery == 3 ? 0 : lastId; }
  void recover() {
    Staged::Mark m{};
    const char *tmp = "/MobilKamera/PENDING.TMP";
    bool has = Staged::readMark("/MobilKamera/PEND.CHK", m);
    char dest[40];
    nameFor(m.id, dest, sizeof(dest));
    recovery = Staged::restore(tmp, dest, has && m.id > lastId ? &m : nullptr);
    if (recovery == 1)
      lastId = m.id;
    if (lastId) {
      nameFor(lastId, dest, sizeof(dest));
      bool match = has && m.id == lastId;
      if (!Staged::check(dest, match ? &m : nullptr))
        recovery = 3;
      else if (match)
        latestTime = m.stamp;
    }
  }
  void identify() {
    // An opaque medium ID avoids unknowingly resuming a job on another card.
    const char *name = "/MobilKamera/MEDIA.ID";
    uint32_t id[2] = {};
    if (!SD_MMC.exists(name)) {
      id[0] = esp_random() | 1u;
      id[1] = ~id[0];
      File f = SD_MMC.open(name, FILE_WRITE);
      if (!f || f.write((const uint8_t *)id, sizeof(id)) != sizeof(id))
        return;
      f.flush();
      f.close();
    }
    File f = SD_MMC.open(name, FILE_READ);
    if (f && f.size() == sizeof(id) && f.read((uint8_t *)id, sizeof(id)) == sizeof(id) &&
        id[1] == ~id[0])
      card = id[0];
  }
  bool ready() const { return mounted; }

  bool erase(uint32_t id) {
    if (!mounted || !id || id > maxId)
      return false;
    char path[32];
    nameFor(id, path, sizeof(path));
    return SD_MMC.remove(path);
  }
  uint32_t neighbor(uint32_t current, bool newer) {
    if (!mounted)
      return 0;
    File dir = SD_MMC.open("/MobilKamera");
    uint32_t candidate = 0;
    for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
      uint32_t n;
      if (!f.isDirectory() && parseName(f.name(), n)) {
        if (newer ? (n > current && (!candidate || n < candidate))
                  : ((!current || n < current) && n > candidate))
          candidate = n;
      }
      f.close();
    }
    return candidate;
  }
  bool mount() {
    if (mounted)
      return true;
    if (!SD_MMC.begin("/sdcard", true, false))
      return false; // 1 bit, biçimlendirme yok
    if (SD_MMC.cardType() == CARD_NONE ||
        (!SD_MMC.exists("/MobilKamera") && !SD_MMC.mkdir("/MobilKamera"))) {
      SD_MMC.end();
      return false;
    }
    File directory = SD_MMC.open("/MobilKamera");
    if (!directory || !directory.isDirectory()) {
      directory.close();
      SD_MMC.end();
      return false;
    }
    lastId = 0;
    for (File file = directory.openNextFile(); file; file = directory.openNextFile()) {
      uint32_t id;
      if (!file.isDirectory() && parseName(file.name(), id) && id > lastId)
        lastId = id;
      file.close();
    }
    directory.close();
    recover();
    identify();
    mounted = true;
    return true;
  }

  uint32_t append(const uint8_t *data, size_t length, uint32_t stamp = 0) {
    if (!mounted || recovery == 3 || lastId >= maxId)
      return 0;
    char path[32];
    do {
      if (lastId >= maxId)
        return 0;
      nameFor(++lastId, path, sizeof(path));
    } while (SD_MMC.exists(path));
    const char *tempPath = "/MobilKamera/PENDING.TMP";
    if (!Staged::publish(tempPath, path, "/MobilKamera/PEND.CHK", lastId, data, length, stamp)) {
      if (SD_MMC.exists(tempPath))
        recovery = 3;
      return 0;
    }
    return lastId;
  }

  File photo(uint32_t id) {
    if (!mounted || !id || id > maxId)
      return File();
    char path[32];
    nameFor(id, path, sizeof(path));
    return SD_MMC.open(path, FILE_READ);
  }

  // Sadece eldeki sayfaya girebilecek en yeni kimlikleri RAM'de tut.
  size_t page(uint32_t before, uint32_t *ids, size_t capacity) {
    if (!mounted || !capacity)
      return 0;
    File directory = SD_MMC.open("/MobilKamera");
    size_t count = 0;
    for (File file = directory.openNextFile(); file; file = directory.openNextFile()) {
      uint32_t id;
      if (!file.isDirectory() && parseName(file.name(), id) && (!before || id < before)) {
        size_t pos = 0;
        while (pos < count && ids[pos] > id)
          ++pos;
        if (pos < capacity) {
          if (count < capacity)
            ++count;
          for (size_t i = count - 1; i > pos; --i)
            ids[i] = ids[i - 1];
          ids[pos] = id;
        }
      }
      file.close();
    }
    return count;
  }
};
