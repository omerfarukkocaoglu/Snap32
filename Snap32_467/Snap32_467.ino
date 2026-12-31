/* Snap32 4.6.7 | AI Thinker ESP32-CAM + PSRAM | Arduino-ESP32 2.0.17
   Standalone sketch. All UI and QR generation are on board.
   LCD ST7789 SCK=3 MOSI=1 DC=12; shutter=13; flash=4; SD_MMC 1-bit.
   Tap: capture / dismiss QR. Hold 1s: menu. Hold 4s: toggle AP.
   In menu: tap next, double tap select, hold 0.75s back. AP page http://192.168.4.1
   OTA requires an existing dual-slot layout. Preserve the original partition map.
   https://github.com/omerfarukkocaoglu/Snap32
*/

// ---- KameraOTA ----
#include <Arduino.h>
#include <FS.h>
#include <SD_MMC.h>
#include <esp_camera.h>
#include <Update.h>
#include <WebServer.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <mbedtls/sha256.h>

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

// ---- Piksel ----
const uint8_t glyph[][14]={
{0,0,0,0,0,0,0,0,0,0,0,0,0,0},
{0,0,24,24,24,24,24,8,0,24,24,0,0,0},
{0,0,54,54,54,0,0,0,0,0,0,0,0,0},
{0,0,0,104,44,126,52,54,127,30,26,0,0,0},
{0,0,8,60,46,14,60,56,106,58,60,8,8,0},
{0,0,6,15,15,102,28,114,88,88,112,0,0,0},
{0,0,28,38,6,14,94,123,115,119,126,0,0,0},
{0,0,24,24,24,0,0,0,0,0,0,0,0,0},
{0,16,24,24,12,12,12,12,12,24,24,16,0,0},
{0,12,12,24,24,24,24,24,24,24,12,12,0,0},
{0,0,8,42,62,62,42,8,0,0,0,0,0,0},
{0,0,0,0,8,8,8,127,8,8,8,0,0,0},
{0,0,0,0,0,0,0,0,0,24,24,12,12,0},
{0,0,0,0,0,0,60,60,0,0,0,0,0,0},
{0,0,0,0,0,0,0,0,0,28,28,0,0,0},
{0,0,96,48,48,24,24,8,12,4,6,2,0,0},
{0,0,28,54,54,102,126,102,54,54,28,0,0,0},
{0,0,30,24,24,24,24,24,24,24,126,0,0,0},
{0,0,30,50,48,48,56,24,12,6,63,0,0,0},
{0,0,28,50,48,48,28,48,96,50,62,0,0,0},
{0,0,56,56,60,52,54,51,127,48,48,0,0,0},
{0,0,62,6,6,30,48,112,48,50,30,0,0,0},
{0,0,60,38,6,62,54,102,102,54,60,0,0,0},
{0,0,126,48,48,56,24,24,28,12,12,0,0,0},
{0,0,28,54,38,54,60,54,102,54,60,0,0,0},
{0,0,28,54,54,118,118,126,48,50,28,0,0,0},
{0,0,0,0,0,28,28,0,0,28,28,0,0,0},
{0,0,0,0,0,28,28,0,0,28,28,12,12,0},
{0,0,0,0,96,124,15,15,124,96,0,0,0,0},
{0,0,0,0,0,0,127,0,127,0,0,0,0,0},
{0,0,0,0,3,30,120,120,30,3,0,0,0,0},
{0,0,60,50,48,24,24,12,0,12,12,0,0,0},
{0,0,0,60,102,123,111,109,109,111,123,102,124,0},
{0,0,28,28,60,54,54,62,102,99,99,0,0,0},
{0,0,62,54,102,54,62,118,102,102,62,0,0,0},
{0,0,60,46,6,6,6,6,6,14,60,0,0,0},
{0,0,30,54,102,102,102,102,102,54,30,0,0,0},
{0,0,126,6,6,6,62,6,6,6,126,0,0,0},
{0,0,126,6,6,6,62,6,6,6,6,0,0,0},
{0,0,60,46,6,6,6,118,102,110,124,0,0,0},
{0,0,102,102,102,102,126,102,102,102,102,0,0,0},
{0,0,62,24,24,24,24,24,24,24,62,0,0,0},
{0,0,60,48,48,48,48,48,48,50,30,0,0,0},
{0,0,102,54,30,30,30,62,54,118,102,0,0,0},
{0,0,6,6,6,6,6,6,6,6,126,0,0,0},
{0,0,119,119,119,127,127,123,99,99,99,0,0,0},
{0,0,102,102,110,110,106,122,114,114,114,0,0,0},
{0,0,28,54,102,103,103,103,102,54,28,0,0,0},
{0,0,62,118,102,118,62,6,6,6,6,0,0,0},
{0,0,28,54,102,103,103,103,102,54,60,48,0,0},
{0,0,62,54,118,54,62,54,54,102,102,0,0,0},
{0,0,60,38,6,14,62,120,112,50,62,0,0,0},
{0,0,127,24,24,24,24,24,24,24,24,0,0,0},
{0,0,103,103,103,103,103,103,102,54,62,0,0,0},
{0,0,99,103,54,54,54,54,60,28,28,0,0,0},
{0,0,99,99,123,127,127,127,118,118,54,0,0,0},
{0,0,99,54,62,28,28,28,62,54,99,0,0,0},
{0,0,99,118,54,60,28,24,24,24,24,0,0,0},
{0,0,126,112,48,56,28,12,14,6,127,0,0,0},
{0,60,12,12,12,12,12,12,12,12,12,60,0,0},
{0,0,2,6,4,12,8,24,24,48,48,96,0,0},
{0,28,24,24,24,24,24,24,24,24,24,28,0,0},
{0,0,28,62,102,0,0,0,0,0,0,0,0,0},
{0,0,0,0,0,0,0,0,0,0,0,0,0,127},
{0,6,8,0,0,0,0,0,0,0,0,0,0,0},
{0,0,0,0,62,48,96,126,103,119,126,0,0,0},
{0,6,6,6,62,118,102,102,102,118,62,0,0,0},
{0,0,0,0,60,46,6,6,6,46,60,0,0,0},
{0,112,112,112,126,118,119,115,119,118,126,0,0,0},
{0,0,0,0,60,54,102,127,6,102,60,0,0,0},
{0,120,24,28,126,28,28,28,28,28,28,0,0,0},
{0,0,0,0,124,118,118,119,118,118,126,112,50,60},
{0,6,6,6,62,54,54,54,54,54,54,0,0,0},
{0,24,24,0,30,24,24,24,24,24,126,0,0,0},
{0,24,24,0,30,24,24,24,24,24,24,24,24,14},
{0,6,6,6,118,62,30,30,54,54,102,0,0,0},
{0,15,12,12,12,12,12,12,12,12,120,0,0,0},
{0,0,0,0,63,123,107,107,107,107,107,0,0,0},
{0,0,0,0,62,54,54,54,54,54,54,0,0,0},
{0,0,0,0,28,54,102,103,102,54,28,0,0,0},
{0,0,0,0,62,118,102,102,102,118,62,6,6,6},
{0,0,0,0,126,118,119,115,119,118,126,112,112,112},
{0,0,0,0,124,76,12,12,12,12,12,0,0,0},
{0,0,0,0,28,38,14,62,48,50,60,0,0,0},
{0,0,12,12,63,12,12,12,12,12,56,0,0,0},
{0,0,0,0,54,54,54,54,54,54,62,0,0,0},
{0,0,0,0,103,54,54,54,60,28,28,0,0,0},
{0,0,0,0,67,99,123,127,126,54,54,0,0,0},
{0,0,0,0,118,62,28,28,28,54,119,0,0,0},
{0,0,0,0,103,118,54,62,60,28,24,28,12,14},
{0,0,0,0,126,48,56,28,12,6,126,0,0,0},
{0,56,24,24,24,12,14,12,24,24,24,56,0,0},
{0,8,8,8,8,8,8,8,8,8,8,8,8,0},
{0,14,12,24,24,24,56,24,24,24,12,14,0,0},
{0,0,0,0,0,0,0,78,57,0,0,0,0,0}};

