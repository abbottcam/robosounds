// Lens Slate: an e-paper lens chart, crew list and notes screen for the
// camera body, running on LilyGo T5 4.7" e-paper boards (see board.h).
//
// How it behaves:
//   * The board spends almost all of its time in deep sleep. The e-paper keeps
//     showing the last page without using any power.
//   * Short press of the button: wake, show the next page (Lens -> Cast ->
//     Crew -> Notes), go back to sleep.
//   * Hold the button for 3 seconds: edit mode. The board starts its own Wi-Fi
//     network and serves an edit page to your phone. Saving updates the screen
//     and puts the board back to sleep.

#ifndef BOARD_HAS_PSRAM
#error "Enable PSRAM (the board definitions in boards/ do this)."
#endif

#include <Arduino.h>
#include <ArduinoJson.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <WiFi.h>

#include "board.h"
#include "gfx.h"
#include "render.h"
#include "web_page.h"

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

static const char *CONFIG_PATH = "/slate.json";
static const uint32_t HOLD_FOR_EDIT_MS = 3000;
static const uint32_t EDIT_TIMEOUT_MS = 10UL * 60UL * 1000UL;  // 10 minutes

static const size_t MAX_LENSES = 12;
static const size_t MAX_CREW = 10;
static const size_t MAX_CAST = 14;  // actors + gaps
static const size_t MAX_NOTES_CHARS = 1500;
static const size_t MAX_FIELD_CHARS = 40;

// Survives deep sleep (not a power cycle).
RTC_DATA_ATTR uint8_t currentPage = PAGE_LENS;

static uint8_t *framebuffer = nullptr;
static JsonDocument config;
static bool showFirstRunHint = false;

// Edit mode state
static WebServer server(80);
static DNSServer dns;
static bool editMode = false;
static bool saveDone = false;
static uint32_t editStartedAt = 0;
static uint32_t lastActivityAt = 0;
static bool buttonArmed = false;

// ---------------------------------------------------------------------------
// Config
// ---------------------------------------------------------------------------

// First-boot contents: a lens set laid out like a printed lens card.
static void loadDefaults() {
  config.clear();
  config["set"] = "Zero Optiks Leica R";
  config["flip"] = false;
  config["invert"] = false;
  JsonArray lenses = config["lenses"].to<JsonArray>();
  const char *demo[][3] = {
      {"19mm", "T3", "1'"},       {"24mm", "T3", "1'"},
      {"28mm", "T3", "1'"},       {"35mm", "T1.6", "1' 8\""},
      {"50mm", "T1.5", "1'"},     {"60mm", "T2.9", "10' \xC2\xBC\""},
      {"80mm", "T1.5", "1' 8\""}, {"90mm", "T2.1", "2'"},
      {"100mm", "T2.9", "17\""},  {"135mm", "T2.9", "2' 11\""},
  };
  for (auto &l : demo) {
    JsonObject o = lenses.add<JsonObject>();
    o["f"] = l[0];
    o["t"] = l[1];
    o["cf"] = l[2];
    o["d"] = "95mm";
  }
  // Cast list ("runs and rides"). An entry with "gap": true splits groups.
  JsonArray cast = config["cast"].to<JsonArray>();
  const char *demoCast[][3] = {
      {"1", "CHARACTER", "Actor Name"}, {"", "", ""},
      {"2", "CHARACTER", "Actor Name"}, {"3", "CHARACTER", "Actor Name"},
  };
  for (auto &c : demoCast) {
    JsonObject o = cast.add<JsonObject>();
    if (!*c[0]) {
      o["gap"] = true;
      continue;
    }
    o["id"] = c[0];
    o["character"] = c[1];
    o["actor"] = c[2];
  }
  JsonArray crew = config["crew"].to<JsonArray>();
  const char *demoCrew[][3] = {
      {"DP", "Your Name", "+44 7000 000000"},
      {"1st AC", "Name", "+44 7000 000000"},
      {"2nd AC", "Name", "+44 7000 000000"},
  };
  for (auto &c : demoCrew) {
    JsonObject o = crew.add<JsonObject>();
    o["role"] = c[0];
    o["name"] = c[1];
    o["phone"] = c[2];
  }
  config["notes"] =
      "Hold the button for 3 seconds to edit this slate from your phone.\n\n"
      "A short press flips between Lens, Cast, Crew and Notes.";
}

