#include "render.h"

#include <stdio.h>
#include <string.h>

#include "gfx.h"

// Fonts that come with the LilyGo library. FiraSans also has Latin-1
// characters such as ¼ ½ ¾ Ø and accented letters; the Roboto fonts are
// plain ASCII.
#include "fonts/firasans.h"
#include "fonts/roboto12.h"
#include "fonts/roboto18.h"
#include "fonts/roboto32.h"

using namespace gfx;

static const GFXfont *BODY = &FiraSans;
static const GFXfont *SMALL = &Roboto12;

static const char *PAGE_NAMES[PAGE_COUNT] = {"LENS", "CAST", "CREW", "NOTES", "SLATE"};

// Layout (portrait, 540 x 960)
static const int HEADER_H = 58;
static const int MARGIN = 10;
static const int CONTENT_W = W - 2 * MARGIN;
static const int BODY_TOP = HEADER_H + 16;
static const int FOOTER_Y = 912;

// ---------------------------------------------------------------------------

bool pageEnabled(uint8_t page, JsonDocument &config) {
  if (page >= PAGE_COUNT) return false;
  if (page == PAGE_SLATE) return config["slatePage"] | true;
  return true;
}

static void drawTabs(uint8_t active, JsonDocument &config) {
  uint8_t shown[PAGE_COUNT];
  uint8_t n = 0;
  for (uint8_t i = 0; i < PAGE_COUNT; i++)
    if (pageEnabled(i, config)) shown[n++] = i;
  const int tabW = W / n;
  // Five tabs don't fit in the usual font.
  const GFXfont *tf = tf;
  for (uint8_t t = 0; t < n; t++)
    if (textWidth(tf, PAGE_NAMES[shown[t]]) > tabW - 12) tf = SMALL;
  for (uint8_t t = 0; t < n; t++) {
    uint8_t i = shown[t];
    int x = t * tabW;
    int base = centredBaseline(tf, 0, HEADER_H);
    if (i == active) {
      fillRect(x, 0, tabW, HEADER_H, BLACK);
      textCentered(tf, PAGE_NAMES[i], x + tabW / 2, base, WHITE);
    } else {
      textCentered(tf, PAGE_NAMES[i], x + tabW / 2, base, DARK);
    }
  }
  hline(0, HEADER_H, W, 3);
}

static void drawFooter(const char *battery, bool hint) {
  hline(0, FOOTER_Y, W, 2);
  int base = FOOTER_Y + 34;
  if (hint) text(SMALL, "Hold button 3 s to edit", MARGIN, base, DARK);
  textRight(SMALL, battery, W - MARGIN, base);
}

static void emptyMessage(const char *what) {
  char msg[64];
  snprintf(msg, sizeof(msg), "No %s yet.", what);
  textCentered(BODY, msg, W / 2, 440);
  textCentered(SMALL, "Hold the button for 3 seconds to edit.", W / 2, 490, DARK);
}

static void cellText(const GFXfont *f, const char *s, int x, int w, int top, int h) {
  char buf[48];
  fit(f, s, w - 10, buf, sizeof(buf));
  textCentered(f, buf, x + w / 2, centredBaseline(f, top, h));
}

static void cellText(const char *s, int x, int w, int top, int h) {
  cellText(BODY, s, x, w, top, h);
}

// ---------------------------------------------------------------------------
// Lens chart: a table like a printed lens card.
//
//   +-----------------------------+
//   |     Zero Optiks Leica R     |
//   +-------+-----+--------+------+
//   | LENS  | T/S |  C/F   |  Ø   |
//   +-------+-----+--------+      |
//   | 19mm  | T3  |   1'   | 95mm |   <- Ø is one merged cell when every
//   | ...   |     |        |      |      lens has the same front diameter
//   +-------+-----+--------+------+
// ---------------------------------------------------------------------------

