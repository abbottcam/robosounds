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
#include "lensdb.h"
#include "web_page.h"

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

static const char *CONFIG_PATH = "/slate.json";
static const char *MYLENSES_PATH = "/mylenses.json";  // the phone's "My lenses" library
static const size_t MAX_MY_LENSES = 150;
static const uint32_t HOLD_FOR_EDIT_MS = 3000;
// On the slate page, a press this long (but under HOLD_FOR_EDIT_MS) is "next take".
static const uint32_t HOLD_FOR_TAKE_MS = 1000;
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
static bool awakeMode = false;   // tap-to-change-page: light sleep in loop()
static bool routesAdded = false;
static bool pageOpened = false;  // the phone has loaded the edit page
static String editSsid, editPass;
static int shownStatus = -1;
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
  config["tap"] = "double";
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
      "A short press flips between Lens, Cast, Crew, Notes and the insert "
      "slate. On the slate, hold the button for 1 second for the next take.";
  config["slatePage"] = true;
  JsonObject slate = config["slate"].to<JsonObject>();
  slate["production"] = "PRODUCTION";
  slate["roll"] = "A001";
  slate["scene"] = "1";
  slate["take"] = 1;
  slate["director"] = "";
  slate["dop"] = "";
  slate["cam"] = "A";
  slate["date"] = "";
  slate["fps"] = "25";
  slate["intExt"] = "INT";
  slate["dayNight"] = "DAY";
  slate["sound"] = "SYNC";
  slate["showIntExt"] = true;
  slate["showDayNight"] = true;
  slate["showSound"] = true;
  slate["showFps"] = true;
}