// ---- Donanim ----
#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <driver/ledc.h>
#include <esp_camera.h>
#include <esp_heap_caps.h>
#include <esp_system.h>


#include <SPI.h>
#include <driver/rtc_io.h>
#include <esp_log.h>
#include <img_converters.h>
#include <sys/time.h>

constexpr uint8_t SHUTTER_PIN = 13;
constexpr uint8_t FLASH_LED_PIN = 4;
// Kamera saatinin kullandığı timer 0'dan ayrı bir PWM zamanlayıcısı.
constexpr ledc_mode_t FLASH_MODE = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t FLASH_TIMER = LEDC_TIMER_1;
constexpr ledc_channel_t FLASH_CHANNEL = LEDC_CHANNEL_4;
constexpr uint32_t FLASH_DUTY = 64; // 8 bit PWM, yaklaşık %25

WebServer server(80);
sensor_t *camera = nullptr;
bool hasPsram = false, flashReady = false;
void initFlashLed() {
  pinMode(FLASH_LED_PIN, OUTPUT);
  digitalWrite(FLASH_LED_PIN, LOW);

  ledc_timer_config_t timer = {};
  timer.speed_mode = FLASH_MODE;
  timer.duty_resolution = LEDC_TIMER_8_BIT;
  timer.timer_num = FLASH_TIMER;
  timer.freq_hz = 10000;
  timer.clk_cfg = LEDC_AUTO_CLK;
  if (ledc_timer_config(&timer) != ESP_OK) {
    return;
  }

  ledc_channel_config_t channel = {};
  channel.gpio_num = FLASH_LED_PIN;
  channel.speed_mode = FLASH_MODE;
  channel.channel = FLASH_CHANNEL;
  channel.intr_type = LEDC_INTR_DISABLE;
  channel.timer_sel = FLASH_TIMER;
  flashReady = ledc_channel_config(&channel) == ESP_OK;
}

void setFlash(bool enabled) {
  if (!flashReady)
    return;
  ledc_set_duty(FLASH_MODE, FLASH_CHANNEL, enabled ? FLASH_DUTY : 0);
  ledc_update_duty(FLASH_MODE, FLASH_CHANNEL);
}

void initCamera(framesize_t top) {
  hasPsram = psramFound();
  camera_config_t config = {};
  config.pin_pwdn = 32;
  config.pin_reset = -1;
  config.pin_xclk = 0;
  config.pin_sccb_sda = 26;
  config.pin_sccb_scl = 27;
  config.pin_d0 = 5;
  config.pin_d1 = 18;
  config.pin_d2 = 19;
  config.pin_d3 = 21;
  config.pin_d4 = 36;
  config.pin_d5 = 39;
  config.pin_d6 = 34;
  config.pin_d7 = 35;
  config.pin_vsync = 25;
  config.pin_href = 23;
  config.pin_pclk = 22;
  config.xclk_freq_hz = 20000000;
  config.ledc_timer = LEDC_TIMER_0;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = hasPsram ? top : FRAMESIZE_QVGA;
  config.fb_location = hasPsram ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  config.fb_count = 1;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  config.jpeg_quality = 12;

  const esp_err_t result = esp_camera_init(&config);
  if (result != ESP_OK) {
    esp_camera_deinit();
    return;
  }
  camera = esp_camera_sensor_get();
  if (camera) {
    camera->set_framesize(camera, hasPsram ? FRAMESIZE_VGA : FRAMESIZE_QVGA);
    if (camera->id.PID == OV3660_PID) {
      camera->set_vflip(camera, 1);
    }
  }
}

// ---- Ekran ----
constexpr uint16_t WHITE = 0xffff, BLACK = 0, GOLD = 0xfe07, GREEN = 0x4f94, DARK = 0x10e4, RED = 0xfa88,
                   GREY = 0xad76;
uint16_t *lcd = nullptr;
#include "soc/gpio_struct.h"
// Write-only ST7789, software SPI, idle high. No MISO or CS on this board.
inline void displayByte(uint8_t data) {
  for(uint8_t mask=128;mask;mask>>=1) {
    GPIO.out_w1tc = 1u << 3;
    if(data & mask) GPIO.out_w1ts = 1u << 1;
    else GPIO.out_w1tc = 1u << 1;
    GPIO.out_w1ts = 1u << 3;
  }
}
inline void displayWord(uint16_t value) {
  displayByte(value >> 8);
  displayByte(value & 255);
}
bool lcdOn = false;
void cmd(uint8_t c) {
  digitalWrite(12, LOW);
  displayByte(c);
  digitalWrite(12, HIGH);
}
void screenPower(bool on) {
  if (!lcd || on == lcdOn)
    return;
  if (on) {
    cmd(0x11);
    delay(125);
    cmd(0x29);
  } else {
    cmd(0x28);
    cmd(0x10);
    delay(8);
  }
  lcdOn = on;
}
// BC547 power-on reset. Keep GPIO3 high before any SD/shutter wait.
// A warm reboot does not retrigger the external RC. Never reconfigure SCL
// during web alignment: the first rising edge must be intentional.
void parkLCDClock(){
 GPIO.out_w1ts = 1u << 3;
 pinMode(3, OUTPUT);
 digitalWrite(3,HIGH);
}
bool scanActive=false,scanTap=false;
uint32_t scanNext=0;
uint8_t scanStep=0;
void lcdWait(uint32_t ms){
 if(!scanActive){delay(ms);return;}
 uint32_t t=millis(),downAt=t;
 bool low=false;
 while(millis()-t<ms){
  if(!digitalRead(13)){
    if(!low){downAt=millis();low=true;}
    if(millis()-downAt>=25)scanTap=true;
  }else low=false;
  delay(2);
 }
}
void initLCD() {
  lcdOn=false;
  if(!lcd) lcd = (uint16_t *)ps_calloc(240 * 240, 2);
  if (!lcd)
    return;
  pinMode(12, OUTPUT);
  digitalWrite(3, HIGH);
  pinMode(1, OUTPUT);
  digitalWrite(12,HIGH);
  digitalWrite(1,LOW);
  lcdWait(220);
  for(int i=0;i<12;i++)cmd(0);
  lcdWait(10);
  cmd(1);
  lcdWait(150);
  cmd(0x11);
  lcdWait(125);
  cmd(0x3a);
  displayByte(0x55);
  cmd(0x36);
  displayByte(0);
  cmd(0x21);
  cmd(0x13);
  cmd(0x29);
  lcdWait(40);
  lcdOn = true;
}
void push() {
  constexpr int first=0,end=240;
  if (!lcdOn)
    return;
  for (int i = 0; i < 2; i++) {
    cmd(0x2a + i);
    displayWord(i?first:0);
    displayWord(i?end-1:239);
  }
  cmd(0x2c);
  for(int i=240*first;i<240*end;i++) displayWord(lcd[i]);
}
void rect(int x, int y, int w, int h, uint16_t color) {
  if (!lcd)
    return;
  for (int j = max(y, 0); j < min(240, y + h); j++)
    for (int i = max(x, 0); i < min(240, x + w); i++)
      lcd[j * 240 + i] = color;
}
void label(int x, int y, String str, uint16_t color = WHITE, int scale = 1, uint16_t *dst = nullptr,
           int w = 240, int h = 240) {
  if (!dst)
    dst = lcd;
  if (!dst)
    return;
  for (size_t k = 0; k < str.length(); k++, x += 8 * scale) {
    uint8_t c = str[k];
    if (c < 32 || c > 126)
      continue;
    for (int a = 0; a < 14 * scale; a++)
      for (int b = 0; b < 8 * scale; b++)
        if ((glyph[c - 32][a / scale] >> (b / scale)) & 1)
          if (x + b >= 0 && x + b < w && y + a >= 0 && y + a < h)
            dst[(y + a) * w + x + b] = color;
  }
}
void showQR(const uint8_t m[37][37], String title) {
  const int N=37;
  int s = 210 / N, left = (240 - N * s) / 2;
  rect(0, 0, 240, 240, WHITE);
  for (int j = 0; j < N; j++)
    for (int i = 0; i < N; i++)
      if (m[j][i])
        rect(left + i * s, 3 + j * s, s, s, BLACK);
  label((240 - 8 * title.length()) / 2, 218, title, BLACK);
  push();
}
uint16_t *previewScratch=nullptr;
struct Raster {
  const uint8_t *src = nullptr;
  size_t bytes = 0;
  uint16_t *p = nullptr;
  int w = 0, h = 0;
  bool bad = false;
  ~Raster() { if(p!=previewScratch)free(p); }
  static size_t read(void *a, size_t off, uint8_t *b, size_t n) {
    Raster &r = *(Raster *)a;
    if (off >= r.bytes)
      return 0;
    n = min(n, r.bytes - off);
    if (b)
      memcpy(b, r.src + off, n);
    return n;
  }
  static bool write(void *a, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t *b) {
    Raster &r = *(Raster *)a;
    if (!b) {
      if (x || y)
        return true;
      r.w = w;
      r.h = h;
      if (!w || !h || w > 800 || h > 600 || r.p)
        return !(r.bad = true);
      r.p = previewScratch && w*h<=160*120 ? previewScratch : (uint16_t *)ps_malloc(w * h * 2);
      return r.p != nullptr;
    }
    if (!r.p || x + w > r.w || y + h > r.h)
      return !(r.bad = true);
    for (int j = y; j < y + h; j++)
      for (int i = x; i < x + w; i++, b += 3)
        r.p[j * r.w + i] = ((b[0] & 248) << 8) | ((b[1] & 252) << 3) | (b[2] >> 3);
    return true;
  }
  bool decode(const uint8_t *data, size_t len, jpg_scale_t scale) {
    src = data;
    bytes = len;
    return esp_jpg_decode(len, scale, read, write, this) == ESP_OK && !bad && p;
  }
  void display(int zoom = 100, bool grid = false) {
    if (!lcd || !p)
      return;
    int cw = w * 100 / zoom, ch = h * 100 / zoom;
    int dw = min(240, 180 * w / h), dh = min(180, 240 * h / w);
    rect(0, 0, 240, 240, BLACK);
    for (int j = 0; j < dh; j++) {
      const uint16_t *line = p + ((h - ch) / 2 + j * ch / dh) * w + (w - cw) / 2;
      for (int i = 0; i < dw; i++)
        lcd[(j + (240 - dh) / 2) * 240 + (240 - dw) / 2 + i] = line[i * cw / dw];
    }
    if (grid)
      for (int i = 1; i < 3; i++) {
        rect(i * 80, 30, 1, 180, GREY);
        rect(0, 30 + 60 * i, 240, 1, GREY);
      }
  }
};

