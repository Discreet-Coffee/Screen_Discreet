// ============================================================================
//  Discreet Coffee - touchscreen controller
//  Waveshare ESP32-S3 7" (1024x600) + LVGL 8.4  -  full UI redesign
//
//  This replaces Screen_V1_4.ino. Everything else in the folder (rgb_lcd_port,
//  gt911, touch, i2c, io_extension, esp_lv_adapter_arduino) stays as it is.
//  The Wi-Fi is chosen on the touchscreen at first start (no Wi-Fi details in the code).
//  Other settings: screen_discreet_config.h.
// ============================================================================
#include <Arduino.h>
#include <esp_log.h>

#include "esp_lv_adapter_arduino.h"
#include "screen_discreet_net.h"
#include "screen_discreet_ui.h"
#include <WiFi.h>
#include <ArduinoOTA.h>
#include "screen_discreet_config.h"


static bool otaStarted = false;

static void ota_screen(int pct, const char *msg) {
  if (esp_lv_adapter_lock(-1)) {
    ui_ota_show(pct, msg);
    esp_lv_adapter_unlock();
  }
}

static void ota_begin() {
  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);

  ArduinoOTA.onStart([]() {
    net_pause(true);                       // stop polling the machine during the update
    ota_screen(0, "Receiving update - do not power off");
  });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    static int last = -1;
    int pct = (int)((uint64_t)done * 100 / total);
    if (pct != last) {
      last = pct;
      ota_screen(pct, "Receiving update - do not power off");
    }
  });
  ArduinoOTA.onEnd([]() {
    ota_screen(100, "Done - restarting...");
  });
  ArduinoOTA.onError([](ota_error_t e) {
    ota_screen(0, "Update failed - try again");
    delay(3000);
    if (esp_lv_adapter_lock(-1)) { ui_ota_hide(); esp_lv_adapter_unlock(); }
    net_pause(false);
  });

  ArduinoOTA.begin();
}

void setup() {
  static esp_lcd_panel_handle_t panel_handle = NULL;
  static esp_lcd_touch_handle_t tp_handle = NULL;

  Serial.begin(115200);
  delay(1000); // Give serial monitor time to catch the boot
  Serial.println("\n[BOOT] Starting initialization...");

  Serial.println("[BOOT] Initializing GT911 touch...");
  tp_handle = touch_gt911_init();
  Serial.println("[BOOT] Touch initialized.");

  Serial.println("[BOOT] Initializing RGB LCD panel...");
  panel_handle = waveshare_esp32_s3_rgb_lcd_init();
  Serial.println("[BOOT] LCD panel initialized.");

  wavesahre_rgb_lcd_bl_on();
  
  Serial.println("[BOOT] Initializing LVGL adapter...");
  ESP_ERROR_CHECK(esp_lv_adapter_init(panel_handle, tp_handle));
  Serial.println("[BOOT] LVGL adapter ready.");

  // Network task (Wi-Fi + polling the machine) runs on core 0
  net_start();
  Serial.println("[BOOT] Network task started.");

  // Build the UI. LVGL is not thread safe, so hold the lock while doing it.
  if (esp_lv_adapter_lock(-1)) {
    Serial.println("[BOOT] Building UI...");
    ui_init();
    esp_lv_adapter_unlock();
    Serial.println("[BOOT] UI build complete!");
  }
}

void loop() {
  // Updates over Wi-Fi: (re)started whenever the screen joins a network, because the
  // listener stops answering after the Wi-Fi changes (your Wi-Fi <-> the machine's own).
  static IPAddress otaIp;
  if (WiFi.status() == WL_CONNECTED) {
    const IPAddress ip = WiFi.localIP();
    if (!otaStarted || ip != otaIp) {
      if (otaStarted) ArduinoOTA.end();
      ota_begin();
      otaStarted = true;
      otaIp = ip;
    }
  }
  if (otaStarted) ArduinoOTA.handle();
  delay(5);
}