static void drawLensPage(JsonDocument &cfg) {
  JsonArray lenses = cfg["lenses"].as<JsonArray>();
  const int n = lenses.size();

  const int top = BODY_TOP;
  const int titleH = 66;
  const int headH = 54;
  const int rowsTop = top + titleH + headH;
  const int avail = FOOTER_Y - 16 - rowsTop;
  const int rowH = n > 0 ? (avail / n < 66 ? avail / n : 66) : 0;

  // Diameter column: hidden if nobody filled it in, merged if all the same.
  bool anyDia = false, sameDia = true;
  const char *firstDia = nullptr;
  for (JsonObject l : lenses) {
    const char *d = l["d"] | "";
    if (*d) anyDia = true;
    if (!firstDia) firstDia = d;
    else if (strcmp(firstDia, d) != 0) sameDia = false;
  }
  const bool merged = anyDia && sameDia && n > 1;
  const int cols = anyDia ? 4 : 3;
  static const char *heads[4] = {"LENS", "T/S", "C/F", "\xC3\x98"};  // Ø
  static const char *keys[4] = {"f", "t", "cf", "d"};

  // Column widths: widest content + padding, spare space shared out evenly.
  int colW[4] = {0, 0, 0, 0};
  int total = 0;
  for (int c = 0; c < cols; c++) {
    int need = textWidth(BODY, heads[c]);
    for (JsonObject l : lenses) {
      int w = textWidth(BODY, l[keys[c]] | "");
      if (w > need) need = w;
    }
    colW[c] = need + 16;
    total += colW[c];
  }
  if (total <= CONTENT_W) {
    int extra = CONTENT_W - total;
    for (int c = 0; c < cols; c++) colW[c] += extra / cols;
    colW[cols - 1] += extra % cols;
  } else {
    int used = 0;
    for (int c = 0; c < cols; c++) {
      colW[c] = colW[c] * CONTENT_W / total;
      used += colW[c];
    }
    colW[cols - 1] += CONTENT_W - used;
  }
  int colX[5];
  colX[0] = MARGIN;
  for (int c = 0; c < cols; c++) colX[c + 1] = colX[c] + colW[c];

  const int bottom = rowsTop + n * rowH;

  // Title row
  char title[64];
  fit(BODY, cfg["set"] | "", CONTENT_W - 24, title, sizeof(title));
  textCentered(BODY, title, W / 2, centredBaseline(BODY, top, titleH));
  hline(MARGIN, top + titleH, CONTENT_W, 2);

  // Header row
  for (int c = 0; c < cols; c++) cellText(heads[c], colX[c], colW[c], top + titleH, headH);
  hline(MARGIN, rowsTop, CONTENT_W, 2);

  // Rows
  int i = 0;
  for (JsonObject l : lenses) {
    int y = rowsTop + i * rowH;
    for (int c = 0; c < cols; c++) {
      if (c == 3 && merged) continue;
      cellText(l[keys[c]] | "", colX[c], colW[c], y, rowH);
    }
    if (i < n - 1) {
      int lineW = (merged ? colX[3] : colX[cols]) - MARGIN;
      hline(MARGIN, y + rowH - 1, lineW, 2);
    }
    i++;
  }
  if (merged) cellText(firstDia, colX[3], colW[3], rowsTop, n * rowH);

  // Grid
  for (int c = 1; c < cols; c++) vline(colX[c] - 1, top + titleH, bottom - top - titleH, 2);
  frame(MARGIN, top, CONTENT_W, bottom - top + 2, 3);

  if (n == 0) emptyMessage("lenses");
}

// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Cast list ("runs and rides"): a table like a printed cast card.
//
//   +----+-------------+------------------+
//   | ID |  Character  |       Cast       |   <- grey header
//   +----+-------------+------------------+
//   | 2  | SAMANTHA    | Actor Name       |
//   +----+-------------+------------------+
//                                              <- a gap entry splits groups
//   +----+-------------+------------------+      (e.g. who's in which car)
//   | 1  | SAM         | Actor Name       |
//   +----+-------------+------------------+
// ---------------------------------------------------------------------------

// Splits s into at most two lines that fit maxW (breaking at a space).
// Returns the number of lines used.
static int wrapTwo(const GFXfont *f, const char *s, int maxW, char *l1, char *l2, size_t size) {
  l2[0] = 0;
  if (textWidth(f, s) <= maxW) {
    snprintf(l1, size, "%s", s);
    return 1;
  }
  // Last space where the first part still fits.
  int best = -1;
  char tmp[96];
  for (int i = 0; s[i]; i++) {
    if (s[i] != ' ') continue;
    snprintf(tmp, sizeof(tmp), "%.*s", i, s);
    if (textWidth(f, tmp) <= maxW) best = i;
  }
  if (best < 0) {  // even the first word is too wide: break there anyway
    const char *sp = strchr(s, ' ');
    if (!sp) {
      fit(f, s, maxW, l1, size);
      return 1;
    }
    best = sp - s;
  }
  snprintf(tmp, sizeof(tmp), "%.*s", best, s);
  fit(f, tmp, maxW, l1, size);
  fit(f, s + best + 1, maxW, l2, size);
  return 2;
}