// Keeps only one of the allowed words ("" if none matches).
static const char *oneOf(const char *v, const char *a, const char *b) {
  if (v && strcmp(v, a) == 0) return a;
  if (v && strcmp(v, b) == 0) return b;
  return "";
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
  String tap = in["tap"] | "double";
  out["tap"] = (tap == "off" || tap == "single") ? tap : String("double");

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

  out["slatePage"] = in["slatePage"] | true;
  JsonObject si = in["slate"];
  JsonObject so = out["slate"].to<JsonObject>();
  so["production"] = clip(si["production"] | "", MAX_FIELD_CHARS);
  so["roll"] = clip(si["roll"] | "", 8);
  so["scene"] = clip(si["scene"] | "", 8);
  int take = si["take"] | 1;
  so["take"] = take < 1 ? 1 : take > 999 ? 999 : take;
  so["director"] = clip(si["director"] | "", 32);
  so["dop"] = clip(si["dop"] | "", 32);
  so["cam"] = clip(si["cam"] | "", 3);
  so["date"] = clip(si["date"] | "", 16);
  so["fps"] = clip(si["fps"] | "", 8);
  so["intExt"] = oneOf(si["intExt"].as<const char *>(), "INT", "EXT");
  so["dayNight"] = oneOf(si["dayNight"].as<const char *>(), "DAY", "NIGHT");
  so["sound"] = oneOf(si["sound"].as<const char *>(), "SYNC", "MOS");
  so["showIntExt"] = si["showIntExt"] | true;
  so["showDayNight"] = si["showDayNight"] | true;
  so["showSound"] = si["showSound"] | true;
  so["showFps"] = si["showFps"] | true;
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

// 0 = button only, 1 = single tap, 2 = double tap changes page.
static int tapMode() {
  if (!boardHasTouch()) return 0;
  String t = config["tap"] | "double";
  return t == "off" ? 0 : t == "single" ? 1 : 2;
}

static uint8_t pageAfter(uint8_t page) {
  do {
    page = (page + 1) % PAGE_COUNT;
  } while (!pageEnabled(page, config));
  return page;
}

static void nextPage() {
  currentPage = pageAfter(currentPage);
  Serial.printf("[slate] showing page %d\n", currentPage);
  showPage(currentPage);
}

static void goToSleep() {
  WiFi.mode(WIFI_OFF);
  boardSleep();
}

static bool buttonDown() { return digitalRead(boardButtonPin()) == LOW; }

static void startEditMode();

enum Press { PRESS_SHORT, PRESS_TAKE, PRESS_EDIT };

// Waits for the button to be let go (or held long enough for edit mode) and
// says how long it was held.
static Press readPress() {
  uint32_t start = millis();
  while (buttonDown()) {
    if (millis() - start >= HOLD_FOR_EDIT_MS) return PRESS_EDIT;
    delay(10);
  }
  return millis() - start >= HOLD_FOR_TAKE_MS ? PRESS_TAKE : PRESS_SHORT;
}

// Next take on the insert slate, saved so it survives power-off.
static void nextTake() {
  JsonObject slate = config["slate"];
  if (slate.isNull()) slate = config["slate"].to<JsonObject>();
  int take = slate["take"] | 0;
  slate["take"] = take >= 999 ? 1 : take + 1;
  saveConfig();
  Serial.printf("[slate] take %d\n", (int)(slate["take"] | 1));
  showPage(PAGE_SLATE);
}

// Handles a button press on the page screens. Returns false if it started
// edit mode.
static bool handlePress() {
  Press p = readPress();
  if (p == PRESS_EDIT) {
    startEditMode();
    return false;
  }
  if (p == PRESS_TAKE && currentPage == PAGE_SLATE) nextTake();
  else nextPage();
  return true;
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

// 0 = waiting for phone, 1 = phone connected, 2 = edit page open.
static int editStatus() {
  if (WiFi.softAPgetStationNum() == 0) {
    pageOpened = false;
    return 0;
  }
  return pageOpened ? 2 : 1;
}

static void showEditScreen() {
  static const char *STATUS[] = {"Waiting for phone...", "Phone connected", "Editing on phone"};
  shownStatus = editStatus();
  gfx::begin(framebuffer, config["flip"] | false, config["invert"] | false);
  renderEditScreen(editSsid.c_str(), editPass.c_str(), STATUS[shownStatus], shownStatus > 0);
  boardShow(framebuffer);
}

static void finishEditMode(bool saved) {
  server.stop();
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  if (saved) currentPage = PAGE_LENS;
  showFirstRunHint = false;
  editMode = false;
  showPage(currentPage);
  if (tapMode()) {
    awakeMode = true;  // back to the tap loop
    return;
  }
  goToSleep();
}

static void handleRoot() {
  lastActivityAt = millis();
  pageOpened = true;
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html", WEB_PAGE);
}

// "My lenses": the user's own lens library, kept on the slate. The phone
// reads it and writes the whole list back.
static void handleMyLensesGet() {
  lastActivityAt = millis();
  server.sendHeader("Cache-Control", "no-store");
  File f = LittleFS.open(MYLENSES_PATH, "r");
  if (!f) {
    server.send(200, "application/json", "{\"lenses\":[]}");
    return;
  }
  server.streamFile(f, "application/json");
  f.close();
}

static void handleMyLensesPost() {
  lastActivityAt = millis();
  JsonDocument in;
  if (deserializeJson(in, server.arg("plain")) || !in["lenses"].is<JsonArray>()) {
    server.send(400, "text/plain", "Could not read the lens list.");
    return;
  }
  // Keep only known fields, with length limits, as for the slate's settings.
  JsonDocument out;
  JsonArray list = out["lenses"].to<JsonArray>();
  for (JsonObject l : in["lenses"].as<JsonArray>()) {
    if (list.size() >= MAX_MY_LENSES) break;
    String name = clip(l["name"] | "", 48);
    if (!name.length()) continue;
    JsonObject o = list.add<JsonObject>();
    o["name"] = name;
    o["serial"] = clip(l["serial"] | "", 16);
    o["maker"] = clip(l["maker"] | "", 24);
    o["f"] = clip(l["f"] | "", 12);
    o["t"] = clip(l["t"] | "", 8);
    o["cf"] = clip(l["cf"] | "", 14);
    o["d"] = clip(l["d"] | "", 10);
  }
  File f = LittleFS.open(MYLENSES_PATH, "w");
  if (!f || serializeJson(out, f) == 0) {
    if (f) f.close();
    server.send(500, "text/plain", "Could not save to flash.");
    return;
  }
  f.close();
  server.send(200, "text/plain", "Saved");
}

// The lens database (from CamTag, see lensdb.h), sent gzipped: the phone's
// browser unpacks it.
static void handleLensDb() {
  lastActivityAt = millis();
  server.sendHeader("Content-Encoding", "gzip");
  server.sendHeader("Cache-Control", "max-age=86400");
  server.send_P(200, "application/json", (const char *)LENSDB_GZ, LENSDB_GZ_LEN);
}

static void handleData() {
  lastActivityAt = millis();
  pageOpened = true;
  JsonDocument reply = config;
  reply["hasTouch"] = boardHasTouch();  // the page shows tap options only then
  String out;
  serializeJson(reply, out);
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
  awakeMode = false;
  saveDone = false;
  pageOpened = false;
  editSsid = apName();
  editPass = apPassword();

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1),
                    IPAddress(255, 255, 255, 0));
  WiFi.softAP(editSsid.c_str(), editPass.c_str());
  dns.start(53, "*", IPAddress(192, 168, 4, 1));

  if (!routesAdded) {
    server.on("/", HTTP_GET, handleRoot);
    server.on("/data", HTTP_GET, handleData);
    server.on("/lensdb.json", HTTP_GET, handleLensDb);
    server.on("/mylenses", HTTP_GET, handleMyLensesGet);
    server.on("/mylenses", HTTP_POST, handleMyLensesPost);
    server.on("/save", HTTP_POST, handleSave);
    server.onNotFound(handleRedirect);
    routesAdded = true;
  }
  server.begin();
  showEditScreen();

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
#if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  // On battery no computer reads the messages: never wait long for one.
  Serial.setTxTimeoutMs(10);
#endif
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

  if (!pageEnabled(currentPage, config)) currentPage = PAGE_LENS;
  if (wokeByButton) {
    if (!handlePress()) return;  // edit mode: loop() runs the web server
  } else {
    currentPage = PAGE_LENS;  // fresh power-on or reset
    Serial.printf("[slate] showing page %d\n", currentPage);
    showPage(currentPage);
  }
  if (tapMode()) {
    awakeMode = true;  // loop() light-sleeps and waits for taps
    return;
  }
  goToSleep();
}

