#pragma once

#include <Update.h>
#include <WebServer.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

class KameraOTA {
  WebServer &web;
  const char *password;
  bool allowed = false;
  bool complete = false;
  bool rebootScheduled = false;
  uint32_t rebootAt = 0;
  size_t expected = 0;
  size_t received = 0;
  uint8_t header[36] = {};
  size_t headerBytes = 0;
  const char *error = nullptr;

  bool authorized() const {
    if (!enabled())
      return false;
    const String supplied = web.header("X-Kamera-Key");
    const size_t length = strlen(password);
    if (supplied.length() != length)
      return false;
    unsigned difference = 0;
    for (size_t i = 0; i < length; ++i)
      difference |= supplied[i] ^ password[i];
    return difference == 0;
  }

  void fail(const char *message) {
    if (Update.isRunning())
      Update.abort();
    error = message;
  }

  void upload() {
    auto &part = web.upload();
    if (rebootScheduled)
      return;
    switch (part.status) {
    case UPLOAD_FILE_START: {
      if (Update.isRunning())
        Update.abort();
      allowed = authorized();
      complete = false;
      received = headerBytes = expected = 0;
      error = nullptr;
      if (!allowed)
        return;
      const String size = web.header("X-Firmware-Size");
      const size_t limit = maximum();
      const char *digits = size.c_str();
      char *end = nullptr;
      const unsigned long length = strtoul(digits, &end, 10);
      if (size.length() > 8 || end == digits || *end || length < sizeof(header) || length > limit) {
        fail("Dosya boyutu OTA bölümüne uygun değil.");
      } else if (part.name != "firmware" || !part.filename.endsWith(".ino.bin")) {
        fail("Arduino IDE'den dışa aktarılan .ino.bin dosyasını seç.");
      } else {
        expected = length;
      }
      break;
    }
    case UPLOAD_FILE_WRITE: {
      if (!allowed || error || !expected)
        return;
      size_t count = part.currentSize;
      if (count > expected - received) {
        fail("Yükleme boyutu uyuşmadı.");
        return;
      }
      received += count;
      uint8_t *data = part.buf;
      if (headerBytes < sizeof(header)) {
        const size_t needed = sizeof(header) - headerBytes;
        const size_t copy = count < needed ? count : needed;
        memcpy(header + headerBytes, data, copy);
        headerBytes += copy;
        data += copy;
        count -= copy;
        if (headerBytes < sizeof(header))
          return;

        // ESP32 imza baytı, ESP32 çip kimliği ve uygulama tanımlayıcısı.
        if (header[0] != 0xE9 || header[12] != 0 || header[13] != 0 || header[32] != 0x32 ||
            header[33] != 0x54 || header[34] != 0xCD || header[35] != 0xAB) {
          fail("Dosya AI Thinker ESP32-CAM uygulama görüntüsü değil.");
          return;
        }
        if (!Update.begin(expected, U_FLASH) || Update.write(header, sizeof(header)) != sizeof(header)) {
          fail("OTA alanına yazma başlatılamadı.");
          return;
        }
      }
      if (count && Update.write(data, count) != count)
        fail("Flash belleğe yazma kesildi.");
      break;
    }
    case UPLOAD_FILE_END:
      if (allowed && !error) {
        complete = received == expected && Update.isRunning();
        if (!complete)
          fail("Dosya eksik geldi. Mevcut yazılım korunuyor.");
      }
      break;
    case UPLOAD_FILE_ABORTED:
      fail("Yükleme bağlantısı kesildi.");
      allowed = false;
      complete = false;
      break;
    }
  }

  void finish() {
    if (rebootScheduled) {
      web.send(409, "text/plain; charset=utf-8", "Kamera yeniden başlatılacak.");
      return;
    }
    if (!allowed || !authorized()) {
      if (Update.isRunning())
        Update.abort();
      web.send(401, "text/plain; charset=utf-8", "Güncelleme parolası yanlış veya OTA kapalı.");
      return;
    }
    if (!complete || error || !Update.end()) {
      fail(error ? error : "Yazılım doğrulanamadı. Mevcut yazılım korunuyor.");
      web.send(400, "text/plain; charset=utf-8", error);
      allowed = complete = false;
      return;
    }
    allowed = complete = false;
    web.send(200, "text/plain; charset=utf-8", "Güncelleme yazıldı. Kamera yeniden başlıyor.");
    rebootAt = millis() + 700;
    rebootScheduled = true;
  }

public:
  KameraOTA(WebServer &server, const char *key) : web(server), password(key) {}

  size_t maximum() const {
    const esp_partition_t *running = esp_ota_get_running_partition();
    const esp_partition_t *next = esp_ota_get_next_update_partition(nullptr);
    if (!running || !next || next->address == running->address ||
        !esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, nullptr))
      return 0;
    return next->size;
  }

  bool enabled() const { return strlen(password) >= 12 && maximum() > 0; }
  bool restarting() const { return rebootScheduled; }

  void registerRoute() {
    static const char *headers[] = {"X-Kamera-Key", "X-Firmware-Size", "X-Mobil"};
    web.collectHeaders(headers, 3);
    web.on("/api/update", HTTP_POST, [this]() { finish(); }, [this]() { upload(); });
  }

  void tick() {
    if (rebootScheduled && int32_t(millis() - rebootAt) >= 0)
      ESP.restart();
  }
};