static void cellLeft(const GFXfont *f, const char *s, int x, int w, int top, int h) {
  char l1[64], l2[64];
  int lines = wrapTwo(f, s, w - 16, l1, l2, sizeof(l1));
  if (lines == 1) {
    text(f, l1, x + 8, centredBaseline(f, top, h));
  } else {
    int lineH = f->ascender + 6;
    text(f, l1, x + 8, centredBaseline(f, top, h) - lineH / 2);
    text(f, l2, x + 8, centredBaseline(f, top, h) + lineH / 2);
  }
}

static void drawCastPage(JsonDocument &cfg) {
  JsonArray cast = cfg["cast"].as<JsonArray>();
  int people = 0, gaps = 0;
  for (JsonObject c : cast) (c["gap"] | false) ? gaps++ : people++;
  if (people == 0) {
    emptyMessage("cast");
    return;
  }

  const int top = BODY_TOP;
  const int headH = 54;
  const int gapH = 18;

  // ID column sized to its contents. The two name columns are sized so the
  // widest single word in each always fits (longer names wrap), then any
  // spare width is shared in proportion to the full names.
  const GFXfont *f = BODY;
  auto widestWord = [&](const char *s) {
    int best = 0;
    char word[64];
    while (*s) {
      while (*s == ' ') s++;
      int n = 0;
      while (s[n] && s[n] != ' ' && n < 63) n++;
      snprintf(word, sizeof(word), "%.*s", n, s);
      int w = textWidth(f, word);
      if (w > best) best = w;
      s += n;
    }
    return best;
  };
  int idW, charMin, castMin, charFull, castFull, rest;
  const int pad = 16;  // matches the 8 px either side used by cellLeft()
  auto measure = [&]() {
    idW = textWidth(f, "ID");
    charMin = textWidth(f, "Character"); castMin = textWidth(f, "Cast");
    charFull = charMin; castFull = castMin;
    for (JsonObject c : cast) {
      const char *id = c["id"] | "";
      const char *ch = c["character"] | "";
      const char *ac = c["actor"] | "";
      int w = textWidth(f, id);
      if (w > idW) idW = w;
      if ((w = widestWord(ch)) > charMin) charMin = w;
      if ((w = widestWord(ac)) > castMin) castMin = w;
      if ((w = textWidth(f, ch)) > charFull) charFull = w;
      if ((w = textWidth(f, ac)) > castFull) castFull = w;
    }
    idW += 20;
    rest = CONTENT_W - idW;
  };
  // Font choice, in order of preference: everything on one line in the
  // normal font; everything on one line in Roboto; normal font with wrapping;
  // Roboto with wrapping.
  auto oneLine = [&]() { return charFull + castFull + 2 * pad <= rest; };
  auto wrapped = [&]() { return charMin + castMin + 2 * pad <= rest; };
  measure();
  if (!oneLine()) {
    f = &Roboto18;
    measure();
    if (!oneLine()) {
      f = BODY;
      measure();
      if (!wrapped()) {
        f = &Roboto18;
        measure();
      }
    }
  }
  int charW, castW;
  if (charMin + castMin + 2 * pad <= rest) {
    charW = charMin + pad;
    castW = castMin + pad;
    int spare = rest - charW - castW;
    int wantChar = charFull + pad - charW, wantCast = castFull + pad - castW;
    if (wantChar < 0) wantChar = 0;
    if (wantCast < 0) wantCast = 0;
    if (wantChar + wantCast <= spare) {
      charW += wantChar;  // everything fits on one line
    } else if (wantChar + wantCast > 0) {
      charW += spare * wantChar / (wantChar + wantCast);
    }
  } else {
    charW = rest * (charMin + pad) / (charMin + castMin + 2 * pad);
  }
  castW = rest - charW;
  (void)castW;
  const int x0 = MARGIN, x1 = x0 + idW, x2 = x1 + charW, x3 = MARGIN + CONTENT_W;

  // Row heights: names that don't fit wrap onto a second line.
  char l1[64], l2[64];
  int twoLineRows = 0;
  for (JsonObject c : cast) {
    if (c["gap"] | false) continue;
    int a = wrapTwo(f, c["character"] | "", charW - 16, l1, l2, sizeof(l1));
    int b = wrapTwo(f, c["actor"] | "", x3 - x2 - 16, l1, l2, sizeof(l1));
    if (a > 1 || b > 1) twoLineRows++;
  }
  const int avail = FOOTER_Y - 16 - top - headH - gaps * gapH;
  int rowH = 66, tallH = 100;
  int needed = (people - twoLineRows) * rowH + twoLineRows * tallH;
  if (needed > avail) {  // squeeze everything proportionally
    rowH = rowH * avail / needed;
    tallH = tallH * avail / needed;
  }

  // Header
  fillRect(x0, top, CONTENT_W, headH, LIGHT);
  cellText(f, "ID", x0, idW, top, headH);
  cellText(f, "Character", x1, charW, top, headH);
  cellText(f, "Cast", x2, x3 - x2, top, headH);

  // Each run of rows between gaps is drawn as its own boxed block.
  int y = top + headH;
  int blockTop = top;
  auto closeBlock = [&](int bottom) {
    if (bottom <= blockTop) return;
    frame(x0, blockTop, CONTENT_W, bottom - blockTop + 2, 2);
    vline(x1 - 1, blockTop, bottom - blockTop, 2);
    vline(x2 - 1, blockTop, bottom - blockTop, 2);
  };
  hline(x0, y, CONTENT_W, 2);

  for (JsonObject c : cast) {
    if (c["gap"] | false) {
      closeBlock(y);
      y += gapH;
      blockTop = y;
      continue;
    }
    int a = wrapTwo(f, c["character"] | "", charW - 16, l1, l2, sizeof(l1));
    int b = wrapTwo(f, c["actor"] | "", x3 - x2 - 16, l1, l2, sizeof(l1));
    int h = (a > 1 || b > 1) ? tallH : rowH;
    if (y > blockTop) hline(x0, y, CONTENT_W, 2);
    cellText(f, c["id"] | "", x0, idW, y, h);
    cellLeft(f, c["character"] | "", x1, charW, y, h);
    cellLeft(f, c["actor"] | "", x2, x3 - x2, y, h);
    y += h;
  }
  closeBlock(y);
}

