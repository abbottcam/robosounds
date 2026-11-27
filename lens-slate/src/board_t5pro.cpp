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
  int touchRst, touchInt;
  int frontlight;
};

const ProPins H752_01 = {"H752-01", 39, 40, 46, 1, 12, 9, 3, 11};
const ProPins H752 = {"H752", 6, 5, 46, 43, 16, 41, 15, 40};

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
bool wireStarted = false;

void startWire() {
  if (wireStarted) return;
  Wire.begin(pins->sda, pins->scl);
  wireStarted = true;
}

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
    startWire();
  } else {
    // Same set-up as LilyGo's FastEPD examples for this board. FastEPD also
    // starts the I2C bus (39/40), which the fuel gauge shares.
    Serial.println("[slate] display init: FastEPD EPDIY_V7 (H752-01)");
    rc = epaper.initPanel(BB_PANEL_EPDIY_V7, 26666666);
    wireStarted = true;  // FastEPD started I2C on 39/40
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

// --- GT911 touch controller ------------------------------------------------

constexpr uint16_t GT_STATUS = 0x814E;  // bit 7: new data, bits 0-3: touches
bool touchStarted = false;
uint8_t gtAddr = 0;  // 0x5D or 0x14, depending on how it came out of reset

bool gtRead(uint16_t reg, uint8_t &v) {
  Wire.beginTransmission(gtAddr);
  Wire.write(reg >> 8);
  Wire.write(reg & 0xFF);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(gtAddr, (uint8_t)1) != 1) return false;
  v = Wire.read();
  return true;
}

void gtWrite(uint16_t reg, uint8_t v) {
  Wire.beginTransmission(gtAddr);
  Wire.write(reg >> 8);
  Wire.write(reg & 0xFF);
  Wire.write(v);
  Wire.endTransmission();
}

// Takes the touch chip out of reset (it's parked in reset during deep sleep)
// and finds its I2C address. Returns false if it doesn't answer.
bool startTouch() {
  if (touchStarted) return gtAddr != 0;
  touchStarted = true;
  startWire();
  pinMode(pins->touchInt, INPUT);
  pinMode(pins->touchRst, OUTPUT);
  digitalWrite(pins->touchRst, LOW);
  delay(10);
  digitalWrite(pins->touchRst, HIGH);
  delay(100);  // GT911 start-up time
  for (uint8_t addr : {(uint8_t)0x5D, (uint8_t)0x14}) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      gtAddr = addr;
      break;
    }
  }
  Serial.printf("[slate] touch controller %s\n", gtAddr ? "found" : "NOT found");
  return gtAddr != 0;
}

// -1: nothing new since last call; otherwise the number of fingers down.
int touchCount() {
  uint8_t v;
  if (!gtAddr || !gtRead(GT_STATUS, v) || !(v & 0x80)) return -1;
  gtWrite(GT_STATUS, 0);  // tell the chip we've read this report
  return v & 0x0F;
}

}  // namespace

bool boardHasTouch() { return true; }

void boardWaitTouchIdle() {
  if (!startTouch()) return;
  // The chip sends reports only while something changes; when it has been
  // quiet for 150 ms and the last report said no fingers, the screen is free.
  uint32_t t0 = millis(), lastReport = millis();
  int fingers = 0;
  while (millis() - t0 < 3000) {
    int c = touchCount();
    if (c >= 0) {
      fingers = c;
      lastReport = millis();
    }
    if (fingers == 0 && millis() - lastReport > 150) return;
    delay(10);
  }
}

bool boardSecondTap() {
  if (!startTouch()) return false;
  // Phase 1: the finger that woke us must lift within 600 ms (a long press
  // isn't a tap). Phase 2: a new touch must arrive within 400 ms of that.
  uint32_t t0 = millis();
  bool lifted = false;
  int fingers = 1;
  while (millis() - t0 < 600) {
    int c = touchCount();
    if (c >= 0) fingers = c;
    if (fingers == 0) {
      lifted = true;
      break;
    }
    delay(8);
  }
  if (!lifted) return false;
  t0 = millis();
  while (millis() - t0 < 400) {
    if (touchCount() > 0) return true;
    delay(8);
  }
  return false;
}

BoardEvent boardLightSleep() {
  bool touchArmed = false;
  int wakeLevel = 0;
  if (startTouch()) {
    boardWaitTouchIdle();
    touchCount();  // clear any leftover report
    // The interrupt line's resting level isn't documented the same way on
    // every GT911 set-up, so measure it and wake on the opposite level.
    int idle = digitalRead(pins->touchInt);
    bool steady = true;
    for (int i = 0; i < 10; i++) {
      delay(5);
      if (digitalRead(pins->touchInt) != idle) steady = false;
    }
    if (steady) {
      wakeLevel = idle ? 0 : 1;
      gpio_wakeup_enable((gpio_num_t)pins->touchInt,
                         wakeLevel ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL);
      touchArmed = true;
    }
  }
  gpio_wakeup_enable((gpio_num_t)PIN_BOOT_BUTTON, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  // If touch couldn't be armed (finger still on the screen), check again in
  // a second rather than ignoring the screen until the button is pressed.
  if (!touchArmed) esp_sleep_enable_timer_wakeup(1000000);

  Serial.flush();
  esp_light_sleep_start();

  gpio_wakeup_disable((gpio_num_t)PIN_BOOT_BUTTON);
  if (touchArmed) gpio_wakeup_disable((gpio_num_t)pins->touchInt);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);

  // A quick tap may be over by now, so go by what woke us, not by the finger.
  if (digitalRead(PIN_BOOT_BUTTON) == LOW) return EVENT_BUTTON;
  if (touchArmed && esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_GPIO) return EVENT_TOUCH;
  return EVENT_NONE;
}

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