// ---- Durum ----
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

// ---- Kayit ----
// Sidecar for exactly one in-flight JPEG per folder. No user files are overwritten on recovery.
struct Staged {
struct Mark {
  uint32_t tag, id, bytes, stamp, sum, crc;
  bool valid() const {
    return tag == 0x4134504au && id && id <= 9999999 && bytes >= 4 && bytes <= 4194304 &&
           crc == mkCrc(this, offsetof(Mark, crc));
  }
};
static inline bool readMark(const char *name, Mark &m) {
  if (!SD_MMC.exists(name))
    return false;
  File f = SD_MMC.open(name, FILE_READ);
  return f && f.size() == sizeof(m) && f.read((uint8_t *)&m, sizeof(m)) == sizeof(m) && m.valid();
}
static inline bool header(const char *name, uint32_t id, const uint8_t *p, size_t n, uint32_t ts) {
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
static inline bool check(const char *path, const Mark *expected = nullptr) {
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
static inline uint8_t isolate(const char *path) {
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
static inline uint8_t restore(const char *tmp, const char *dest, const Mark *m) {
  if (!SD_MMC.exists(tmp))
    return 0;
  if (!m || !m->valid() || SD_MMC.exists(dest) || !check(tmp, m))
    return isolate(tmp);
  return SD_MMC.rename(tmp, dest) ? 1 : 3;
}
static inline bool publish(const char *tmp, const char *dest, const char *mark, uint32_t id, const uint8_t *p,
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
};

// ---- KameraDepo ----
#include <FS.h>
#include <SD_MMC.h>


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

// ---- JoinQR ----
#include <stdint.h>
#include <string.h>
// Version 3-L, single RS block, byte mode, mask 0. Four modules of quiet zone.
struct JoinQR {
 uint8_t m[37][37]={},reserved[29][29]={},cw[70]={};
 int bit=0;
 void set(int x,int y,int v){
   if(x<0||x>=29||y<0||y>=29)return;
   reserved[y][x]=1;m[y+4][x+4]=v;
 }
 void add(int n,int v){while(n--){cw[bit/8]|=((v>>n)&1)<<(7-bit%8);bit++;}}
 static int mul(int a,int b){
   int r=0;while(b){if(b&1)r^=a;b>>=1;a<<=1;if(a&256)a^=285;}return r;
 }
 void box(int x,int y,int r){
   for(int i=-r;i<=r;i++)for(int j=-r;j<=r;j++){
     int a=i<0?-i:i,b=j<0?-j:j,d=a>b?a:b;
     set(x+i,y+j,r==4?(d!=4&&d!=2):d!=1);
   }
 }
 bool encode(const char *s){
   int n=strlen(s);if(n>53)return false;
   add(4,4);add(8,n);for(int i=0;i<n;i++)add(8,(uint8_t)s[i]);add(4,0);
   for(int i=0;bit<440;i++)add(8,i%2?17:236);
   int gen[16]={1},root=1;
   for(int i=1;i<=15;i++){for(int j=i;j;j--)gen[j]^=mul(gen[j-1],root);root=mul(root,2);}
   for(int i=0;i<55;i++){
     int f=cw[i]^cw[55];
     for(int j=0;j<15;j++)cw[55+j]=(j==14?0:cw[56+j])^mul(f,gen[j+1]);
   }
   for(int i=0;i<29;i++){set(6,i,!(i%2));set(i,6,!(i%2));}
   box(3,3,4);box(25,3,4);box(3,25,4);box(22,22,2);
   for(int i=0;i<15;i++){
     int v=(0x77c4>>i)&1;
     if(i<8){set(8,i<6?i:i+1,v);set(28-i,8,v);}
     else {set(i==8?7:14-i,8,v);set(8,14+i,v);}
   }
   set(8,21,1);int k=0;bool up=true;
   for(int col=28;col>0;col-=2){
     if(col==6)col--;
     for(int i=0;i<29;i++)for(int j=0;j<2;j++){
       int x=col-j,y=up?28-i:i;
       if(!reserved[y][x]){
         int v=k<560?(cw[k/8]>>(7-k%8))&1:0;
         set(x,y,v^((x+y)%2==0));k++;
       }
     }
     up=!up;
   }
   return k==567;
 }
};

// ---- Web ----
const char WEB[] PROGMEM=R"SNAP(<!DOCTYPE html><html lang="tr"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Snap32 · 4.6.7</title>
<style>
*{box-sizing:border-box}body{margin:auto;padding:16px;max-width:840px;background:#f5f4ee;color:#152829;font:15px/1.5 system-ui}header,nav{display:flex;gap:8px;flex-wrap:wrap;align-items:center}header{justify-content:space-between}h1,h2{letter-spacing:-.05em;margin:6px 0}h1 i{color:#00816a}small{color:#476461}button,input,select,a{font:inherit;border:1px solid #cccfc9;border-radius:12px;background:white;color:inherit;padding:10px;max-width:100%;cursor:pointer;text-decoration:none}button:disabled{opacity:.45}.main{background:#104c42;color:white;border-color:transparent}#album{display:grid;grid-template-columns:repeat(4,1fr);gap:7px;margin:12px 0}#album button{position:relative;overflow:hidden;padding:0;border:0;aspect-ratio:1;background:#dae1dc}img{width:100%;height:100%;object-fit:cover;display:block}b{position:absolute;bottom:4px;left:4px;color:white;background:#132421c9;padding:2px 5px;border-radius:5px;font-size:12px}button[aria-pressed=true]{outline:3px solid #00816a}button[aria-pressed=true] b{background:#007463}canvas{display:block;max-width:100%;max-height:58vh;margin:12px auto;box-shadow:0 8px 24px #142b2915}section,details{padding:16px;background:#fff;border-radius:20px;margin:16px 0}p{margin:9px 0}summary{cursor:pointer;font-weight:bold}#msg{color:#933a20}select,input{min-width:0}nav>*{flex:auto;text-align:center}label{display:block;margin:10px 0}#edit{scroll-margin-top:12px}footer{font-size:13px;color:#526564}
#controls{background:#113c36;color:white}#controls small{color:#b8e5d7}#fields{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:10px;margin:14px 0}#fields label{margin:0;font-size:13px;color:#c7e5dc}#fields select{margin-top:4px;display:block;width:100%;font-size:16px}#controls button{font-size:14px}#controls summary{font-size:18px}#controls p{font-size:14px}
</style>
<header><h1>Snap<i>32</i></h1><small id="state">4.6.7 • Yerel bağlantı</small></header>
<details id="controls" open><summary>Kamera ayarları</summary>
<small>Değişiklikler anında uygulanır. Hatırla işaretli ayarlar güç kesilince korunur.</small><div id="fields"></div>
<nav><button id="syncCfg">Ayarları oku</button><button data-action="live">Vizöre dön</button><button data-action="auto">Otomatik hizala</button></nav>
<p id="cfgMsg" role="status"></p><details style="background:#204d45;padding:10px"><summary>Ekran ve bağlantı</summary>
<p>Seçilen bilgi kameranın ekranında görünür.</p>
<nav><button data-action="last">Son kare</button><button data-action="qr">Wi-Fi QR</button><button data-action="keys">Şifreleri LCD’de göster</button><button data-action="off">Wi-Fi kapat</button></nav></details></details>
<details id="panel"><summary>LCD kurtarma · 4.6.7</summary>
<p>Önce ekranı yeniden başlat. Kırmızı, yeşil ve mavi sütunları görürsen Vizöre dön. Görüntü yoksa hizalamayı birer adım değiştir. En fazla 7 kez dene.</p>
<nav><button data-action="reset">LCD’yi yeniden başlat</button><button data-action="shift">Hizala +1</button><button data-action="live">Vizöre dön</button></nav>
<p id="panelResult" role="status"></p></details>
<nav><button id="refresh">↻ Yenile</button><button id="shoot" class="main">● Fotoğraf çek</button></nav>
<p id="msg" role="status"></p>
<h2>Galeri</h2>
<small id="hint">En fazla dört kare seç. Seçim sırası kolaj sırasıdır.</small>
<div id="album"></div>
<nav><button id="prev">← Yeni</button><button id="next">Eski →</button><button id="clear">Seçimi kaldır</button></nav>
<section id="edit" hidden>
<header><h2 id="title">Stüdyo</h2><a id="original">Orijinal ↓</a></header>
<canvas id="pic"></canvas>
<nav><select id="filter" aria-label="Filtre"><option value="none">Orijinal renk</option><option value="gray">Siyah beyaz</option><option value="warm">Gün batımı</option><option value="cold">Serin</option><option value="sepia">Sepya</option><option value="film">Film</option><option value="pop">Canlı</option></select>
<select id="layout" aria-label="Düzen"><option value="grid">Izgara</option><option value="strip">Fotoğraf şeridi</option><option value="row">Yan yana</option></select>
<button id="turn">90° ↻</button></nav>
<label><input type="checkbox" id="stamp"> Tarih ekle <input type="date" id="date"></label>
<small>Tarihi sen seçersin. İlk değer telefonun bugünkü tarihidir.</small>
<label><input type="checkbox" id="border"> Beyaz çerçeve</label>
<nav><button id="save" class="main">JPEG kopyasını indir ↓</button><button id="reset">Sıfırla</button></nav>
</section>
<details><summary>Telefondaki fotoğrafları düzenle</summary><p>1–4 JPEG veya PNG seç. Dosyalar telefonda kalır.</p><input id="local" type="file" multiple accept="image/jpeg,image/png"></details>
<details><summary>Yazılım güncellemesi · OTA</summary>
<p>Kamerada Menü → Wi-Fi / OTA anahtarı. Yalnızca uyumlu .ino.bin kullan. Yüklerken gücü kesme.</p>
<input id="key" type="password" placeholder="OTA anahtarı" autocomplete="off"><input type="file" id="file" accept=".bin"><button id="update">Yükle</button><p id="result"></p></details>
<footer>Snap32 4.6.7 · Düzenlemeler tarayıcıda yapılır. SD karttaki orijinaller korunur. İşin bittiğinde Wi-Fi’yi kapat.</footer>
<script>
const $=id=>document.getElementById(id),say=t=>$('msg').textContent=t;
let picks=[],pages=[0],more=0,generation=0,rotation=0,busy=false;
const wait=ms=>new Promise(r=>setTimeout(r,ms));
let now=new Date();$('date').value=new Date(now-now.getTimezoneOffset()*60000).toISOString().slice(0,10);
function sync(){
 document.querySelectorAll('#album button').forEach(b=>{
 let i=picks.findIndex(x=>x.src===b.dataset.src);b.setAttribute('aria-pressed',i>=0);b.lastChild.textContent=i>=0?'✓ '+(i+1):b.dataset.name});
 $('edit').hidden=!picks.length;
 if(!picks.length)return;
 $('title').textContent=picks.length===1?'Stüdyo':'Kolaj · '+picks.length;
 $('layout').disabled=picks.length<2;
 $('original').href=picks[0].src;$('original').download='Snap32-'+picks[0].name+'.jpg';$('original').hidden=picks.length>1||picks[0].src.startsWith('blob:');draw()
}
function clearAll(){for(let p of picks)if(p.src.startsWith('blob:'))URL.revokeObjectURL(p.src);picks=[];rotation=0;sync()}
function toggle(p){
 const i=picks.findIndex(x=>x.src===p.src);
 if(i>=0)picks.splice(i,1);else if(picks.length<4)picks.push(p);else return say('Kolaj için en fazla 4 kare seçebilirsin.');
 say('');sync()
}
async function gallery(){
 const g=++generation;$('album').replaceChildren();$('next').disabled=true;$('prev').disabled=pages.length===1;say('Galeri okunuyor…');
 try{
 let res=await fetch('/gallery?before='+pages.at(-1));if(!res.ok)throw 0;
 let d=await res.json();if(g!==generation)return;
 $('state').textContent=d.size+' · '+(d.sd?'microSD':'RAM');
 let ids=d.ids.slice();more=d.more?ids.at(-1):0;$('next').disabled=!more;
 if(!d.id&&d.last&&pages.length===1)ids.unshift(0);
 say(ids.length?'':d.sd?'Henüz fotoğraf yok.':'SD kart yok. Son kare geçici bellekte tutulur.');
 for(let id of ids){
  if(g!==generation)return;
  let src='/photo?id='+id,name=id?'#'+id:'RAM',img=new Image(),b=document.createElement('button');
  b.disabled=true;b.dataset.src=src;b.dataset.name=name;b.append(img,document.createElement('b'));b.lastChild.textContent=name;img.alt=name;$('album').append(b);
  img.src=src;try{await img.decode()}catch{b.lastChild.textContent='Hata';continue}
  b.disabled=false;b.onclick=()=>toggle({img,src,name});
  let i=picks.findIndex(p=>p.src===src);b.setAttribute('aria-pressed',i>=0);if(i>=0)b.lastChild.textContent='✓ '+(i+1);
 }
 }catch{if(g===generation)say('Kameraya erişilemedi. Snap32 ağına bağlanıp Yenile’ye dokun.')}
}
function draw(){
 if(!picks.length)return;
 const c=$('pic'),n=picks.length,v=$('layout').value,cols=v==='row'?n:v==='strip'?1:Math.min(n,2),rows=Math.ceil(n/cols);
 const a=picks[0].img,w=n===1?a.naturalWidth:(cols>2||rows>2?720:960),h=n===1?a.naturalHeight:w*.75,g=n>1?14:0,pad=$('border').checked?Math.round(w*.045):g;
 let W=cols*w+(cols-1)*g+2*pad,H=rows*h+(rows-1)*g+2*pad;
 const scale=Math.min(1,3600/Math.max(W,H));c.width=(rotation%2?H:W)*scale;c.height=(rotation%2?W:H)*scale;
 let ctx=c.getContext('2d');ctx.fillStyle='white';ctx.fillRect(0,0,c.width,c.height);
 ctx.save();ctx.translate(c.width/2,c.height/2);ctx.scale(scale,scale);ctx.rotate(rotation*Math.PI/2);ctx.translate(-W/2,-H/2);
 picks.forEach(({img},i)=>{
 let dw=(n===3&&cols===2&&i===2)?2*w+g:w;
 let r=Math.min(dw/img.naturalWidth,h/img.naturalHeight),x=pad+i%cols*(w+g),y=pad+Math.floor(i/cols)*(h+g);
 let iw=img.naturalWidth*r,ih=img.naturalHeight*r;ctx.drawImage(img,x+(dw-iw)/2,y+(h-ih)/2,iw,ih)
 });ctx.restore();
 let f=$('filter').value;
 if(f!=='none'){
 let z=ctx.getImageData(0,0,c.width,c.height),d=z.data;
 for(let i=0;i<d.length;i+=4){
 let r=d[i],g=d[i+1],b=d[i+2],l=.299*r+.587*g+.114*b;if(l>254.9)continue;
 switch(f){
 case 'gray':d[i]=d[i+1]=d[i+2]=l;break;
 case 'warm':d[i]=r*1.09+6;d[i+2]=b*.86;break;
 case 'cold':d[i]=r*.88;d[i+2]=b*1.09+5;break;
 case 'sepia':d[i]=l*1.16;d[i+1]=l*1.01;d[i+2]=l*.79;break;
 case 'film':d[i]=r*.92+18;d[i+1]=g*.88+16;d[i+2]=b*.8+21;break;
 case 'pop':for(let j=0;j<3;j++)d[i+j]=l+1.35*(d[i+j]-l);break;
 }}ctx.putImageData(z,0,0)}
 if($('stamp').checked&&$('date').value){
 let fs=Math.max(12,Math.round(Math.min(c.width,c.height)/23));ctx.font='bold '+fs+'px monospace';ctx.textAlign='right';ctx.shadowBlur=fs/6;ctx.shadowColor='#000';ctx.fillStyle='#ffac59';ctx.fillText($('date').value.split('-').reverse().join('.'),c.width-fs*.6,c.height-fs*.6)}
}
$('turn').onclick=()=>{rotation=(rotation+1)%4;draw()};
for(let id of ['filter','layout','stamp','date','border'])$(id).onchange=draw;
$('reset').onclick=()=>{rotation=0;$('filter').selectedIndex=$('layout').selectedIndex=0;$('stamp').checked=$('border').checked=false;draw()};
$('save').onclick=()=>$('pic').toBlob(b=>{if(!b)return say('Dışa aktarılamadı.');let a=document.createElement('a');a.href=URL.createObjectURL(b);a.download='Snap32-'+Date.now()+'.jpg';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),30000)},'image/jpeg',.94);
$('clear').onclick=clearAll;
$('local').onchange=async e=>{clearAll();for(let f of [...e.target.files].slice(0,4)){let src=URL.createObjectURL(f),img=new Image();img.src=src;try{await img.decode();toggle({src,img,name:f.name})}catch{URL.revokeObjectURL(src);say('Görsel okunamadı.')}}e.target.value='';if(picks.length)$('edit').scrollIntoView()};
$('next').onclick=()=>{if(more){pages.push(more);gallery()}};
$('prev').onclick=()=>{if(pages.length>1){pages.pop();gallery()}};
$('refresh').onclick=()=>{config();pages=[0];if(picks.some(p=>p.name==='RAM'))clearAll();gallery()};
$('shoot').onclick=async()=>{if(busy)return;busy=true;$('shoot').disabled=true;generation++;say('Çekim bekleniyor…');try{let r=await fetch('/shot',{method:'POST',headers:{'X-Mobil':'46'}});if(!r.ok)throw 0;let sec=Number(await r.text())||0;say(sec?'Zamanlayıcı · '+sec+' sn':'Çekiliyor…');await wait(650+sec*1000);$('refresh').click()}catch{say('Çekim onaylanamadı. Galeriyi yenile.')}finally{busy=false;$('shoot').disabled=false}};
$('update').onclick=async()=>{
 let f=$('file').files[0],out=$('result');
 if(!f||!f.name.endsWith('.ino.bin')||!$('key').value)return out.textContent='Anahtar ve .ino.bin gerekli.';
 if(!confirm('Yazılım yüklensin mi? Kamera yeniden başlayacak.'))return;
 generation++;$('update').disabled=true;out.textContent='Yükleniyor…';
 let body=new FormData();body.append('firmware',f);
 try{let r=await fetch('/api/update',{method:'POST',headers:{'X-Kamera-Key':$('key').value,'X-Firmware-Size':String(f.size)},body});out.textContent=await r.text()}catch{out.textContent='Bağlantı kesildi. Cihazı kontrol et.'}finally{$('update').disabled=false;$('key').value=''}
};
const specs=[['Çözünürlük','640×480','800×600','1024×768','1280×1024','1600×1200'],['Vizör hızı','Sakin','Dengeli','Akıcı'],['Izgara','Kapalı','Açık'],['Flaş','Kapalı','Açık'],['Zamanlayıcı','Kapalı','3 saniye','10 saniye'],['Çekim sonrası','Vizöre dön','Önizleme']];
const keep=[];const fields=specs.map(([name,...list],i)=>{
 const l=document.createElement('label'),el=document.createElement('select');l.textContent=name;
 list.forEach(x=>el.add(new Option(x)));el.onchange=()=>config(i,el.selectedIndex);el.disabled=true;
 const box=document.createElement('div'),row=document.createElement('label'),check=document.createElement('input');
 check.type='checkbox';check.disabled=true;check.onchange=()=>config(i,+check.checked,true);keep.push(check);
 row.append(check,' Hatırla');l.append(el);box.append(l,row);$('fields').append(box);return el
});
let locking=false;
async function config(i,v,flag=false){
 if(locking)return;locking=true;keep.forEach(x=>x.disabled=true);fields.forEach(x=>x.disabled=true);$('syncCfg').disabled=true;
 try{
 const r=await fetch(i==null?'/settings':'/settings?k='+i+'&v='+v+(flag?'&keep=1':''),i==null?{cache:'no-store'}:{method:'POST',headers:{'X-Mobil':'46'}});
 if(!r.ok)throw 0;let d=await r.json();fields.forEach((x,n)=>{x.selectedIndex=d.values[n];x.disabled=false;keep[n].checked=!!(d.mask&(1<<n));keep[n].disabled=false});
 $('state').textContent=specs[0][d.values[0]+1]+' · Snap32';
 $('cfgMsg').textContent=(i==null?'Ayarlar okundu.':'Uygulandı.')+(d.scan?' Renkler gelince deklanşöre bir kez bas.':'')
 }catch{$('cfgMsg').textContent='Ayar doğrulanamadı. Ayarları oku ile tekrar dene.'}
 finally{locking=false;$('syncCfg').disabled=false}
}
$('syncCfg').onclick=()=>config();
for(let btn of document.querySelectorAll('[data-action]'))btn.onclick=async()=>{
 const keys=document.querySelectorAll('[data-action]'),mode=btn.dataset.action;
 if(mode==='off'&&!confirm('Bağlantı kesilecek. Yeniden açmak için vizörde deklanşöre 4 saniye basılı tut.'))return;
 keys.forEach(k=>k.disabled=true);
 try{
 const r=await fetch('/panel?mode='+mode,{method:'POST',headers:{'X-Mobil':'46'}});
 const msg=await r.text();$('cfgMsg').textContent=$('panelResult').textContent=msg;
 }catch{$('cfgMsg').textContent=$('panelResult').textContent='Bağlantı kesildi.'}
 finally{keys.forEach(k=>k.disabled=false)}
};
document.addEventListener('visibilitychange',()=>{if(!document.hidden&&location.protocol!=='file:')config()});
if(location.protocol==='file:'){$('state').textContent='Çevrimdışı stüdyo';for(let id of ['refresh','shoot','prev','next'])$(id).disabled=true;$('panel').hidden=$('controls').hidden=true;$('local').closest('details').open=true;$('key').closest('details').hidden=true;say('Aşağıdan telefondaki fotoğrafları seç.')}else{config();gallery()}
</script></html>
)SNAP";

// ---- Studio ----
namespace studio {
KameraDepo disk;
Preferences prefs;
// KALICI KURAL: Özel sürümde Wi-Fi ve OTA parolalarını ASLA değiştirme.
// Her yeni sürümde sahibinin özel kaynak dosyasındaki iki değeri aynen koru.
// Rastgele parola, NVS, SD, menü veya web üzerinden parola değişimi ekleme.
// Özel dosya ve derlenmiş imaj GitHub'a yüklenmez.
static const volatile char fixedWifi[]="~Wf8R2kX";
static const volatile char fixedOta[]="~OtA59v2KzX8p4LQ";
static_assert(sizeof(fixedWifi)==9 && sizeof(fixedOta)==17,"Credential lengths");
char pass[9]={},key[17]={};
void loadFixed(){
 for(unsigned i=0;i<sizeof(pass);i++)pass[i]=fixedWifi[i];
 for(unsigned i=0;i<sizeof(key);i++)key[i]=fixedOta[i];
}
KameraOTA updater(server,key);
bool wifi=false,grid=false,flash=false,review=true,remote=false;
uint8_t sizeIdx=2,pace=1,timer=0,item=0;
const char* sizes[]={"640x480","800x600","1024x768","1280x1024","1600x1200"};
const framesize_t modes[]={FRAMESIZE_VGA,FRAMESIZE_SVGA,FRAMESIZE_XGA,FRAMESIZE_SXGA,FRAMESIZE_UXGA};
const int waits[]={380,175,85},seconds[]={0,3,10};
const char* rates[]={"Sakin","Dengeli","Akici"};
enum Screen {Live,Menu,QR,Keys,Review,Countdown,Message,PanelTest};
Screen screen=Live;
uint32_t lastDraw=0,deadline=0,lastId=0;
uint8_t* memory=nullptr;
size_t bytes=0;
bool held=false;
void clearPanel(){rect(0,0,240,240,BLACK);}
void notice(String text){
 clearPanel();label(8,95,text,GOLD);push();deadline=millis()+1800;screen=Message;
}

void go(){scanActive=false;scanTap=false;screen=Live;lastDraw=millis()-1000;}
uint8_t remember=39; // size, pace, grid, review: legacy defaults
bool keepMenu=false;
uint8_t optionValue(int n){
 const uint8_t v[]={sizeIdx,pace,uint8_t(grid),uint8_t(flash),timer,uint8_t(review)};
 return v[n];
}
void assignOption(int n,uint8_t v){
 switch(n){
 case 0:sizeIdx=v;break;case 1:pace=v;break;case 2:grid=v;break;
 case 3:flash=v;break;case 4:timer=v;break;case 5:review=v;break;
 }
}
bool storeOptions(){
 uint32_t word=0x67000000UL|remember;
 for(int n=0;n<6;n++)if(remember&(1<<n))word|=uint32_t(optionValue(n))<<(6+3*n);
 return prefs.getUInt("opts67",0)==word||prefs.putUInt("opts67",word)==4;
}
bool changeOption(int n,uint8_t v,bool flag){
 uint8_t prev=optionValue(n),old=remember;
 if(flag){if(v)remember|=1<<n;else remember&=~(1<<n);}
 else assignOption(n,v);
 if(!flag&&!(remember&(1<<n)))return true;
 if(storeOptions())return true;
 remember=old;assignOption(n,prev);return false;
}
void restoreOptions(){
 uint32_t word=prefs.getUInt("opts67",0);
 if((word>>24)!=0x67){
   sizeIdx=prefs.getUChar("size",2);if(sizeIdx>4)sizeIdx=2;
   pace=prefs.getUChar("pace",1);if(pace>2)pace=1;
   grid=prefs.getBool("grid",false);review=prefs.getBool("review",true);
   return;
 }
 remember=word&63;
 const uint8_t defaults[]={2,1,0,0,0,1},limits[]={5,3,2,2,3,2};
 for(int i=0;i<6;i++){
   uint8_t v=(word>>(6+3*i))&7;
   assignOption(i,(remember&(1<<i))&&v<limits[i]?v:defaults[i]);
 }
}
void paintMenu(){
 if(keepMenu){
   screen=Menu;clearPanel();label(6,5,"HATIRLA / CIFT: DEGISTIR",GREEN);
   const char* names[]={"Boyut","Vizor","Izgara","Flas","Sayac","Incele","Geri"};
   for(int j=0;j<7;j++){
     int y=32+25*j;
     if(item==j)rect(2,y,236,22,GREEN);
     label(8,y+3,names[j],item==j?BLACK:WHITE);
     if(j<6)label(157,y+3,(remember&(1<<j))?"EVET":"HAYIR",item==j?BLACK:WHITE);
   }
   label(6,220,"BASILI: GERI",GOLD);push();return;
 }
 screen=Menu;clearPanel();label(5,2,"SNAP32 4.6.7    KISA: ILERI",GREEN);
 String rows[]={String("Boyut   ")+sizes[sizeIdx],String("Vizor   ")+rates[pace],
 String("Wi-Fi   ")+(wifi?"Kapat":"Ac"),"Baglanti QR","Son kare",
 String("Izgara  ")+(grid?"Acik":"Kapali"),String("Flas    ")+(flash?"Acik":"Kapali"),
 String("Sayac   ")+seconds[timer]+" sn",String("Incele  ")+(review?"Acik":"Kapali"),"Wi-Fi / OTA anahtari","Hatirla","Geri"};
 for(int i=0;i<12;i++){
   int y=19+16*i;
   if(item==i)rect(2,y,236,16,GREEN);
   label(8,y+2,rows[i],item==i?BLACK:WHITE);
 }
 label(4,220,"CIFT: SEC    BASILI: GERI",GOLD);push();
}
bool skipQR=false;
void radio(bool on){
 if(on&&!wifi){
   loadFixed();
   if(pass[0]=='~'||key[0]=='~'){notice("Private build required");return;}
   WiFi.mode(WIFI_AP);
   if(!WiFi.softAP("Snap32",pass,6,false,2)){WiFi.mode(WIFI_OFF);notice("Wi-Fi hatasi");return;}
   server.begin();wifi=true;
 }
 if(!on){server.stop();WiFi.softAPdisconnect(true);WiFi.mode(WIFI_OFF);wifi=false;notice("Wi-Fi kapali");return;}
 JoinQR q;
 if(skipQR)return;
 String payload=String("WIFI:T:WPA;S:Snap32;P:")+pass+";;";
 if(q.encode(payload.c_str())){screen=QR;showQR(q.m,"192.168.4.1  BAS: VIZOR");}
 else notice("QR hatasi");
}
bool render(const uint8_t* d,size_t n,bool live,String caption){
 Raster r;
 if(!lcd||!d||!r.decode(d,n,live?JPG_SCALE_2X:JPG_SCALE_4X))return false;
 r.display(100,live&&grid);
 label(4,7,caption,WHITE);
 label(4,216,live?(wifi?"Wi-Fi ON  192.168.4.1":"1sn MENU    4sn Wi-Fi"):"Kisa bas: vizor",GREEN);
 push();
 return true;
}
void showLast(){
 if(!bytes){notice("Fotograf yok");return;}
 if(!render(memory,bytes,false,lastId?String("SD  #")+lastId:"YALNIZ RAM / SD YOK-HATA")){notice("JPEG: Webden kontrol et");return;}
 screen=Review;deadline=millis()+2600;
}
void discard(){
 auto f=esp_camera_fb_get();if(f)esp_camera_fb_return(f);
}
void shoot(){
 
 if(!camera){notice("Kamera hatasi");return;}
 clearPanel();label(56,99,"CEKIM...",GREEN,2);push();
 bool ok=camera->set_framesize(camera,modes[sizeIdx])==0;
 if(ok&&flash)setFlash(true);
 if(ok){delay(flash?160:70);discard();discard();}
 auto frame=ok?esp_camera_fb_get():nullptr;
 setFlash(false);
 uint8_t* copy=nullptr;size_t n=0;
 if(frame){
   n=frame->len;
   if(n>4&&frame->buf[0]==255&&frame->buf[1]==216&&frame->buf[n-2]==255&&frame->buf[n-1]==217){
     copy=(uint8_t*)ps_malloc(n);
     if(copy)memcpy(copy,frame->buf,n);
   }
   esp_camera_fb_return(frame);
 }
 int status=camera->set_framesize(camera,FRAMESIZE_QVGA);
 if(!status)discard();
 if(!copy){notice("Cekim hatasi");return;}
 free(memory);memory=copy;bytes=n;
 lastId=disk.append(memory,n);
 if(review||!lastId)showLast();else go();
 if(status)notice("Vizor hatasi: yeniden ac");
}
void startShot(){
 if(timer){screen=Countdown;deadline=millis()+1000*seconds[timer];lastDraw=millis()-1000;}
 else shoot();
}
void selectItem(){
 if(keepMenu){
   if(item==6){keepMenu=false;item=10;}
   else if(!changeOption(item,!(remember&(1<<item)),true)){notice("Kayit hatasi");return;}
   paintMenu();return;
 }
 const int map[]={0,1,-1,-1,-1,2,3,4,5,-1,-1,-1};
 const int count[]={5,3,2,2,3,2};
 int n=map[item];
 if(n>=0){
   if(!changeOption(n,(optionValue(n)+1)%count[n],false)){notice("Kayit hatasi");return;}
   paintMenu();return;
 }
 switch(item){


 case 2:radio(!wifi);return;
 case 3:radio(true);return;
 case 4:showLast();if(screen==Review)deadline=0;return;




 case 9:
   if(!wifi){notice("Once Wi-Fi ac");return;}
   screen=Keys;clearPanel();label(10,20,"Snap32 / 192.168.4.1",GREEN);
   label(10,60,"Wi-Fi");label(10,80,pass,GOLD,2);
   label(10,131,"OTA");label(10,154,key,GOLD);label(10,216,"Kisa bas: vizor");push();return;
 case 10:keepMenu=true;item=0;break;
 default:go();return;
 }
 paintMenu();
}
bool pendingTap=false;
uint32_t releasedAt=0;
void button(){
 static bool raw=false;
 static uint32_t edge=0,start=0;
 bool input=digitalRead(13)==LOW;
 uint32_t now=millis();
 if(screen!=Menu)pendingTap=false;
 if(pendingTap&&!raw&&!held&&now-releasedAt>340){
   pendingTap=false;item=(item+1)%(keepMenu?7:12);paintMenu();
 }
 if(input!=raw){raw=input;edge=now;}
 if(now-edge<26||raw==held)return;
 held=raw;
 if(held){start=edge;return;}
 uint32_t ms=edge-start;
 if(screen==Menu){
   if(ms>=750){pendingTap=false;if(keepMenu){keepMenu=false;item=10;paintMenu();}else go();}
   else if(pendingTap){pendingTap=false;selectItem();}
   else {pendingTap=true;releasedAt=edge;}
   return;
 }
 if(screen==PanelTest){
   go(); if(ms>=4000)radio(!wifi);return;
 }
 if(screen==QR||screen==Keys||screen==Countdown){go();return;}
 if(ms>=4000){radio(!wifi);return;}
 if(screen!=Live){go();return;}
 if(ms>=750){keepMenu=false;item=0;paintMenu();}
 else startShot();
}
void panelTest(){
 screen=PanelTest;
 rect(0,0,80,240,0xf800);rect(80,0,80,240,0x07e0);rect(160,0,80,240,0x001f);
 rect(0,98,240,45,BLACK);
 label(16,102,scanActive?String("HIZALAMA  ")+String(scanStep+1)+" / 8":String("LCD TEST"),WHITE);
 label(16,123,"TEK BAS: VIZOR",GOLD);push();
}
void shiftLCD(){
 digitalWrite(12,HIGH);digitalWrite(1,LOW);
 digitalWrite(3,LOW);delayMicroseconds(5);digitalWrite(3,HIGH);
}
void testFrame(){
 if(!lcd){go();return;}
 panelTest();scanNext=millis()+2000;
}
void sweepTick(){
 if(!scanActive||screen!=PanelTest||held||!digitalRead(13))return;
 if(scanTap){go();return;}
 if(int32_t(millis()-scanNext)<0)return;
 scanStep=(scanStep+1)%8;
 shiftLCD();initLCD();testFrame();
}
uint32_t offAt=0;
void sendConfig(){
 String j=String("{\"values\":[")+int(sizeIdx)+","+int(pace)+","+int(grid)+","+int(flash)+","+int(timer)+","+int(review)+"],\"scan\":"+int(scanActive)+",\"mask\":"+int(remember)+"}";
 server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",j);
}
void routes(){
 server.on("/settings",HTTP_GET,sendConfig);
 server.on("/settings",HTTP_POST,[]{
  if(server.header("X-Mobil")!="46"||held||screen==Countdown||offAt){server.send(409,"text/plain","Busy");return;}
  String k=server.arg("k"),v=server.arg("v");
  if(k.length()!=1||k[0]<'0'||k[0]>'5'||v.length()!=1||v[0]<'0'||v[0]>'4'){server.send(400,"text/plain","Invalid");return;}
  const int count[]={5,3,2,2,3,2};int n=k[0]-'0',x=v[0]-'0';
  bool flag=server.arg("keep")=="1";
  if(x>=(flag?2:count[n])){server.send(400,"text/plain","Range");return;}
  if(!changeOption(n,x,flag)){server.send(500,"text/plain","NVS");return;}
  if(screen==Menu)paintMenu();
  sendConfig();
 });
 server.on("/",HTTP_GET,[]{server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html; charset=utf-8",WEB);});
 server.on("/gallery",HTTP_GET,[]{
   uint32_t ids[9];size_t n=disk.page(server.arg("before").toInt(),ids,9);
   String j=String("{\"sd\":")+int(disk.ready())+",\"last\":"+int(bytes>0)+",\"id\":"+lastId+",\"size\":\""+sizes[sizeIdx]+"\",\"more\":"+int(n>8)+",\"ids\":[";
   for(size_t i=0;i<n&&i<8;i++){if(i)j+=',';j+=ids[i];}
   server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",j+"]}");
 });
 server.on("/photo",HTTP_GET,[]{
   String id=server.arg("id");server.sendHeader("Cache-Control","no-store");
   if(id=="0"&&bytes){server.send_P(200,"image/jpeg",(const char*)memory,bytes);return;}
   File f=disk.photo(id.toInt());
   if(!f){server.send(404,"text/plain","JPEG yok");return;}
   server.streamFile(f,"image/jpeg");f.close();
 });
 server.on("/shot",HTTP_POST,[]{
   if(server.header("X-Mobil")!="46"||held||screen==Countdown||!camera){server.send(409,"text/plain","Busy");return;}
   go();remote=true;server.send(202,"text/plain",String(seconds[timer]));
 });
 server.on("/panel",HTTP_POST,[]{
   if(server.header("X-Mobil")!="46"||held||screen==Countdown){server.send(409,"text/plain","Busy");return;}
   String mode=server.arg("mode");
   pendingTap=false;
   if(mode=="off"){server.send(200,"text/plain","Wi-Fi kapanıyor.");offAt=millis()+800;return;}
   if(mode=="live"){go();server.send(200,"text/plain","Vizöre dönüldü.");return;}
   if(mode=="qr"||mode=="keys"||mode=="last"){
     go();keepMenu=false;item=mode=="qr"?3:mode=="keys"?9:4;selectItem();
     server.send(200,"text/plain","LCD komutu gönderildi.");return;
   }
   if(mode!="reset"&&mode!="shift"&&mode!="auto"){server.send(400,"text/plain","Invalid");return;}
   scanActive=mode=="auto";scanStep=0;scanTap=false;
   if(mode=="shift"&&lcd)shiftLCD();
   initLCD();
   if(!lcd){go();server.send(503,"text/plain","LCD RAM hatasi");return;}
   testFrame();
   server.send(200,"text/plain; charset=utf-8","Test gönderildi. Renkleri LCD üzerinden kontrol et.");
 });
 updater.registerRoute();
}

// SD rescue: power on holding shutter, release after cue, confirm with two taps.
// No password changes. Only install trusted, private Snap32 app images.
void sdPulse(unsigned count,unsigned ms){
 pinMode(4,OUTPUT);
 for(unsigned i=0;i<count;++i){
  digitalWrite(4,HIGH);delay(ms);digitalWrite(4,LOW);delay(190);
 }
}
bool sdConfirm(){
 uint32_t t=millis(),edge=t;
 bool raw=false,stable=false;
 int taps=0;
 while(millis()-t<5500){
  bool down=!digitalRead(13);
  if(down!=raw){raw=down;edge=millis();}
  if(raw!=stable && millis()-edge>=35){
   stable=raw;
   if(!stable && ++taps==2)return true;
  }
  delay(5);
 }
 return false;
}
bool sdInstall(){
 File f=SD_MMC.open("/SNAP32.BIN",FILE_READ);
 const esp_partition_t *next=esp_ota_get_next_update_partition(nullptr);
 const esp_partition_t *running=esp_ota_get_running_partition();
 if(!f||f.isDirectory()||!next||!running||next->address==running->address||
    !esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_OTA,nullptr))return false;
 size_t total=f.size();
 if(total<65536||total>next->size||total%16)return false;
 uint8_t h[36];
 if(f.read(h,sizeof h)!=sizeof h||h[0]!=0xe9||h[12]||h[13]||h[23]!=1||
    h[32]!=0x32||h[33]!=0x54||h[34]!=0xcd||h[35]!=0xab||!f.seek(0))return false;
 // Validate appended SHA-256 and private build markers before erasing anything.
 loadFixed();
 if(pass[0]=='~'||key[0]=='~')return false;
 uint8_t buf[1040],hash[32],tail[32];
 mbedtls_sha256_context ctx;
 mbedtls_sha256_init(&ctx);
 bool ok=mbedtls_sha256_starts_ret(&ctx,0)==0;
 bool brand=false,net=false,ota=false;
 size_t carry=0;
 for(size_t left=total-32;ok&&left;){
  size_t n=left>1024?1024:left;
  if(f.read(buf+carry,n)!=n||mbedtls_sha256_update_ret(&ctx,buf+carry,n)){ok=false;break;}
  size_t len=n+carry;
  for(size_t j=0;j+7<=len;++j){
   if(!brand&&!memcmp(buf+j,"Snap32 ",7))brand=true;
   if(!net&&j+sizeof(pass)<=len&&!memcmp(buf+j,pass,sizeof(pass)))net=true;
   if(!ota&&j+sizeof(key)<=len&&!memcmp(buf+j,key,sizeof(key)))ota=true;
  }
  carry=len>16?16:len;
  memmove(buf,buf+len-carry,carry);left-=n;delay(1);
 }
 ok=ok&&brand&&net&&ota&&!mbedtls_sha256_finish_ret(&ctx,hash)&&
    f.read(tail,32)==32&&!memcmp(hash,tail,32);
 mbedtls_sha256_free(&ctx);
 if(!ok||!f.seek(0))return false;
 esp_ota_handle_t handle;
 if(esp_ota_begin(next,total,&handle)!=ESP_OK)return false;
 for(size_t left=total;left;){
  size_t n=left>1024?1024:left;
  if(f.read(buf,n)!=n||esp_ota_write(handle,buf,n)!=ESP_OK){esp_ota_abort(handle);return false;}
  left-=n;delay(1);
 }
 f.close();
 if(esp_ota_end(handle)!=ESP_OK)return false;
 uint8_t actual[32];
 if(esp_partition_get_sha256(next,actual)!=ESP_OK||memcmp(hash,actual,32))return false;
 return esp_ota_set_boot_partition(next)==ESP_OK;
}

void boot(){
 parkLCDClock();
 const uint32_t lcdStart=millis();
 esp_log_level_set("*",ESP_LOG_NONE);
 rtc_gpio_deinit(GPIO_NUM_13);pinMode(13,INPUT_PULLUP);
 pinMode(4,OUTPUT);digitalWrite(4,LOW);
 WiFi.mode(WIFI_OFF);
 prefs.begin("snap46",false);
 restoreOptions();
 delay(160);
 bool provision=false;
 if(!digitalRead(13)){
   uint32_t start=millis();
   while(!digitalRead(13)&&millis()-start<6000)delay(10);
   if(!digitalRead(13)){
     sdPulse(1,180);
     while(!digitalRead(13)&&millis()-start<14000)delay(10);
     delay(90);
     if(digitalRead(13)&&sdConfirm()){
       delay(150);
       bool mounted=SD_MMC.begin("/sdcard",true,false);
       bool done=mounted&&sdInstall();
       if(mounted)SD_MMC.end();
       sdPulse(done?3:5,done?180:65);
       delay(700);ESP.restart();return;
     }
   }else provision=millis()-start>=1000;
   delay(120);
 }
 if(digitalRead(13))disk.mount();
 pinMode(13,INPUT_PULLUP);
 if(psramFound())initCamera(FRAMESIZE_UXGA);
 if(camera)camera->set_framesize(camera,FRAMESIZE_QVGA);
 initFlashLed();
 while(millis()-lcdStart<1300)delay(5);
 initLCD();
 previewScratch=(uint16_t*)ps_malloc(160*120*2);routes();
 if(provision){skipQR=true;radio(true);skipQR=false;}
 scanActive=true;scanStep=0;scanTap=false;testFrame();
}
void run(){
 updater.tick();if(updater.restarting()){delay(5);return;}
 button();
 if(wifi&&!held&&!pendingTap&&digitalRead(13))server.handleClient();
 if(updater.restarting())return;
 if(offAt&&int32_t(millis()-offAt)>=0){offAt=0;go();radio(false);}
 if(remote){remote=false;startShot();}
 sweepTick();
 uint32_t now=millis();
 if(!held){
   if((screen==Message||screen==Review)&&deadline&&int32_t(now-deadline)>=0)go();
   if(screen==Countdown){
     if(int32_t(now-deadline)>=0)shoot();
     else if(now-lastDraw>180){clearPanel();label(92,85,String((deadline-now+999)/1000),GOLD,5);push();lastDraw=now;}
   }else if(screen==Live&&camera&&lcd&&now-lastDraw>uint32_t(waits[pace])){
     auto f=esp_camera_fb_get();
     if(f){render(f->buf,f->len,true,String(sizes[sizeIdx])+(flash?" F":"")+(disk.ready()?" SD":" RAM"));esp_camera_fb_return(f);}
     lastDraw=millis();
   }
 }
 delay(2);
}
}
void setup(){studio::boot();}
void loop(){studio::run();}

