# letterwerk — notes for coding agents

These notes are for every agent working on this repository.
`CLAUDE.md` only imports this file, so put shared instructions here, not there.

letterwerk turns pictures and text into ASCII art: a C++17 library, `letter-core`, and a
command-line tool, `letterwerk`, built on the `taktwerk` library, for Linux and Windows.

Read [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) first: the pipeline, the groups and their types.
[docs/GUIDE.md](docs/GUIDE.md) has every option, the GUI and how to build. Use what taktwerk has (`Status`, `Span`,
`saturating_cast`, `approx_equal`, `parse_number`, the file functions, the command line) instead of writing it again;
its rules are in `external/taktwerk/AGENTS.md`.

## Layout
- `core/` — `letter-core` (`letter::core`), everything that is not user interface. Headers in
  `core/include/letter/<group>/`, sources in `core/src/<group>/`, tests in `core/tests/<group>/`.
  A new file is added to `core/CMakeLists.txt`, its test to `core/tests/CMakeLists.txt` (and a new
  group to `LETTER_CORE_TEST_GROUPS`).
- `cli/` — `letterwerk`, the command-line tool: thin commands over the core (`cli/src/commands.cpp`).
- `gui/` — `letterwerk-gui`, Dear ImGui over GLFW and OpenGL 3 (`gui/src/gui_app.cpp`). Built where GLFW's system
  headers exist (`LETTER_BUILD_GUI`: AUTO, but OFF inside a parent project); on Linux it needs `libx11-dev
  libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev`. It cannot be started in WSL 1 (no display): run it on Windows.
- `external/imgui` (v1.91.9) and `external/glfw` (3.4) — git submodules for the GUI, third-party: never edit them;
  they are built with their warnings off in `gui/CMakeLists.txt`.
- `external/taktwerk` — git submodule, the foundation. **Never edit it here**; a change to taktwerk is made in
  taktwerk's repository, and the submodule is then moved to that commit. A parent project may have added
  taktwerk already: then its targets are used (the check for `takt::base` in `CMakeLists.txt`) and this one may be empty.
- `external/stb` — git submodule, stb_image (third-party, public domain or MIT) at a fixed commit, for PNG, JPEG
  and GIF. Never edit it; it is built in its own target with its warnings off (`cmake/LetterThirdParty.cmake`)
  and used only through `core/src/codec/stb.cpp`.
- `hemmwerk` — git submodule, the merge gate; never edit it here. `gate/` has its settings for this project, `fuzz/` one
  fuzz target per parser: a new parser gets one, and an entry in `gate/gate.toml`. `LETTER_HEMMWERK`, off by default,
  builds with the frozen flags of the gate; only the gate turns it on.
- `local/` (ignored by git) — your own pictures and the art made from them.

## Rules
`external/taktwerk/AGENTS.md` has taktwerk's rules. letterwerk's targets link `takt::options` (the same
warnings, no exceptions, no RTTI) and follow the same style, with these differences because letterwerk is an
application, not a real-time library:
- **No exceptions, no RTTI**, everything `noexcept`. Errors are `takt::Status`: `kInvalidArgument` for
  malformed data or a bad argument, `kNotSupported` for a valid variant that is not implemented,
  `kResourceLimit` for a size above a limit, and the file functions' codes (`kNotFound`, …) for files.
- **Heap is allowed where the size comes from data** (pictures, grids, output text): `std::vector`,
  `std::string`. `takt::Result<T>` cannot hold them (it needs nothrow copies): return a `takt::Status`
  and fill an out-parameter. Check sizes against the limits of the core before
  allocating, so that a malformed file cannot ask for gigabytes.
- **Every loop has a bound**, and parsers never read past the end of their input: use the span's size,
  never a terminator, and check each length field against what is left.
- Floats: no `==` on computed values (`takt::approx_equal`, in tests too), float→int through
  `takt::saturating_cast`/`saturating_round`, no `-ffast-math`. `saturating_round()` rounds half to even;
  where a header says "half away from zero", write `takt::saturating_cast<T>(std::round(x))`. Where a header
  says "in double", every step of that computation is in double.
- Portable code only: MSVC has no `M_PI` and no `__builtin_*` functions, so write such constants yourself and
  count bits with a bounded loop (C++17 has no `<bit>`).
- Style: 4 spaces, 120 columns, `lower_case` functions, `CamelCase` types, `kConstant`, `member_`, brace
  initialisation, braces on every branch, fixed-width integer types, `[[nodiscard]]`, `final` classes.
  `.clang-format` is taktwerk's. MISRA C++:2023 style as in taktwerk: a deviation gets a
  `// Deviation (MISRA C++:2023 Rule X.Y.Z): reason` comment.
- All builds are warning-free (`-Werror`, `/WX`; in `tidy`, `.clang-tidy` makes every warning an error).
  `tidy` is clean with clang-tidy 21 (Ubuntu 26.04).
- Test pictures are made by the tests themselves (in memory) or are small files made for this project.
  Never commit a picture, font or text you do not own.

## Build & test
```bash
cmake --preset gcc-debug && cmake --build --preset gcc-debug && ctest --preset gcc-debug
```
- From Windows, Linux presets run in WSL from a copy of the tree (building on `/mnt/c` is slow):
  `MSYS_NO_PATHCONV=1 wsl bash scripts/build-wsl.sh gcc-debug asan` (copies to
  `~/letterwerk-work/<directory name>`).
- Windows: `scripts\build-msvc.bat msvc-debug` (also `msvc-release`, `msvc-asan`; it loads Visual Studio).
- Before finishing a change to the core: `gcc-debug`, `gcc-release`, `clang-release`, `asan`, `tidy`,
  `gcc-release-32`, `msvc-debug` and `msvc-release` (and `tsan` once code uses threads). All warning-free, all tests
  passing.
- The merge gate must pass too: `python3 hemmwerk/checks/run.py` on Ubuntu 26.04 (docs/GUIDE.md, "The merge gate"). A
  result that is ignored on purpose needs a comment with the reason. To update hemmwerk, change the submodule and the
  commit in the three workflows that call it together.
- 32-bit x86 Linux (`gcc-debug-32`, `gcc-release-32`, without the GUI) needs `g++-multilib` and glibc 2.34 or later.
  There `std::size_t` is 32 bits wide: widen a `std::uint32_t` to it by initialisation, not a cast (`-Wuseless-cast`),
  and narrow a size to `std::uint32_t` with `takt::saturating_narrow`.
- `scripts/build-wsl.sh` builds with two jobs unless `CMAKE_BUILD_PARALLEL_LEVEL` says otherwise: GCC can crash when
  memory runs out.
