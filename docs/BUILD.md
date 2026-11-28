# Build and run

Use CMake >=3.28, Ninja, Git and a C++20 compiler. The desktop source dependency
is pinned to SFML 3.1.0 commit 8835b6b955c96fa1ad1278a8dae6f05c4143effc.
No system-installed SFML is needed. First configure needs network access.

Ubuntu 24.04 / WSL Ubuntu:

```sh
sudo apt-get update
sudo apt-get install build-essential cmake ninja-build git libxrandr-dev libxcursor-dev libxi-dev libudev-dev libfreetype-dev libharfbuzz-dev libgl1-mesa-dev libegl1-mesa-dev
cmake --preset desktop
cmake --build --preset desktop --parallel 4
ctest --preset desktop
./build/desktop/space-cruise
```

WSL requires working WSLg/X11 graphics. Native Windows: install Visual Studio 2022
Desktop C++ workload, CMake >=3.28 and Ninja; run the same configure/build/test
commands in an **x64 Native Tools Command Prompt**, then
`build\desktop\space-cruise.exe`. Windows CI is prepared; no native Windows pass
has been observed in this workspace. A WSL build is Linux evidence only.

Headless rules and sanitizers (no SFML or display):

```sh
cmake --preset headless
cmake --build --preset headless
ctest --preset headless
cmake --preset sanitize
cmake --build --preset sanitize
ctest --preset sanitize
```

Tests use checks active in Release too. `noTestsAction=error` means an empty CTest
suite fails. On this traced execution host only, LeakSanitizer cannot inspect
threads: `ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 ctest --preset sanitize`.
Do not disable leak checking on ordinary developer machines or CI.

Formatting/static checks:

```sh
clang-format --dry-run --Werror include/*.hpp include/cruise/*.hpp src/*.cpp tests/*.cpp
clang-tidy -p build/headless src/model.cpp src/input.cpp src/save.cpp
```

Use clang-format 23.1.5 for canonical formatting. Selected clang-tidy checks focus
on real memory/control-flow/numerical mistakes rather than stylistic churn.

## Packages and asset lookup

```sh
cmake --preset release
cmake --build --preset release --parallel 4
ctest --preset release
python3 tools/package.py --build build/release
```

Launch the installed executable from **any working directory**. Assets live beside
the executable under `static/`; Linux uses `/proc/self/exe`, Windows uses
`GetModuleFileNameW`, Android opens packaged assets with SFML's AAssetManager path.
Linux bundles discovered non-driver runtime dependencies under `lib/`, with an
`$ORIGIN/lib` rpath. System glibc, X11, graphics drivers/OpenGL and udev remain host
requirements. Build on Ubuntu 24.04 for the proposed Linux compatibility baseline;
the locally built Debian 13 candidate has a newer glibc requirement and is not a
portability proof. Windows install staging copies runtime DLLs; verify on a clean
Windows installation without Visual Studio before accepting it.

`--seed 42` reproduces the generator. `--smoke --save /tmp/test.save --screenshots
/path/to/screens` runs scripted title/countdown/play/pause/resume/death/life-reset/settings/menu/exit. It
returns failure if a screenshot fails; use `xvfb-run -a` in Linux CI. It is not a
player usability test.

Per-user saves: `$XDG_DATA_HOME/space-cruise/save.txt`, otherwise
`$HOME/.local/share/space-cruise/save.txt`; Windows `%LOCALAPPDATA%\SpaceCruise\save.txt`;
Android internal app files. Format is versioned and bounded, with `.tmp` write and
readback, valid `.bak` preservation and atomic primary replacement. Atomic rename
does not claim survival of every power-loss/fsync scenario. No run restoration
across process death is included.
