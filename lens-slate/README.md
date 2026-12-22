# Lens Slate

A DIY e-paper lens chart for the camera body, built on the **LilyGo T5 4.7" S3 E-Paper Pro**
(the version with a case and built-in battery). It also builds for the plain T5 4.7" boards.
It has five pages: **Lens**, **Cast**, **Crew**, **Notes** and an **insert slate**, and you edit everything from your phone over Wi-Fi.
You don't need an app.

![Screens](docs/screens.png)

The lens page is laid out like a printed lens card: a title row, then **LENS | T/S | C/F | Ø**.
When every lens has the same front diameter, Ø is shown once in a tall merged cell.
If you leave Ø empty, that column disappears.
Text can include ¼ ½ ¾, ' and ", so imperial close-focus marks work.

**Filling in the lens list** from the phone edit page, three ways (all can be mixed):
- type it;
- **load ARRI lens files** (.tab, from a Hi-5 / WCU-4): focal length and close focus, plus
  the T-stop if the iris is mapped;
- **pick from the lens database**: 1,563 lenses in 212 series with T-stop, close focus and
  front diameter, from [CamTag](https://github.com/Trunk-Studio-Production/camtag)'s
  database (GPL-3.0, see `third_party/camtag/`). Values already in the list are never
  overwritten: picking a lens only fills the empty fields.

**My lenses** is your own lens library, stored on the slate (it survives restarts and firmware
updates). Lenses read from ARRI lens files are saved there automatically, and **Save this list
to My lenses** stores the list as it is, typed T-stops and Ø included. They appear as "My
lenses" at the top of the lens database picker, where they can be picked again or removed.

The cast page ("runs and rides") is a table of **ID | Character | Cast**. Add a *gap* on the edit
page to split it into groups, such as who's in which car. Long names wrap onto two lines, and the
table switches to a narrower font if needed so names aren't cut off.

### Insert slate

Take the slate off the camera, turn it sideways and it's a clapperboard: production title, big
**ROLL / SCENE / TAKE**, director, DOP, camera, date, frame rate, and **INT/EXT**, **DAY/NIGHT**,
**SYNC/MOS** with the chosen one in black.

![Insert slate](docs/slate.png)

- On the slate, **hold the button for 1 second** for the next take (it's saved, so it survives
  power-off). A short press still changes page; 3 seconds still opens edit mode.
- Fill it in under **Insert slate** on the edit page. The date fills in from your phone
  (**Today** button); changing the scene there starts the takes again at 1.
- Untick **INT/EXT**, **DAY/NIGHT**, **SYNC/MOS** or **FPS** under *Show on the slate* to leave them off.
  With all three off the bottom row goes, FPS moves up beside the date and the big numbers get more room.
- Don't need the slate at all? Untick **Show the slate page** and it drops out of the page cycle.

## Using it

| Action | What happens |
|---|---|
| Power on / reset | Shows the Lens page, then sleeps |
| Short press of the button | Next page (Lens → Cast → Crew → Notes → Slate), then sleeps |
| Hold the button 1 s on the slate | Next take |
| Double-tap the screen (Pro) | Next page. Can be set to single tap or off on the edit page |
| Hold the button for 3 s | **Edit mode**: the screen shows a Wi-Fi name and password |
| In edit mode, join that Wi-Fi on your phone | The edit page pops up (or go to `http://192.168.4.1`) |
| Tap **Save to slate** | The screen updates and goes back to sleep |
| Press the button in edit mode | Leaves without saving (edit mode also turns off after 10 minutes) |

The board sleeps between button presses, and the e-paper keeps the picture with no power.
Battery life depends mostly on how often you flip pages.

**Which button:** on the **Pro** it's the side button marked **BOOT**. On the plain T5 boards it's
the user button that isn't RST or BOOT (GPIO21 on the S3 version, GPIO34 on the original).

On the Pro the battery % comes from its fuel-gauge chip, and shows `CHG` while charging.

**Tapping (Pro):** with tapping on (the default, double tap), the touch chip stays awake and the
board uses light sleep so it reacts instantly. Expect roughly 2–3 weeks per charge (an estimate,
not measured yet). Set **Tap the screen to change page** to *Off* on the edit page for button-only
use and battery life measured in months.

**Edit mode** shows a Wi-Fi icon and a status line that updates as your phone joins the network
("Phone connected") and opens the page ("Editing on phone").

The screen is used **portrait** (540 × 960). If it ends up upside down on your rig, tick
**Flip screen upside down** on the edit page.

Tick **White text on black** on the edit page for the inverted look:

![Inverted screens](docs/screens_inverted.png)

## Building

1. Install [PlatformIO](https://platformio.org/install) (the VS Code extension is easiest).
2. Open this `lens-slate` folder.
3. Plug the board in over USB and upload. Pick the board you have:

   | Board | Command |
   |---|---|
   | **T5 S3 E-Paper Pro, revision H752-01** (current) | `pio run -e T5-ePaper-S3-Pro -t upload` |
   | T5 S3 E-Paper Pro, older revision **H752** | `pio run -e T5-ePaper-S3-Pro-H752 -t upload` |
   | Plain T5 4.7", ESP32-S3 version | `pio run -e T5-ePaper-S3 -t upload` |
   | Plain T5 4.7", original ESP32 version | `pio run -e T5-ePaper -t upload` |

   On the Pro, either environment works: the firmware detects the revision (H752-01 or H752) at
   power-on and prints it in the serial monitor.

PlatformIO downloads the display library (FastEPD for the Pro, LilyGo-EPD47 for the plain T5) and
ArduinoJson by itself. For the first upload the board may need to be in download mode:
hold BOOT, press RST, release BOOT.

**Serial monitor:** the firmware prints what it's doing (`[slate] ...` lines: board revision,
display start-up, page shown, sleep). Open PlatformIO's serial monitor and press RST to see them.

## Files

- `src/main.cpp`: page flipping, Wi-Fi edit mode, saving
- `src/board_t5pro.cpp`, `src/board_t5.cpp`: everything board-specific (display, battery, button,
  sleep), one file per board, behind the interface in `src/board.h`
- `src/render.cpp`: the page layouts
- `src/gfx.cpp`: portrait drawing and text, shared by every board
- `src/fonts/`: the fonts (from the LilyGo-EPD47 library)
- `src/web_page.h`: the phone edit page
- `tools/preview/`: builds the layouts on a computer and writes PNG previews, so you can tweak
  the design without flashing (`./build.sh <ArduinoJson checkout>`)

## Licence note

The fonts and the plain-T5 display library come from LilyGo-EPD47, which is GPL-3.0, so firmware
built from this project falls under the GPL if you share the compiled firmware.
