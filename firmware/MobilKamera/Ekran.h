#pragma once
#include "Donanim.h"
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
void initLCD() {
  lcd = (uint16_t *)ps_calloc(240 * 240, 2);
  if (!lcd)
    return;
  pinMode(12, OUTPUT);
  pinMode(3, OUTPUT);
  digitalWrite(3, HIGH);
  pinMode(1, OUTPUT);
  delay(180);
  cmd(1);
  delay(150);
  cmd(0x11);
  delay(125);
  cmd(0x3a);
  displayByte(0x55);
  cmd(0x36);
  displayByte(0);
  cmd(0x21);
  cmd(0x13);
  cmd(0x29);
  lcdOn = true;
}
void push() {
  if (!lcdOn)
    return;
  for (int i = 0; i < 2; i++) {
    cmd(0x2a + i);
    displayWord(0);
    displayWord(239);
  }
  cmd(0x2c);
  for (int i = 0; i < 240; i += 8)
    for(int j=0;j<240*8;j++) displayWord(lcd[240*i+j]);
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
template <size_t N> void showQR(const uint8_t (&m)[N][N], String title) {
  int s = 210 / N, left = (240 - N * s) / 2;
  rect(0, 0, 240, 240, WHITE);
  for (int j = 0; j < N; j++)
    for (int i = 0; i < N; i++)
      if (m[j][i])
        rect(left + i * s, 3 + j * s, s, s, BLACK);
  label((240 - 8 * title.length()) / 2, 218, title, BLACK);
  push();
}
struct Raster {
  const uint8_t *src = nullptr;
  size_t bytes = 0;
  uint16_t *p = nullptr;
  int w = 0, h = 0;
  bool bad = false;
  ~Raster() { free(p); }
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
      r.p = (uint16_t *)ps_malloc(w * h * 2);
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
struct JpegOut {
  uint8_t *data = nullptr;
  size_t size = 0;
  bool bad = false;
  ~JpegOut() { free(data); }
  static size_t add(void *a, size_t index, const void *p, size_t len) {
    JpegOut &out = *(JpegOut *)a;
    if (!p || !len)
      return 0;
    if (index != out.size || index + len > 384 * 1024) {
      out.bad = true;
      return 0;
    }
    memcpy(out.data + index, p, len);
    out.size += len;
    return len;
  }
  bool encode(Raster &r, int zoom, int grain, bool stamp) {
    int w = (r.w * 100 / zoom) & ~1, h = (r.h * 100 / zoom) & ~1;
    uint32_t random = esp_random();
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++) {
        uint16_t pixel = r.p[(y + (r.h - h) / 2) * r.w + x + (r.w - w) / 2];
        if (grain) {
          random = 1664525UL * random + 1013904223UL;
          int n = (int(random >> 28) - 8) * grain / 4;
          pixel = (constrain((pixel >> 11) + n, 0, 31) << 11) |
                  (constrain(((pixel >> 5) & 63) + 2 * n, 0, 63) << 5) | constrain((pixel & 31) + n, 0, 31);
        }
        r.p[y * w + x] = pixel;
      }
    if (stamp) {
      time_t now = time(nullptr);
      struct tm t;
      localtime_r(&now, &t);
      char date[25];
      strftime(date, sizeof(date), "%d.%m.%Y %H:%M", &t);
      int sc = w >= 560 ? 2 : 1;
      int x = w - 128 * sc - 8, y = h - 15 * sc - 6;
      label(x + 1, y + 1, date, BLACK, sc, r.p, w, h);
      label(x, y, date, GOLD, sc, r.p, w, h);
    }
    for (int i = 0; i < w * h; i++)
      r.p[i] = __builtin_bswap16(r.p[i]);
    data = (uint8_t *)ps_malloc(384 * 1024);
    return data && fmt2jpg_cb((uint8_t *)r.p, w * h * 2, w, h, PIXFORMAT_RGB565, 88, add, this) && !bad &&
           size > 4 && data[size - 2] == 255 && data[size - 1] == 217;
  }
};
