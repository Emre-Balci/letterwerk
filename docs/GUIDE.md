# letterwerk: the full guide

Turns pictures into ASCII art and text into banners: a C++17 library (`letter-core`), a command-line tool (`letterwerk`)
and a GUI (`letterwerk-gui`) for Linux and Windows, built on [taktwerk](https://github.com/Emre-Balci/taktwerk).

## Building
Clone it and fetch its submodules (not `--recursive`: what is inside them is not needed):
```bash
git clone https://github.com/Emre-Balci/letterwerk.git
cd letterwerk
git submodule update --init
```

Linux (GCC 9 or newer, or Clang 10 or newer; CMake 3.21 or newer; Ninja):
```bash
cmake --preset gcc-debug && cmake --build --preset gcc-debug && ctest --preset gcc-debug
./build/gcc-debug/cli/letterwerk version
```

Windows (Visual Studio 2022 or newer with "Desktop development with C++"):
```bat
scripts\build-msvc.bat msvc-debug
build\msvc-debug\cli\letterwerk.exe version
```

Presets: `gcc-debug`, `gcc-release`, `clang-debug`, `clang-release`, `asan`, `tsan`, `tidy` (Linux);
`gcc-debug-32`, `gcc-release-32` (32-bit x86 Linux, without the GUI: `g++ -m32`, needs `g++-multilib` and glibc 2.34 or
later); `msvc-debug`, `msvc-release`, `msvc-asan` (Windows). Every build is warning-free (`-Werror`, `/WX`).
`tidy` is clean with clang-tidy 21.

The GUI is built where GLFW's system headers are found (`-DLETTER_BUILD_GUI=AUTO`, the default; `ON` makes their
absence an error, `OFF` skips the GUI). Inside another project the default is `OFF`. On Windows nothing more is needed.
On Linux it needs the X11 and OpenGL development packages, on Debian and Ubuntu:
```bash
sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev
```

## Usage
```
letterwerk image <file> [options]
letterwerk banner <text> [options]
```

| Option | Values or range | Default | What |
|---|---|---|---|
| `--columns=<n>` | 1 to 1024 | 80 | cells across the picture |
| `--rows=<n>` | 0 to 1024 | 0 | rows; 0 fits the rows to the picture and the cell aspect |
| `--aspect=<f>` | 0.1 to 10 | 0.5 | width / height of a character cell |
| `--mode=<name>` | ramp, edges, blocks, braille | ramp | how each cell becomes a glyph |
| `--ramp=<name>` | standard, detailed, simple, binary, blocks | standard | the glyphs of the ramp and edges modes |
| `--glyphs=<text>` | UTF-8, 2 to 256 glyphs | — | a ramp of your own, instead of `--ramp` |
| `--dither=<name>` | none, floyd-steinberg, atkinson, bayer4, bayer8 | none | spreads the error to neighbours |
| `--levels=<name>` | keep, stretch, equalize | keep | the brightness, before contrast |
| `--contrast=<f>` | 0 to 10 | 1 | pushes the brightness away from, or towards, its middle |
| `--brightness=<f>` | -1 to 1 | 0 | shifts the brightness |
| `--gamma=<f>` | 0.1 to 10 | 1 | bends the brightness curve |
| `--invert` | flag | off | dark glyphs on a light background |
| `--edge-threshold=<f>` | above 0 up to 1.5 | 0.25 | the edges mode: how strong a gradient counts as an edge |
| `--no-fill` | flag | off | the edges mode: blank where there is no edge |
| `--color=<name>` | none, 16, 256, truecolor | none | the colour of the output |
| `--mono` | flag | off | the blocks mode: blocks on or off, not two colours per cell |
| `--html` | flag | off | HTML output instead of terminal text |
| `--output=<file>` | a file name | — | write to a file instead of standard output |
| `--no-trim` | flag | off | keep the blank cells at the end of each line |
| `--png` | flag | off | write the art to `--output` as a PNG picture instead of text |
| `--scale=<n>` | 1 to 8 | 1 | `--png`: each cell is 6 × 12 pixels times n |
| `--animate` | flag | off | play every frame of an animated GIF in the terminal |
| `--loop=<n>` | 0 to 1000 | 1 | `--animate`: how many times to show the frames; 0 until Ctrl+C |

