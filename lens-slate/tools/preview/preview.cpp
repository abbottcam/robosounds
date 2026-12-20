// Renders every screen of the slate to PGM images so the layout can be checked
// without hardware. Usage: preview <config.json> <output-dir>
#include <ArduinoJson.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "gfx.h"
#include "render.h"

static void savePgm(const std::string &path) {
  std::ofstream out(path, std::ios::binary);
  int w = gfx::width(), h = gfx::height();
  out << "P5\n" << w << " " << h << "\n255\n";
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) out.put((char)(gfx::screenPixel(x, y) * 17));
}

int main(int argc, char **argv) {
  if (argc < 3) return 1;
  std::ifstream in(argv[1]);
  std::stringstream ss;
  ss << in.rdbuf();
  JsonDocument config;
  if (deserializeJson(config, ss.str())) return 2;

  std::vector<uint8_t> fb(gfx::FB_BYTES);
  gfx::begin(fb.data(), config["flip"] | false, config["invert"] | false);
  std::string dir = argv[2];
  const char *names[] = {"lens", "cast", "crew", "notes", "slate"};
  for (int p = 0; p < PAGE_COUNT; p++) {
    renderPage(p, config, "82%", false);
    savePgm(dir + "/" + names[p] + ".pgm");
  }
  renderEditScreen("SLATE-3F2A", "40718263", "Waiting for phone...", false);
  savePgm(dir + "/edit.pgm");
  renderEditScreen("SLATE-3F2A", "40718263", "Phone connected", true);
  savePgm(dir + "/edit_connected.pgm");
  return 0;
}
