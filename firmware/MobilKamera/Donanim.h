#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <driver/ledc.h>
#include <esp_camera.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include "KameraSayfasi.h"
#include "KameraDepo.h"
#include "KameraOTA.h"

#include <SPI.h>
#include <driver/rtc_io.h>
#include <esp_log.h>
#include <img_converters.h>
#include <sys/time.h>
#include "Ayar.h"
#include "Tus.h"
#include "Piksel.h"
constexpr uint8_t SHUTTER_PIN = 13;
constexpr uint8_t FLASH_LED_PIN = 4;
// Kamera saatinin kullandığı timer 0'dan ayrı bir PWM zamanlayıcısı.
constexpr ledc_mode_t FLASH_MODE = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t FLASH_TIMER = LEDC_TIMER_1;
constexpr ledc_channel_t FLASH_CHANNEL = LEDC_CHANNEL_4;
constexpr uint32_t FLASH_DUTY = 64; // 8 bit PWM, yaklaşık %25

WebServer server(80);
KameraDepo storage;
KameraOTA ota(server, OTA_PASSWORD);
sensor_t *camera = nullptr;
bool hasPsram = false, flashReady = false;
constexpr framesize_t resolutions[] = {FRAMESIZE_QVGA, FRAMESIZE_VGA,  FRAMESIZE_SVGA,
                                       FRAMESIZE_XGA,  FRAMESIZE_UXGA, FRAMESIZE_QXGA};

using SensorSetter = int (*)(sensor_t *, int);
struct CameraControl {
  const char *name;
  int minimum;
  int maximum;
  SensorSetter sensor_t::*set;
  int (*get)(const camera_status_t &);
};

const CameraControl controls[] = {
    {"quality", 6, 40, &sensor_t::set_quality, [](const camera_status_t &s) { return int(s.quality); }},
    {"brightness", -2, 2, &sensor_t::set_brightness,
     [](const camera_status_t &s) { return int(s.brightness); }},
    {"contrast", -2, 2, &sensor_t::set_contrast, [](const camera_status_t &s) { return int(s.contrast); }},
    {"saturation", -2, 2, &sensor_t::set_saturation,
     [](const camera_status_t &s) { return int(s.saturation); }},
    {"sharpness", -2, 2, &sensor_t::set_sharpness,
     [](const camera_status_t &s) { return int(s.sharpness); }},
    {"denoise", 0, 8, &sensor_t::set_denoise, [](const camera_status_t &s) { return int(s.denoise); }},
    {"effect", 0, 6, &sensor_t::set_special_effect,
     [](const camera_status_t &s) { return int(s.special_effect); }},
    {"awb", 0, 1, &sensor_t::set_whitebal, [](const camera_status_t &s) { return int(s.awb); }},
    {"awbGain", 0, 1, &sensor_t::set_awb_gain, [](const camera_status_t &s) { return int(s.awb_gain); }},
    {"wbMode", 0, 4, &sensor_t::set_wb_mode, [](const camera_status_t &s) { return int(s.wb_mode); }},
    {"aec", 0, 1, &sensor_t::set_exposure_ctrl, [](const camera_status_t &s) { return int(s.aec); }},
    {"aeLevel", -2, 2, &sensor_t::set_ae_level, [](const camera_status_t &s) { return int(s.ae_level); }},
    {"aecValue", 0, 1200, &sensor_t::set_aec_value,
     [](const camera_status_t &s) { return int(s.aec_value); }},
    {"agc", 0, 1, &sensor_t::set_gain_ctrl, [](const camera_status_t &s) { return int(s.agc); }},
    {"agcGain", 0, 30, &sensor_t::set_agc_gain, [](const camera_status_t &s) { return int(s.agc_gain); }},
    {"mirror", 0, 1, &sensor_t::set_hmirror, [](const camera_status_t &s) { return int(s.hmirror); }},
    {"flip", 0, 1, &sensor_t::set_vflip, [](const camera_status_t &s) { return int(s.vflip); }},
    {"lens", 0, 1, &sensor_t::set_lenc, [](const camera_status_t &s) { return int(s.lenc); }},
    {"gamma", 0, 1, &sensor_t::set_raw_gma, [](const camera_status_t &s) { return int(s.raw_gma); }},
    {"colorbar", 0, 1, &sensor_t::set_colorbar, [](const camera_status_t &s) { return int(s.colorbar); }}};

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