static bool loadConfig() {
  File f = LittleFS.open(CONFIG_PATH, "r");
  if (!f) return false;
  DeserializationError err = deserializeJson(config, f);
  f.close();
  return !err;
}

// Truncates to at most maxLen bytes without cutting a UTF-8 character in half.
static String clip(const char *s, size_t maxLen) {
  String out = s ? s : "";
  if (out.length() <= maxLen) return out;
  size_t n = maxLen;
  while (n > 0 && (((uint8_t)out[n]) & 0xC0) == 0x80) n--;
  return out.substring(0, n);
}

// Copies only the fields we know about, with length limits, so a bad request
// can't fill the flash or break the layout.
static bool sanitizeInto(JsonDocument &in, JsonDocument &out) {
  if (!in.is<JsonObject>()) return false;
  out.clear();
  out["set"] = clip(in["set"] | "", MAX_FIELD_CHARS);
  out["flip"] = in["flip"] | false;
  out["invert"] = in["invert"] | false;

  JsonArray lensesOut = out["lenses"].to<JsonArray>();
  for (JsonObject l : in["lenses"].as<JsonArray>()) {
    if (lensesOut.size() >= MAX_LENSES) break;
    JsonObject o = lensesOut.add<JsonObject>();
    o["f"] = clip(l["f"] | "", 12);
    o["t"] = clip(l["t"] | "", 8);
    o["cf"] = clip(l["cf"] | "", 14);
    o["d"] = clip(l["d"] | "", 10);
  }

  JsonArray castOut = out["cast"].to<JsonArray>();
  for (JsonObject c : in["cast"].as<JsonArray>()) {
    if (castOut.size() >= MAX_CAST) break;
    JsonObject o = castOut.add<JsonObject>();
    if (c["gap"] | false) {
      o["gap"] = true;
      continue;
    }
    o["id"] = clip(c["id"] | "", 4);
    o["character"] = clip(c["character"] | "", 24);
    o["actor"] = clip(c["actor"] | "", MAX_FIELD_CHARS);
  }

  JsonArray crewOut = out["crew"].to<JsonArray>();
  for (JsonObject c : in["crew"].as<JsonArray>()) {
    if (crewOut.size() >= MAX_CREW) break;
    JsonObject o = crewOut.add<JsonObject>();
    o["role"] = clip(c["role"] | "", 16);
    o["name"] = clip(c["name"] | "", MAX_FIELD_CHARS);
    o["phone"] = clip(c["phone"] | "", 24);
  }

  out["notes"] = clip(in["notes"] | "", MAX_NOTES_CHARS);
  return true;
}

static bool saveConfig() {
  File f = LittleFS.open(CONFIG_PATH, "w");
  if (!f) return false;
  bool ok = serializeJson(config, f) > 0;
  f.close();
  return ok;
}

// ---------------------------------------------------------------------------
// Display / sleep
// ---------------------------------------------------------------------------

static void showPage(uint8_t page) {
  String battery = boardBattery();
  gfx::begin(framebuffer, config["flip"] | false, config["invert"] | false);
  renderPage(page, config, battery.c_str(), showFirstRunHint);
  boardShow(framebuffer);
}

static void goToSleep() {
  WiFi.mode(WIFI_OFF);
  boardSleep();
}

static bool buttonDown() { return digitalRead(boardButtonPin()) == LOW; }

// Returns true if the button is held for HOLD_FOR_EDIT_MS.
static bool heldForEdit() {
  uint32_t start = millis();
  while (buttonDown()) {
    if (millis() - start >= HOLD_FOR_EDIT_MS) return true;
    delay(10);
  }
  return false;
}

// ---------------------------------------------------------------------------
// Edit mode (Wi-Fi access point + web page)
// ---------------------------------------------------------------------------

static String apName() {
  uint64_t mac = ESP.getEfuseMac();
  char buf[24];
  snprintf(buf, sizeof(buf), "SLATE-%04X", (unsigned)((mac >> 32) & 0xFFFF));
  return String(buf);
}

static String apPassword() {
  // Stable per device, printed on the screen in edit mode.
  uint64_t mac = ESP.getEfuseMac();
  uint32_t mixed = (uint32_t)(mac ^ (mac >> 23) ^ 0x5EED5EEDu);
  char buf[12];
  snprintf(buf, sizeof(buf), "%08lu", (unsigned long)(mixed % 100000000UL));
  return String(buf);
}