// ---------------------------------------------------------------------------

static void drawCrewPage(JsonDocument &cfg) {
  JsonArray crew = cfg["crew"].as<JsonArray>();
  const int n = crew.size();
  if (n == 0) {
    emptyMessage("crew");
    return;
  }
  int rowH = (FOOTER_Y - 16 - BODY_TOP) / n;
  if (rowH > 92) rowH = 92;

  int i = 0;
  for (JsonObject c : crew) {
    // Line 1: ROLE (small, grey) ............ phone
    // Line 2: Name (large, full width)
    int top = BODY_TOP + i * rowH;
    int line1 = top + rowH * 36 / 100;
    int line2 = top + rowH - 14;

    const char *phone = c["phone"] | "";
    int phoneW = textWidth(&Roboto18, phone);
    textRight(&Roboto18, phone, W - MARGIN, line1, DARK);

    char role[40];
    fit(SMALL, c["role"] | "", CONTENT_W - phoneW - 20, role, sizeof(role));
    for (char *p = role; *p; p++)
      if (*p >= 'a' && *p <= 'z') *p -= 32;
    text(SMALL, role, MARGIN, line1, DARK);

    char name[64];
    fit(BODY, c["name"] | "", CONTENT_W, name, sizeof(name));
    text(BODY, name, MARGIN, line2);

    if (i < n - 1) hline(MARGIN, top + rowH - 1, CONTENT_W, 1, MID);
    i++;
  }
}

// ---------------------------------------------------------------------------

