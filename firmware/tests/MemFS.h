#include <stdint.h>
#pragma once
#include <algorithm>
#include <map>
#include <memory>
#include <cassert>
#include <vector>
#include <set>
#include <string>
#include <cstring>
#include <cstdlib>
#include <cstdio>
using namespace std;
#define FILE_READ 1
#define FILE_WRITE 2
#define ps_malloc malloc
using Bytes = vector<uint8_t>;
map<string, Bytes> files;
set<string> dirs;
bool powerLoss = false, shortFrame = false;
struct File {
  string p;
  size_t cursor = 0;
  map<string, Bytes>::iterator itFile;
  bool good = false;
  set<string>::iterator it;
  File() = default;
  File(string s, bool ok = true) : p(s), itFile(files.begin()), good(ok), it(dirs.begin()) {}
  operator bool() const { return good; }
  bool isDirectory() { return dirs.count(p); }
  const char *name() { return p.c_str(); }
  size_t size() { return files[p].size(); }
  size_t write(const uint8_t *d, size_t n) {
    if ((powerLoss && p.find(".DAT") != string::npos) || (shortFrame && p.find(".TMP") != string::npos))
      --n;
    files[p] = Bytes(d, d + n);
    return n;
  }
  size_t read(uint8_t *d, size_t n) {
    auto &v = files[p];
    auto z = min(v.size() - cursor, n);
    if (z)
      memcpy(d, v.data() + cursor, z);
    cursor += z;
    return z;
  }
  void close() { good = false; }
  void flush() {}
  File openNextFile() {
    while (it != dirs.end()) {
      string s = *it++;
      if (s.substr(0, s.find_last_of('/')) == p)
        return File(s);
    }
    while (itFile != files.end()) {
      string s = (itFile++)->first;
      if (s.substr(0, s.find_last_of('/')) == p)
        return File(s);
    }
    return File();
  }
};
#define CARD_NONE 0
uint32_t esp_random() {
  static uint32_t seed = 73;
  return seed += 2;
}
struct FS {
  bool begin(const char *, bool, bool) { return true; }
  int cardType() { return 1; }
  void end() {}
  bool exists(const char *name) { return dirs.count(name) || files.count(name); }
  bool mkdir(const char *name) { return dirs.insert(name).second; }
  File open(const char *name, int m = FILE_READ) { return File(name, m == FILE_WRITE || exists(name)); }
  bool remove(const char *name) { return files.erase(name); }
  bool rename(const char *a, const char *b) {
    if (!files.count(a))
      return false;
    files[b] = files[a];
    files.erase(a);
    return true;
  }
} SD_MMC;