// Tap-to-change-page mode: light sleep until the screen or button is used.
static void tapLoop() {
  BoardEvent ev = boardLightSleep();
  if (ev == EVENT_BUTTON) {
    if (!handlePress()) return;
  } else if (ev == EVENT_TOUCH) {
    if (tapMode() == 1 || boardSecondTap()) nextPage();
  }
  boardWaitTouchIdle();
}

void loop() {
  if (!editMode) {
    if (awakeMode) tapLoop();
    else goToSleep();
    return;
  }

  dns.processNextRequest();
  server.handleClient();

  // Update the status line when the phone connects, opens the page, or leaves.
  if (editStatus() != shownStatus) showEditScreen();

  if (saveDone) {
    delay(300);  // let the "Saved" response reach the phone
    finishEditMode(true);
    return;
  }

  if (!buttonDown()) buttonArmed = true;
  if (buttonArmed && buttonDown()) {
    delay(30);
    if (buttonDown()) {
      finishEditMode(false);
      boardWaitTouchIdle();
      while (buttonDown()) delay(10);  // don't count this press again
      return;
    }
  }

  if (millis() - lastActivityAt > EDIT_TIMEOUT_MS ||
      millis() - editStartedAt > 3 * EDIT_TIMEOUT_MS) {
    finishEditMode(false);
  }
  delay(2);
}