static void drawNotesPage(JsonDocument &cfg) {
  const char *notes = cfg["notes"] | "";
  if (!*notes) {
    emptyMessage("notes");
    return;
  }
  const int lineH = BODY->advance_y;
  const int lastBaseline = FOOTER_Y - 18;
  int y = BODY_TOP + BODY->ascender;

  char line[512] = "";
  char candidate[512];
  const char *p = notes;

  auto flush = [&]() {
    if (y <= lastBaseline) text(BODY, line, MARGIN, y);
    y += lineH;
    line[0] = 0;
  };

  while (*p && y <= lastBaseline) {
    if (*p == '\n') {
      if (line[0]) flush();
      else y += lineH / 2;  // blank line = half-height gap
      p++;
      continue;
    }
    if (*p == ' ') {
      p++;
      continue;
    }
    // Next word
    const char *start = p;
    while (*p && *p != ' ' && *p != '\n') p++;
    int len = p - start;
    if (len > 200) len = 200;

    snprintf(candidate, sizeof(candidate), "%s%s%.*s", line, line[0] ? " " : "", len, start);
    if (textWidth(BODY, candidate) <= CONTENT_W || !line[0]) {
      strncpy(line, candidate, sizeof(line) - 1);
      line[sizeof(line) - 1] = 0;
    } else {
      flush();
      snprintf(line, sizeof(line), "%.*s", len, start);
    }
  }
  if (line[0]) flush();
}

// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Insert slate: landscape, 960 x 540, laid out like a clapperboard.

static const int SW = LW, SH = LH;
static const int LINE = 3;

// A cell with a small label in the top-left corner.
static void slateLabel(const char *label, int x, int y) {
  text(SMALL, label, x + 12, y + 28, DARK);
}

// Draws `value` centred in the box, as big as fits: up to 3x Roboto32, in
// half steps.
static void bigValue(const char *value, int x, int y, int w, int h) {
  if (!value || !*value) return;
  const GFXfont *f = &Roboto32;
  int half = 6;  // size in halves: 6 = 3x
  while (half > 2 && textWidthScaled(f, value, half, 2) > w - 24) half--;
  char shown[48];
  fit(f, value, w - 24, shown, sizeof(shown));
  const char *s = half > 2 ? value : shown;
  int capH = f->ascender * 72 / 100 * half / 2;
  int base = y + (h + capH) / 2;
  // Centre the ink itself: a "1" has lots of space on its left.
  int l, r;
  inkSpan(f, s, l, r);
  l = l * half / 2;
  r = r * half / 2;
  textScaled(f, s, x + (w - (r - l)) / 2 - l, base, half, 2);
}

static const GFXfont *biggestThatFits(const GFXfont *const *fonts, int count,
                                      const char *const *texts, int ntexts, int maxW) {
  for (int i = 0; i < count; i++) {
    bool ok = true;
    for (int j = 0; j < ntexts; j++)
      if (textWidth(fonts[i], texts[j]) > maxW) ok = false;
    if (ok) return fonts[i];
  }
  return fonts[count - 1];
}

// A value under a label in a small cell, in the biggest font that fits.
static void smallValue(const char *value, int x, int y, int w, int h, bool large = false) {
  if (!value || !*value) return;
  static const GFXfont *const fonts[] = {&Roboto32, &FiraSans, &Roboto18};
  const GFXfont *f = biggestThatFits(large ? fonts : fonts + 1, large ? 3 : 2, &value, 1, w - 24);
  char shown[64];
  fit(f, value, w - 24, shown, sizeof(shown));
  const int labelH = 34;
  textCentered(f, shown, x + w / 2, centredBaseline(f, y + labelH, h - labelH - 4));
}

// Options side by side; the chosen one is drawn white on black.
static void choice(const char *const *options, int count, const char *chosen, int x, int y,
                   int w, int h) {
  int ow = w / count;
  static const GFXfont *const fonts[] = {&Roboto32, &FiraSans, &Roboto18};
  const GFXfont *f = biggestThatFits(fonts, 3, options, count, ow - 20);
  for (int i = 0; i < count; i++) {
    int ox = x + i * ow;
    bool on = chosen && strcmp(chosen, options[i]) == 0;
    if (on) fillRect(ox + 6, y + 8, ow - 12, h - 16, BLACK);
    textCentered(f, options[i], ox + ow / 2, centredBaseline(f, y, h), on ? WHITE : DARK);
  }
}