static void showEditScreen(const String &ssid, const String &pass) {
  gfx::begin(framebuffer, config["flip"] | false, config["invert"] | false);
  renderEditScreen(ssid.c_str(), pass.c_str());
  boardShow(framebuffer);
}

static void finishEditMode(bool saved) {
  server.stop();
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  if (saved) currentPage = PAGE_LENS;
  showFirstRunHint = false;
  showPage(currentPage);
  goToSleep();
}

static void handleRoot() {
  lastActivityAt = millis();
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html", WEB_PAGE);
}

static void handleData() {
  lastActivityAt = millis();
  String out;
  serializeJson(config, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", out);
}

static void handleSave() {
  lastActivityAt = millis();
  JsonDocument in;
  if (deserializeJson(in, server.arg("plain"))) {
    server.send(400, "text/plain", "Could not read the data.");
    return;
  }
  JsonDocument clean;
  if (!sanitizeInto(in, clean)) {
    server.send(400, "text/plain", "Unexpected data.");
    return;
  }
  config = clean;
  if (!saveConfig()) {
    server.send(500, "text/plain", "Could not save to flash.");
    return;
  }
  server.send(200, "text/plain", "Saved");
  saveDone = true;
}

// Anything else (including the phone's captive-portal checks) goes to the edit
// page, which makes iOS and Android pop it up automatically.
static void handleRedirect() {
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.send(302, "text/plain", "");
}

static void startEditMode() {
  editMode = true;
  String ssid = apName();
  String pass = apPassword();
  showEditScreen(ssid, pass);

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1),
                    IPAddress(255, 255, 255, 0));
  WiFi.softAP(ssid.c_str(), pass.c_str());
  dns.start(53, "*", IPAddress(192, 168, 4, 1));

  server.on("/", HTTP_GET, handleRoot);
  server.on("/data", HTTP_GET, handleData);
  server.on("/save", HTTP_POST, handleSave);
  server.onNotFound(handleRedirect);
  server.begin();

  editStartedAt = lastActivityAt = millis();
  buttonArmed = false;  // wait for the 3 s hold to be released first
}

// ---------------------------------------------------------------------------
// Arduino entry points
// ---------------------------------------------------------------------------

RTC_DATA_ATTR uint32_t bootCount = 0;

// Extra headroom for the main task (the default is 8 KB).
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

void setup() {
  Serial.begin(115200);
  esp_sleep_wakeup_cause_t wake = esp_sleep_get_wakeup_cause();
  // On a power-on or reset, give the computer a moment to open the USB serial
  // port so the start-up messages can be seen in the serial monitor.
  if (wake != ESP_SLEEP_WAKEUP_EXT0) {
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 2000) delay(10);
  }
  bootCount++;
  Serial.printf("\n[slate] boot #%lu, reset reason %d, wake cause %d\n",
                (unsigned long)bootCount, (int)esp_reset_reason(), (int)wake);

  boardBegin();

  framebuffer = (uint8_t *)ps_calloc(1, gfx::FB_BYTES);
  if (!framebuffer) {
    Serial.println("PSRAM allocation failed");
    while (true) delay(1000);
  }

  if (!LittleFS.begin(true)) Serial.println("LittleFS mount failed");
  if (!loadConfig()) {
    loadDefaults();
    saveConfig();
    showFirstRunHint = true;
  }

  bool wokeByButton = wake == ESP_SLEEP_WAKEUP_EXT0;

  if (wokeByButton) {
    if (heldForEdit()) {
      startEditMode();
      return;  // loop() runs the web server
    }
    currentPage = (currentPage + 1) % PAGE_COUNT;
  } else {
    currentPage = PAGE_LENS;  // fresh power-on or reset
  }

  Serial.printf("[slate] showing page %d\n", currentPage);
  showPage(currentPage);
  goToSleep();
}

void loop() {
  if (!editMode) {
    goToSleep();
    return;
  }

  dns.processNextRequest();
  server.handleClient();

  if (saveDone) {
    delay(300);  // let the "Saved" response reach the phone
    finishEditMode(true);
  }

  if (!buttonDown()) buttonArmed = true;
  if (buttonArmed && buttonDown()) {
    delay(30);
    if (buttonDown()) finishEditMode(false);
  }

  if (millis() - lastActivityAt > EDIT_TIMEOUT_MS ||
      millis() - editStartedAt > 3 * EDIT_TIMEOUT_MS) {
    finishEditMode(false);
  }
  delay(2);
}
