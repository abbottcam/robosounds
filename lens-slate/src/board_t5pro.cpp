// LilyGo T5 4.7" S3 E-Paper Pro (the one with the case and built-in battery),
// using the FastEPD library.
//
// Two hardware revisions exist, wired differently:
//   H752-01 (current): TPS65185 display power chip, I2C on GPIO 39/40.
//   H752    (older):   shift-register display power, I2C on GPIO 6/5.
// The revision is detected at power-on by looking for the battery chips
// (BQ27220 fuel gauge 0x55, BQ25896 charger 0x6B) on each pair of I2C pins,
// before the display is touched. If neither answers, the build flag decides:
// SLATE_PRO_H752 (env T5-ePaper-S3-Pro-H752) means H752, otherwise H752-01.
// Pin numbers are from LilyGo's T5S3-4.7-e-paper-PRO repository.
#if defined(SLATE_BOARD_T5PRO)

#include <FastEPD.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>

#include "board.h"

namespace {

struct ProPins {
  const char *name;
  int sda, scl;
  int loraCs, loraRst;
  int sdCs;
  int touchRst;
  int frontlight;
};

const ProPins H752_01 = {"H752-01", 39, 40, 46, 1, 12, 9, 11};
const ProPins H752 = {"H752", 6, 5, 46, 43, 16, 41, 40};

constexpr int PIN_BOOT_BUTTON = 0;  // the side button marked BOOT

constexpr uint8_t FUEL_GAUGE_ADDR = 0x55;  // BQ27220
constexpr uint8_t CHARGER_ADDR = 0x6B;     // BQ25896
constexpr uint8_t CMD_CURRENT = 0x0C;      // mA, signed, positive = charging
constexpr uint8_t CMD_STATE_OF_CHARGE = 0x2C;  // %

// Revision found at power-on, kept through deep sleep: 0 = H752-01, 1 = H752.
RTC_DATA_ATTR int8_t savedRevision = -1;
const ProPins *pins = &H752_01;

FASTEPD epaper;
bool displayReady = false;
bool displayFailed = false;

bool i2cDevicePresent(int sda, int scl, uint8_t addr) {
  Wire.begin(sda, scl);
  Wire.beginTransmission(addr);
  bool found = Wire.endTransmission() == 0;
  Wire.end();
  return found;
}

const ProPins *detectRevision() {
  if (i2cDevicePresent(H752_01.sda, H752_01.scl, FUEL_GAUGE_ADDR) ||
      i2cDevicePresent(H752_01.sda, H752_01.scl, CHARGER_ADDR)) {
    return &H752_01;
  }
  if (i2cDevicePresent(H752.sda, H752.scl, FUEL_GAUGE_ADDR) ||
      i2cDevicePresent(H752.sda, H752.scl, CHARGER_ADDR)) {
    return &H752;
  }
  Serial.println("[slate] revision not detected, using the build's default");
#if defined(SLATE_PRO_H752)
  return &H752;
#else
  return &H752_01;
#endif
}

// FastEPD gives the LCD peripheral a spare "D/C" pin it never really uses;
// on the H752-01 that's GPIO 0, the BOOT button. Take it back for the button
// after FastEPD has set the bus up.
void reclaimButton() {
  gpio_reset_pin((gpio_num_t)PIN_BOOT_BUTTON);
  pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP);
}

// The display is started only when first needed, so the button can be read
// (short press vs. 3 s hold) before FastEPD touches GPIO 0.
void ensureDisplay() {
  if (displayReady || displayFailed) return;
  int rc;
  if (pins == &H752) {
    Serial.println("[slate] display init: FastEPD LILYGO_T5PRO (H752)");
    rc = epaper.initPanel(BB_PANEL_LILYGO_T5PRO);
    Wire.begin(pins->sda, pins->scl);
  } else {
    // Same set-up as LilyGo's FastEPD examples for this board. FastEPD also
    // starts the I2C bus (39/40), which the fuel gauge shares.
    Serial.println("[slate] display init: FastEPD EPDIY_V7 (H752-01)");
    rc = epaper.initPanel(BB_PANEL_EPDIY_V7, 26666666);
    if (rc == BBEP_SUCCESS) rc = epaper.setPanelSize(960, 540);
  }
  if (rc == BBEP_SUCCESS) rc = epaper.setMode(BB_MODE_4BPP);
  Serial.printf("[slate] display init result: %d (0 = OK)\n", rc);
  Serial.flush();
  reclaimButton();
  if (rc != BBEP_SUCCESS) {
    // Don't draw (that could crash); carry on so the board can still sleep.
    displayFailed = true;
    return;
  }
  displayReady = true;
}