static void drawSlatePage(JsonDocument &config) {
  JsonObject s = config["slate"];
  setLandscape(true);
  clear();

  // Title band
  const int titleH = 80;
  fillRect(0, 0, SW, titleH, BLACK);
  const char *prod = s["production"] | "";
  char title[96];
  fit(&Roboto32, *prod ? prod : "PRODUCTION", SW - 40, title, sizeof(title));
  textCentered(&Roboto32, title, SW / 2, centredBaseline(&Roboto32, 0, titleH), WHITE);

  // ROLL | SCENE | TAKE
  // Which of INT/EXT, DAY/NIGHT, SYNC/MOS are wanted. With none, the bottom
  // row goes: FPS moves up next to the date and the big numbers get taller.
  const bool showIE = s["showIntExt"] | true;
  const bool showDN = s["showDayNight"] | true;
  const bool showSnd = s["showSound"] | true;
  const bool showFps = s["showFps"] | true;
  const bool lowRow = showIE || showDN || showSnd;
  const int bigTop = titleH, bigH = lowRow ? 260 : 310;
  const int c1 = 300, c2 = 660;  // column edges
  char take[8];
  int t = s["take"] | 1;
  snprintf(take, sizeof(take), "%d", t);
  slateLabel("ROLL", 0, bigTop);
  slateLabel("SCENE", c1, bigTop);
  slateLabel("TAKE", c2, bigTop);
  bigValue(s["roll"] | "", 0, bigTop + 24, c1, bigH - 24);
  bigValue(s["scene"] | "", c1, bigTop + 24, c2 - c1, bigH - 24);
  bigValue(take, c2, bigTop + 24, SW - c2, bigH - 24);
  vline(c1, bigTop, bigH, LINE);
  vline(c2, bigTop, bigH, LINE);

  // DIRECTOR | DOP | CAM | DATE   (and FPS when there's no bottom row)
  const int midTop = bigTop + bigH, midH = lowRow ? 106 : SH - midTop;
  hline(0, midTop, SW, LINE);
  const char *fps = showFps ? (s["fps"] | "") : "";
  if (lowRow || !showFps) {
    const int d1 = 320, d2 = 620, d3 = 720;
    slateLabel("DIRECTOR", 0, midTop);
    slateLabel("DOP", d1, midTop);
    slateLabel("CAM", d2, midTop);
    slateLabel("DATE", d3, midTop);
    smallValue(s["director"] | "", 0, midTop, d1, midH);
    smallValue(s["dop"] | "", d1, midTop, d2 - d1, midH);
    smallValue(s["cam"] | "", d2, midTop, d3 - d2, midH, true);
    smallValue(s["date"] | "", d3, midTop, SW - d3, midH);
    vline(d1, midTop, midH, LINE);
    vline(d2, midTop, midH, LINE);
    vline(d3, midTop, midH, LINE);
  } else {
    const int d1 = 250, d2 = 490, d3 = 580, d4 = 690;
    slateLabel("DIRECTOR", 0, midTop);
    slateLabel("DOP", d1, midTop);
    slateLabel("CAM", d2, midTop);
    slateLabel("FPS", d3, midTop);
    slateLabel("DATE", d4, midTop);
    smallValue(s["director"] | "", 0, midTop, d1, midH);
    smallValue(s["dop"] | "", d1, midTop, d2 - d1, midH);
    smallValue(s["cam"] | "", d2, midTop, d3 - d2, midH, true);
    smallValue(fps, d3, midTop, d4 - d3, midH, true);
    smallValue(s["date"] | "", d4, midTop, SW - d4, midH);
    vline(d1, midTop, midH, LINE);
    vline(d2, midTop, midH, LINE);
    vline(d3, midTop, midH, LINE);
    vline(d4, midTop, midH, LINE);
    frame(0, 0, SW, SH, LINE);
    return;
  }

  if (!lowRow) {  // nothing for a bottom row
    frame(0, 0, SW, SH, LINE);
    return;
  }

  // INT EXT | DAY NIGHT | SYNC MOS | 25 FPS: the chosen groups share the
  // space left of the FPS cell.
  const int lowTop = midTop + midH, lowH = SH - lowTop;
  hline(0, lowTop, SW, LINE);
  const int e3 = showFps ? 780 : SW;  // FPS cell on the right, if wanted
  static const char *const intExt[] = {"INT", "EXT"};
  static const char *const dayNight[] = {"DAY", "NIGHT"};
  static const char *const sound[] = {"SYNC", "MOS"};
  struct Group { bool on; const char *const *opts; const char *key; int weight; };
  const Group groups[] = {{showIE, intExt, "intExt", 220},
                          {showDN, dayNight, "dayNight", 300},
                          {showSnd, sound, "sound", 260}};
  int total = 0;
  for (const Group &g : groups) if (g.on) total += g.weight;
  int gx = 0;
  for (const Group &g : groups) {
    if (!g.on) continue;
    int gw = e3 * g.weight / total;
    choice(g.opts, 2, s[g.key] | "", gx, lowTop, gw, lowH);
    gx += gw;
    if (gx < SW - LINE) vline(gx, lowTop, lowH, LINE);
  }
  if (showFps && *fps) {
    char f[24];
    snprintf(f, sizeof(f), "%s FPS", fps);
    static const GFXfont *const fonts[] = {&Roboto32, &FiraSans, &Roboto18};
    const int maxW = SW - e3 - 20;
    const char *txt = f;
    const GFXfont *ff = biggestThatFits(fonts, 3, &txt, 1, maxW);
    if (textWidth(ff, f) > maxW) {  // e.g. 23.976: just the number
      txt = fps;
      ff = biggestThatFits(fonts, 3, &txt, 1, maxW);
    }
    char shown[24];
    fit(ff, txt, maxW, shown, sizeof(shown));
    textCentered(ff, shown, (e3 + SW) / 2, centredBaseline(ff, lowTop, lowH));
  }

  frame(0, 0, SW, SH, LINE);
}

