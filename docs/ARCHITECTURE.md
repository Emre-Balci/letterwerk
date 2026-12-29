# Architecture

letterwerk is a library, `letter-core`, with thin front ends over it: the `letterwerk` command-line tool
(`cli/`) and the GUI `letterwerk-gui` (`gui/`). The core turns a picture, or text, into a canvas of character
cells and writes the canvas as plain text, ANSI-coloured text, HTML or a PNG picture. Everything is C++17 on
taktwerk (`external/taktwerk`), with the rules of AGENTS.md: no exceptions, `takt::Status` for errors, heap only
where the size comes from data.

## The pipeline
```
file bytes ──decode_image()──▶ Image            RGBA, 8 bits per channel         codec/, app/convert
           ──resample()──────▶ SampleGrid       luminance, alpha, colour         process/resample
                                                (1×1, 1×2 or 2×4 samples per cell)
           ──adjust()────────▶ SampleGrid       levels, contrast, brightness,    process/adjust
                                                gamma, invert (luminance only)
           ──quantize()──────▶ levels           one per sample: a ramp glyph,    render/quantize
                                                or dot / block on or off
           ──render_*()──────▶ Canvas           glyph + colours per cell         render/glyphs
           ──write_*()───────▶ UTF-8 text       plain, ANSI colour, HTML         output/writers
           ──rasterize()─────▶ Image            6 × 12 pixels per cell           render/raster
           ──encode_png()────▶ PNG bytes                                         codec/png

text ──render_banner()───────▶ Canvas           the built-in 5 × 7 font          text/banner
     ──render_figlet()───────▶ Canvas           a FIGlet font the user gives     text/figlet
```
`load_image()` does the first arrow from a file, and `convert()` (both in `app/convert.hpp`) the next four
with one `ConvertOptions`; front ends call those two and a writer, or `rasterize()` and `save_png()`. For an
animated GIF, `load_animation()` (`app/animation.hpp`) gives every frame, and the front end converts the frame
it shows. PNG, JPEG and GIF are decoded by stb_image and PNG is encoded by stb_image_write (`external/stb`,
third-party, built with its warnings off and used only through `codec/stb.cpp`, `codec/gif.cpp` and
`codec/png.cpp`); a GIF's frames are counted by walking its blocks before stb_image decodes them, so that their
size is checked first.

## Groups
Headers in `core/include/letter/<group>/`, sources in `core/src/<group>/`, tests in `core/tests/<group>/`.

| Group | Headers | What |
|---|---|---|
| — | `limits.hpp` | every size limit: picture sides and pixels, file bytes, canvas and grid sides |
| `image` | `color.hpp`, `image.hpp` | `Rgb`, `Rgba`, `luma()`; `Image` and `check_image_size()` |
| `codec` | `pnm.hpp`, `bmp.hpp`, `stb.hpp`, `gif.hpp`, `png.hpp` | picture decoders (PNM and BMP in-house, with encoders; PNG, JPEG and GIF through stb_image); every frame of a GIF; PNG encoding |
| `process` | `sample_grid.hpp`, `resample.hpp`, `adjust.hpp` | the grid of samples, its rows, averaging, adjustments |
| `render` | `canvas.hpp`, `ramp.hpp`, `quantize.hpp`, `glyphs.hpp`, `raster.hpp` | the art: cells, ramps, quantisation and dithering, glyph modes; the art drawn as pixels |
| `output` | `writers.hpp` | text, ANSI escapes, HTML; xterm's palettes |
| `text` | `utf8.hpp`, `banner.hpp`, `figlet.hpp` | UTF-8 encoding and decoding; banners with the built-in font; FIGlet fonts |
| `app` | `about.hpp`, `convert.hpp`, `names.hpp`, `animation.hpp` | the version; the facade: format detection, loading, the pipeline; the names of option values for front ends; pictures loaded as frames |

## Front ends
- **`cli/`**, `letterwerk`: one command per file (`image_command.cpp`, `banner_command.cpp`), registered in
  `commands.cpp` on taktwerk's command line. Each parses its options into the core's option structs, calls the
  core and writes the result; it has no logic of its own beyond checking which options go together.
- **`gui/`**, `letterwerk-gui`: Dear ImGui (`external/imgui`) over GLFW (`external/glfw`) and OpenGL 3, the same on
  Windows and Linux. `GuiApp` holds the options as its widgets edit them; when one changes, it makes the canvas
  again (`convert()`, `render_banner()` or `render_figlet()`), draws it with `rasterize()` and uploads the picture
  to a texture (`texture.cpp`, the only OpenGL code besides ImGui's backend) that the preview shows. Everything
  runs on the GUI's thread. ImGui, its backends and GLFW are third-party: built with their warnings off, without
  exceptions or RTTI, and never tidied. The GUI is built where GLFW's system headers exist (`LETTER_BUILD_GUI`,
  AUTO by default; on Linux the X11 and OpenGL development packages listed in `CMakeLists.txt`).

The header of each function is its specification: the formulas, the order of steps, the rounding and every
error. A change of behaviour starts there.

## Conventions
- **Luminance** is in [0, 1], 0 for black. Ramps go from the least ink to the most; on a dark background more
  ink looks brighter, so luminance 0 takes the first glyph. For dark glyphs on a light background the user
  inverts (`Adjustments::invert`).
- **Alpha:** a sample with alpha below `kVisibleAlpha` (0.5) is a blank cell, whatever its luminance.
  Colours are averaged weighted by alpha, so transparent pixels do not darken their neighbours.
- **Cells are taller than wide:** `fit_rows()` uses the cell's aspect (width / height, 0.5 by default) so that
  the picture keeps its proportions.
- **Coordinates:** x to the right, y downwards; every grid is stored row by row from the top.
- **Errors:** a function returns `takt::Status` and fills an out-parameter, which is empty on error; the
  exceptions are a number out-parameter (`fit_rows()`) and the grid that `adjust()` changes in place, which are
  left unchanged. Sizes are checked against `limits.hpp` before anything is allocated. Where a function can
  fail in several ways, its header gives the order of the checks.
- **Rounding:** "half away from zero" is `takt::saturating_cast<T>(std::round(x))`; taktwerk's
  `saturating_round()` rounds half to even and is not used where a header says otherwise.
- **Determinism:** the same input gives the same output on every platform. taktwerk's compiler policy keeps
  floating point strict (no FMA contraction, no fast-math), computations that a header puts "in double" are
  done in double throughout, and decisions avoid library functions where they can: the edge mode bins the
  gradient's direction by comparing |gy| with tan(22.5°) × |gx| instead of calling `atan2`. Functions such as
  `pow` may still differ in the last bit between glibc and the MSVC runtime, so tests keep their values away
  from the thresholds of a decision (a luminance exactly between two levels).
- **Tests** make their pictures in memory, or use small files made for this project.
