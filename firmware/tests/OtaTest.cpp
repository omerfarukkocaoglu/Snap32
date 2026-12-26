// Run the real web OTA handler with in-memory substitutes for ESP flash, network and clock.
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include <map>
#include <functional>
#include <fstream>
#include <iterator>
#include <algorithm>
using namespace std;
using Bytes = vector<uint8_t>;
struct String : string {
  using string::string;
  String(const string &s) : string(s) {}
  String() : string() {}
  bool endsWith(const string &s) const { return size() >= s.size() && substr(size() - s.size()) == s; }
};
enum {
  U_FLASH,
  ESP_PARTITION_TYPE_DATA,
  ESP_PARTITION_SUBTYPE_DATA_OTA,
  HTTP_POST,
  UPLOAD_FILE_START,
  UPLOAD_FILE_WRITE,
  UPLOAD_FILE_END,
  UPLOAD_FILE_ABORTED
};
struct esp_partition_t {
  unsigned address, size;
};
esp_partition_t currently{0x10000, 0x1e0000}, nextSlot{0x1f0000, 0x1e0000};
bool slotEnabled = true;
esp_partition_t *esp_ota_get_running_partition() { return &currently; }
esp_partition_t *esp_ota_get_next_update_partition(void *) { return slotEnabled ? &nextSlot : nullptr; }
bool esp_partition_find_first(int, int, void *) { return true; }
uint32_t tmNow;
uint32_t millis() { return tmNow; }
struct {
  bool reboot = false;
  void restart() { reboot = true; }
} ESP;
struct FakeFlash {
  bool running = false, failFinalize = false, shortWrite = false;
  Bytes data;
  size_t expected;
  bool isRunning() { return running; }
  bool begin(size_t n, int) {
    data.clear();
    expected = n;
    return running = true;
  }
  size_t write(uint8_t *p, size_t n) {
    if (shortWrite)
      return 0;
    data.insert(data.end(), p, p + n);
    return n;
  }
  void abort() {
    running = false;
    data.clear();
  }
  bool end() {
    running = false;
    return data.size() == expected && !failFinalize;
  }
} Update;
struct Item {
  String name = "firmware", filename = "MobilKamera_4_0.ino.bin";
  unsigned status;
  size_t currentSize;
  uint8_t *buf;
};
struct WebServer {
  Item i;
  map<string, String> headers;
  int code = 0;
  function<void()> finish, receive;
  String header(const char *name) { return headers[name]; }
  void collectHeaders(const char **, int) {}
  void on(const char *, int, function<void()> a, function<void()> b) {
    finish = a;
    receive = b;
  }
  void send(int n, const char *, const char *) { code = n; }
  Item &upload() { return i; }
  void issue(unsigned status) {
    i.status = status;
    receive();
  }
};
#include "KameraOTA.h"
int main(int argc, char **argv) {
  Bytes source;
  if (argc == 2) {
    ifstream f(argv[1], ios::binary);
    assert(f);
    source = Bytes(istreambuf_iterator<char>(f), {});
  } else {
    source.resize(7000, 0xaa);
    source[0] = 233;
    source[12] = source[13] = 0;
    source[32] = 50;
    source[33] = 84;
    source[34] = 205;
    source[35] = 171;
  }
  assert(source.size() > 4096);
  const char *key = "host-only-testkey";
  int tests = 0;
  for (int test = 0; test < 13; ++test) {
    WebServer web;
    KameraOTA ota(web, key);
    ota.registerRoute();
    Bytes send = source;
    Update = FakeFlash();
    tmNow = 0xffffffc0;
    ESP.reboot = false;
    slotEnabled = true;
    web.headers["X-Kamera-Key"] = key;
    web.headers["X-Firmware-Size"] = to_string(send.size());
    switch (test) {
    case 0:
      break;
    case 1:
      web.headers["X-Kamera-Key"] = "wrong";
      break;
    case 2:
      web.i.filename = "update.bin";
      break;
    case 3:
      send[12] = 9;
      break;
    case 4:
      send.pop_back();
      break;
    case 5:
      web.headers["X-Firmware-Size"] = "1966081";
      break;
    case 6:
      send[32] = 0;
      break;
    case 7:
      Update.shortWrite = true;
      break;
    case 8:
      Update.failFinalize = true;
      break;
    case 9:
      slotEnabled = false;
      break;
    case 10:
      web.i.name = "other";
      break;
    case 11:
      send.push_back(0);
      break;
    case 12:
      send.resize(50);
      break;
    }
    web.issue(UPLOAD_FILE_START);
    for (size_t i = 0; i < send.size();) {
      size_t n = min<size_t>(i == 0 ? 4 : i < 36 ? 7 : 1397, send.size() - i);
      web.i.buf = send.data() + i;
      web.i.currentSize = n;
      web.issue(UPLOAD_FILE_WRITE);
      i += n;
    }
    web.issue(test == 12 ? UPLOAD_FILE_ABORTED : UPLOAD_FILE_END);
    web.finish();
    assert(!Update.running);
    if (!test) {
      assert(web.code == 200 && ota.restarting() && Update.data == source);
      tmNow += 699;
      ota.tick();
      assert(!ESP.reboot);
      tmNow++;
      ota.tick();
      assert(ESP.reboot);
    } else {
      assert(web.code >= 400 && !ota.restarting());
      tmNow += 6000;
      ota.tick();
      assert(!ESP.reboot);
    }
    tests++;
  }
  printf("OTA host: %d cases including partial headers, target, size, abort, auth, flash errors PASS "
         "(%zu bytes)\n",
         tests, source.size());
}