Banner options:

| Option | Values or range | Default | What |
|---|---|---|---|
| `--font=<file>` | a FIGlet `.flf` file | — | a font to draw with, instead of the built-in 5x7 one |
| `--ink=<glyph>` | one UTF-8 glyph, not a control character | # | the built-in font: the glyph of a lit pixel |
| `--spacing=<n>` | 0 to 8 | 1 | the built-in font: blank columns between letters |
| `--compact` | flag | off | the built-in font: two pixel rows per text row, with half blocks |
| `--html` | flag | off | HTML output instead of terminal text |
| `--output=<file>` | a file name | — | write to a file instead of standard output |
| `--no-trim` | flag | off | keep the blank cells at the end of each line |
| `--png` | flag | off | write the banner to `--output` as a PNG picture instead of text |
| `--scale=<n>` | 1 to 8 | 1 | `--png`: each cell is 6 × 12 pixels times n |

`--ink`, `--spacing` and `--compact` do not apply to `--font`: a FIGlet font has its own shapes, ink and width.

Other commands:
```
letterwerk ramps          # the built-in ramps, with their names and glyphs
letterwerk help image     # the usage line above
letterwerk help banner
letterwerk version
```

`--color` needs a terminal that supports that many colours; if it does not, pick a smaller value or `none`.
The blocks mode is best with colour: without it every visible cell is the same `▀`, so use `--mono` there.
`--invert` is for a light background with dark text; the ramps are ordered for dark backgrounds.

### Animated GIFs
`letterwerk image picture.gif --animate` clears the screen and shows each frame of the GIF in turn, in the terminal.
`--loop=<n>` shows all frames n times (1 is the default), and `--loop=0` repeats them until you stop the tool with
Ctrl+C. The terminal must understand ANSI escapes: the clear-screen and cursor-home sequences do nothing useful on
one that does not. Without `--animate` a GIF shows its first frame, as before. `--animate` writes to the terminal
only, so it does not combine with `--html`, `--png` or `--output`.

### Saving as PNG
`letterwerk image picture.png --png --output=art.png` (and `banner ... --png --output=art.png`) draws the art with
the 5 × 7 font, the block and shade shapes, and the braille dots, and saves it as a PNG instead of text. Every cell
is 6 × 12 pixels at `--scale=1`, and `--scale=<n>` makes it n times as large. `image --color=<name>` keeps the
colours; `banner` draws its ink on a black background. `--png` needs `--output` and does not combine with
`--html`; `--scale` applies only to `--png`.

## The GUI
```
letterwerk-gui [picture]
```
`build/<preset>/gui/letterwerk-gui` (`letterwerk-gui.exe` on Windows) opens a window with the options on the left and
the art on the right, drawn again as soon as an option changes. Open a picture with Browse (the system's file
dialog; on Linux it is `zenity`, or `kdialog` when zenity is missing, so install one of them), by typing its path
and pressing Open, by dropping the file on the window, or by naming it on the command line. An animated GIF plays (Play, and a
slider to pick a frame). Text banner draws text instead, with the built-in font, the Compact blocks (`--compact`)
or a FIGlet font you load (Browse, or its path and Load). The art options and the brightness options are the command's, with the same ranges;
Reset puts the brightness options back. Save writes the art as text, HTML or PNG (at the PNG scale): Name is a path
without its extension (`.txt`, `.html` or `.png` is added; a bare name goes to the current directory). Copy text
puts the text on the clipboard. Zoom changes only the preview. The GUI needs a display
with OpenGL 3: it does not start in WSL 1.

## Examples
A small grey ramp made for the tests, `cli/tests/data/gradient.pgm`, 8 pixels wide:
```
$ ./build/gcc-debug/cli/letterwerk image cli/tests/data/gradient.pgm --columns=8 --rows=1
 .-=+*%@
$ ./build/gcc-debug/cli/letterwerk image cli/tests/data/gradient.pgm --columns=8 --rows=1 --invert
@%*+=-.
$ ./build/gcc-debug/cli/letterwerk image cli/tests/data/gradient.pgm --columns=8 --rows=1 --ramp=blocks
 ░░▒▒▓▓█
```

