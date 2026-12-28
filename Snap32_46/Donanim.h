#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <driver/ledc.h>
#include <esp_camera.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include "KameraOTA.h"

#include <SPI.h>
#include <driver/rtc_io.h>
#include <esp_log.h>
#include <img_converters.h>
#include <sys/time.h>
#include "Piksel.h"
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