void renderPage(uint8_t page, JsonDocument &config, const char *battery, bool firstRunHint) {
  if (page == PAGE_SLATE) {
    drawSlatePage(config);  // full screen: no tabs or footer
    return;
  }
  setLandscape(false);
  clear();
  drawTabs(page, config);
  switch (page) {
    case PAGE_LENS: drawLensPage(config); break;
    case PAGE_CAST: drawCastPage(config); break;
    case PAGE_CREW: drawCrewPage(config); break;
    default: drawNotesPage(config); break;
  }
  drawFooter(battery, firstRunHint);
}

// Wi-Fi symbol: a dot and three arcs opening upwards, bottom point at (cx, cy).
// Waiting: only the dot and first arc are solid, the outer arcs pale.
static void drawWifiIcon(int cx, int cy, bool connected) {
  const int rings[4][2] = {{0, 6}, {13, 19}, {25, 31}, {37, 43}};
  for (int y = cy - 44; y <= cy; y++) {
    for (int x = cx - 44; x <= cx + 44; x++) {
      int dx = x - cx, dy = cy - y;
      int r2 = dx * dx + dy * dy;
      for (int i = 0; i < 4; i++) {
        bool inRing = r2 >= rings[i][0] * rings[i][0] && r2 <= rings[i][1] * rings[i][1];
        bool inWedge = i == 0 || (dy > 0 && (dx < 0 ? -dx : dx) <= dy);  // +/-45 deg
        if (inRing && inWedge) pixel(x, y, (connected || i < 2) ? BLACK : LIGHT);
      }
    }
  }
}

void renderEditScreen(const char *ssid, const char *password, const char *status,
                      bool connected) {
  setLandscape(false);
  clear();
  fillRect(0, 0, W, HEADER_H, BLACK);
  textCentered(&Roboto18, "EDIT MODE", W / 2, centredBaseline(&Roboto18, 0, HEADER_H), WHITE);

  int y = 140;
  text(BODY, "1. On your phone,", MARGIN + 8, y);
  y += 50;
  text(BODY, "join this Wi-Fi:", MARGIN + 8, y);

  y += 40;
  fillRect(MARGIN, y, CONTENT_W, 190, BLACK);
  textCentered(SMALL, "NETWORK", W / 2, y + 40, WHITE);
  textCentered(&Roboto32, ssid, W / 2, y + 100, WHITE);
  char pw[48];
  snprintf(pw, sizeof(pw), "password  %s", password);
  textCentered(&Roboto18, pw, W / 2, y + 160, WHITE);

  y += 260;
  text(BODY, "2. The edit page opens", MARGIN + 8, y);
  y += 50;
  text(BODY, "by itself. If not, go to:", MARGIN + 8, y);
  y += 70;
  textCentered(&Roboto32, "192.168.4.1", W / 2, y);

  // Live status: updated when the phone joins, opens the page, or leaves.
  y += 40;
  frame(MARGIN, y, CONTENT_W, 92, 2);
  drawWifiIcon(MARGIN + 60, y + 72, connected);
  text(BODY, status, MARGIN + 124, centredBaseline(BODY, y, 92));

  y += 160;
  textCentered(SMALL, "Press the button to leave without saving.", W / 2, y, DARK);
  textCentered(SMALL, "Switches off by itself after 10 minutes.", W / 2, y + 36, DARK);
}
