# letterwerk

```text
██╗     ███████╗████████╗████████╗███████╗██████╗ ██╗    ██╗███████╗██████╗ ██╗  ██╗
██║     ██╔════╝╚══██╔══╝╚══██╔══╝██╔════╝██╔══██╗██║    ██║██╔════╝██╔══██╗██║ ██╔╝
██║     █████╗     ██║      ██║   █████╗  ██████╔╝██║ █╗ ██║█████╗  ██████╔╝█████╔╝
██║     ██╔══╝     ██║      ██║   ██╔══╝  ██╔══██╗██║███╗██║██╔══╝  ██╔══██╗██╔═██╗
███████╗███████╗   ██║      ██║   ███████╗██║  ██║╚███╔███╔╝███████╗██║  ██║██║  ██╗
╚══════╝╚══════╝   ╚═╝      ╚═╝   ╚══════╝╚═╝  ╚═╝ ╚══╝╚══╝ ╚══════╝╚═╝  ╚═╝╚═╝  ╚═╝

        pick ─────── set ─────── ink ─────── press ─────── read
```

**The type foundry for your terminal.** Letterwerk sets pictures and words in characters.
It turns pictures into ASCII art and text into banners, as a C++17 library, a command-line tool and a GUI
for Linux and Windows.

*(Letter + Werk: German for "printing type" + "works". No lead, no ink, no apprentices.)*

<p align="center">
  <img src="docs/typecase.svg" width="560" alt="A type case whose metal letters form a picture">
</p>

## What comes off the press

| Part | What |
|---|---|
| `letter::core` | The C++17 library: decode, resample, levels, dither, glyphs and output |
| `letterwerk` | The command-line tool: `image`, `banner`, `ramps`, `help` and `version` |
| `letterwerk-gui` | The GUI: live preview of the art; Dear ImGui over GLFW and OpenGL 3 |

```text
    .---------.   .------.   .------------.   .--------.   .--------.
    | picture |-->| grid |-->| brightness |-->| dither |-->| glyphs |--+
    '---------'   '------'   '------------'   '--------'   '--------'  |
                                                                       +--> text
                                                                       +--> colour
                                                                       +--> HTML
                                                                       '--> PNG
```

It reads PNM, BMP, PNG, JPEG and GIF, and plays animated GIFs in the terminal. Glyphs come as a character ramp, edges,
half blocks or braille. Banners use the built-in 5x7 font or a FIGlet font that you bring: none are shipped, because
fonts belong to their authors.

## Pull a proof

```bash
letterwerk image photo.jpg --columns=100
letterwerk image photo.jpg --mode=blocks --color=truecolor
letterwerk image photo.jpg --mode=braille --dither=floyd-steinberg
letterwerk image dance.gif --animate --loop=3
letterwerk image photo.jpg --png --output=art.png
letterwerk banner "Hi" --compact
```

The last one prints:

```text
█   █   ▀
█▄▄▄█   █
█   █   █
▀   ▀   ▀
```

## Set it up

Linux needs GCC 9+ or Clang 10+, CMake 3.21+ and Ninja; Windows needs Visual Studio 2022 or newer with
"Desktop development with C++".

```bash
git clone https://github.com/Emre-Balci/letterwerk.git
cd letterwerk
git submodule update --init
cmake --preset gcc-debug
cmake --build --preset gcc-debug
ctest --preset gcc-debug
./build/gcc-debug/cli/letterwerk version
```

Windows:

```bat
scripts\build-msvc.bat msvc-debug
build\msvc-debug\cli\letterwerk.exe version
```

The other presets, and the packages that the GUI needs on Linux, are in [the guide](docs/GUIDE.md#building).

## Use it in your project

Add both as submodules, taktwerk first:

```cmake
add_subdirectory(external/taktwerk)
add_subdirectory(external/letterwerk)
target_link_libraries(my_app PRIVATE letter::core)
```

Letterwerk uses the taktwerk that your project already added, so there is only one. Inside letterwerk, only
`external/stb` is then needed: `git -C external/letterwerk submodule update --init external/stb`. The tool, the GUI and
the tests are not built inside another project unless you ask for them.

## Look in the type case

- **[The full guide](docs/GUIDE.md)**: every option, the GUI, building, examples
- **[The architecture](docs/ARCHITECTURE.md)**: the pipeline, step by step, and its conventions
- **[taktwerk](https://github.com/Emre-Balci/taktwerk)**: the sibling underneath. It keeps the beat, letterwerk sets the type

```text
   .---------------------------.
   | A B C D E F G H I J K L   |
   | M N O P Q R S T U V W X   |   Every letter has its place; some need more dithering.
   '---------------------------'
```

[MIT](LICENSE). No pixels were harmed; they were only resampled.