Banners, with the built-in 5x7 font:
```
$ ./build/gcc-debug/cli/letterwerk banner Hi
#   #   #
#   #
#   #   #
#####   #
#   #   #
#   #   #
#   #   #
$ ./build/gcc-debug/cli/letterwerk banner Hi --compact
█   █   ▀
█▄▄▄█   █
█   █   █
▀   ▀   ▀
```

With the small FIGlet font made for the tests, `cli/tests/data/blocky.flf`:
```
$ ./build/gcc-debug/cli/letterwerk banner Hi --font=cli/tests/data/blocky.flf
# ####
### #
# ####
```

The built-in ramps:
```
$ ./build/gcc-debug/cli/letterwerk ramps
standard  10 ASCII levels (the default)  " .:-=+*#%@"
detailed  70 ASCII levels  " .'`^",:;Il!i><~+_-?][}{1)(|\/tfjrxnuvczXYUJCLQ0OZmwqpdbkhao*#MW&8%B@$"
simple  5 ASCII levels  " .oO@"
binary  2 levels: blank or full  " #"
blocks  5 Unicode shades  " ░▒▓█"
```

## Layout
| Path | What |
|---|---|
| `core/` | `letter-core`: everything that is not user interface (`include/letter/<group>/`, `src/`, `tests/`) |
| `cli/` | `letterwerk`, the command-line tool; `cli/tests/data/` has the small test pictures and FIGlet font |
| `gui/` | `letterwerk-gui`, the GUI: Dear ImGui over GLFW and OpenGL 3 |
| `docs/` | this guide, and `ARCHITECTURE.md`: the pipeline, the groups and their types |
| `external/taktwerk` | the taktwerk library (submodule): `Status`, spans, files, numbers, the command line |
| `external/stb`, `external/imgui`, `external/glfw` | third-party submodules: stb_image and stb_image_write, Dear ImGui, GLFW |
| `scripts/` | `build-wsl.sh` and `build-msvc.bat`: build and test presets from Windows |
| `hemmwerk`, `gate/`, `fuzz/` | the merge gate (submodule), its settings here, and the fuzz targets |

## In another project
Add taktwerk and letterwerk as submodules, taktwerk first:
```cmake
add_subdirectory(external/taktwerk)
add_subdirectory(external/letterwerk)
target_link_libraries(my_app PRIVATE letter::core)
```
letterwerk then uses that taktwerk, and its own `external/taktwerk` may stay empty. It needs only `external/stb`:
`git -C external/letterwerk submodule update --init external/stb`. `LETTER_BUILD_CLI`, `LETTER_BUILD_TESTS` and
`LETTER_BUILD_GUI` are off there; the GUI also needs `external/imgui` and `external/glfw`.

If your project uses [hemmwerk](https://github.com/Emre-Balci/hemmwerk) too, include its flags first and set
`LETTER_HEMMWERK` to `ON`: letterwerk then takes your `product_flags`, and its own `hemmwerk` folder may stay empty. The
option is off by default. taktwerk, which you add yourself, has its own option for this.

## The merge gate
Every pull request runs [hemmwerk](https://github.com/Emre-Balci/hemmwerk), a set of strict checks: warnings, clang-tidy,
narrowing, ignored results, recursion, six test builds (four with sanitizers) and fuzzing of the PNM, BMP, GIF and FIGlet
parsers. On Ubuntu 26.04 (WSL is fine):
```bash
bash hemmwerk/checks/install_tools.sh      # once
python3 hemmwerk/checks/run.py             # every check of a merge
python3 hemmwerk/checks/run.py planted     # does every check find its planted faults?
```
`gate/gate.toml` has the settings, and the reason for each check that is off. The gate does not cover the GUI, and does not
fuzz stb_image, which reads PNG, JPEG and the pixels of GIF.

## Working on it
[AGENTS.md](../AGENTS.md) has the rules for people and coding agents.

## Licence
MIT: see [LICENSE](../LICENSE). stb, Dear ImGui and GLFW have their own licences, in their folders.