bool readGauge(uint8_t cmd, int16_t &value) {
  Wire.beginTransmission(FUEL_GAUGE_ADDR);
  Wire.write(cmd);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(FUEL_GAUGE_ADDR, (uint8_t)2) != 2) return false;
  uint8_t lo = Wire.read();
  uint8_t hi = Wire.read();
  value = (int16_t)(lo | (hi << 8));
  return true;
}

}  // namespace

void boardBegin() {
  // Release the pins parked before sleeping (either revision's set; releasing
  // a pin that wasn't held does nothing).
  const int parked[] = {H752_01.loraRst, H752_01.touchRst, H752_01.frontlight,
                        H752.loraRst,    H752.touchRst,    H752.frontlight};
  for (int pin : parked) gpio_hold_dis((gpio_num_t)pin);
  gpio_deep_sleep_hold_dis();

  rtc_gpio_deinit((gpio_num_t)PIN_BOOT_BUTTON);
  pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP);

  if (savedRevision < 0 || esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT0) {
    pins = detectRevision();
    savedRevision = (pins == &H752) ? 1 : 0;
  } else {
    pins = savedRevision == 1 ? &H752 : &H752_01;
  }
  Serial.printf("[slate] board: T5 S3 E-Paper Pro, revision %s\n", pins->name);

  // LoRa and the SD card share the SPI bus: keep both deselected.
  pinMode(pins->loraCs, OUTPUT);
  digitalWrite(pins->loraCs, HIGH);
  pinMode(pins->sdCs, OUTPUT);
  digitalWrite(pins->sdCs, HIGH);
}

int boardButtonPin() { return PIN_BOOT_BUTTON; }

String boardBattery() {
  ensureDisplay();  // also starts the I2C bus the fuel gauge is on
  if (!displayReady) return "";
  int16_t soc, current;
  if (!readGauge(CMD_STATE_OF_CHARGE, soc) || soc < 0 || soc > 100) return "";
  String label = String(soc) + "%";
  if (readGauge(CMD_CURRENT, current) && current > 20) label = "CHG " + label;
  return label;
}

void boardShow(const uint8_t *framebuffer) {
  ensureDisplay();
  if (!displayReady) {
    Serial.println("[slate] display not available, skipping draw");
    return;
  }
  Serial.println("[slate] drawing");
  Serial.flush();
  // Copy our framebuffer (even x in the low nibble, 0 = black) into FastEPD's.
  for (int y = 0; y < 540; y++) {
    const uint8_t *row = framebuffer + y * 480;
    for (int x = 0; x < 960; x += 2) {
      uint8_t b = row[x / 2];
      epaper.drawPixelFast(x, y, b & 0x0F);
      epaper.drawPixelFast(x + 1, y, b >> 4);
    }
  }
  epaper.fullUpdate(CLEAR_FAST);  // also switches the panel's high voltage off
  reclaimButton();
  Serial.println("[slate] draw done");
}

void boardSleep() {
  // If the button is still down (or the pin is stuck low), sleeping now would
  // wake straight back up. Wait for it to be released first.
  uint32_t t0 = millis();
  while (digitalRead(PIN_BOOT_BUTTON) == LOW && millis() - t0 < 3000) delay(10);
  if (digitalRead(PIN_BOOT_BUTTON) == LOW) {
    Serial.println("[slate] BOOT pin still reads LOW: wake-up would repeat");
  }
  Serial.println("[slate] going to sleep, press BOOT to wake");
  Serial.flush();
  delay(50);

  if (displayReady) {
    epaper.einkPower(0);
    epaper.deInit();
  }

  // Park the radio and touch chip in reset and the front light off, as
  // LilyGo's own firmware does.
  const int park[] = {pins->loraRst, pins->touchRst, pins->frontlight};
  for (int pin : park) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
    gpio_hold_en((gpio_num_t)pin);
  }
  gpio_deep_sleep_hold_en();

  rtc_gpio_pullup_en((gpio_num_t)PIN_BOOT_BUTTON);
  rtc_gpio_pulldown_dis((gpio_num_t)PIN_BOOT_BUTTON);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_BOOT_BUTTON, 0);
  esp_deep_sleep_start();
}

#endif
