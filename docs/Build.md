# Building Pagehound Desktop

Install [Blood 0.0.26](https://github.com/anomalyco/blood/releases/tag/v0.0.26) and put `blood` on your `PATH`. Run the commands for your platform from the repository root.

```sh
git clone https://github.com/Pagehound/PagehoundDesktop.git
cd PagehoundDesktop
```

## Server audio

For streaming, install libmpv with client API version 2 for your processor. Linux loads `libmpv.so.2`. On macOS install mpv through Homebrew or bundle `libmpv.2.dylib` and its dependencies in the app’s Frameworks directory before signing. On Windows place `libmpv-2.dll` with its dependencies beside Pagehound.exe. The local builds do not bundle libmpv. The sample player uses SDL2.

## Linux

Use a Vulkan-capable desktop. The native upload chooser uses GTK 3. On Ubuntu 24.04 or Linux Mint 22, install the build tools, desktop headers and audio runtime.

```sh
sudo apt install build-essential bubblewrap curl dpkg-dev unzip \
  libwayland-dev libxcb1-dev libxcb-randr0 libxkbcommon-dev \
  libharfbuzz-dev libfreetype-dev libfontconfig-dev libsdl2-2.0-0 libcurl4t64 libmpv2 libgtk-3-0t64
```

Run [the setup script](../tools/setup-linux) again if your SDK predates server support. It downloads Clang 19, LLD, SDL2, libcurl and RandR headers, and wgpu-native 29.0.1.1 into `.blood/linux`. The [Blood wrapper](../tools/blood-linux) uses Bubblewrap to make the headers available during compilation.

```sh
tools/setup-linux
blood check
tools/blood-linux test
blood lint
tools/blood-linux build
./pagehound_desktop
```

Launch `./pagehound_desktop` from the repository root so it can find `assets/`, `fixtures/` and `PRIVACY.md`. Rebuild after moving the checkout because the binary stores the path to its local libraries.

## macOS

Build on an Apple Silicon Mac with Xcode, CMake and Ninja. The Universal app targets macOS 15 or later on Apple Silicon and Intel.

```sh
tools/build-macos
open .blood/macos/Pagehound.app
```

[The build script](../tools/build-macos) downloads and verifies SDL2 2.32.10 on the first run. It runs the tests, builds both architectures and signs the app locally. You can move the entire app and launch it from Finder. The bundle includes the fonts, books and audio library. It has an ad hoc signature and hasn’t been notarized.

## Windows

If you have a sample ZIP, extract the entire folder and open `Pagehound.exe` from it. Keep `SDL2.dll`, `assets`, `fixtures` and `PRIVACY.md` alongside the executable. The x64 build needs the Microsoft Visual C++ x64 runtime.

The Windows builds were cross-compiled on Linux. The x64 build used Clang 19, LLD, the Windows 10.0.26100 SDK and MSVC 14.44 libraries. The ARM64 build used Blood’s Windows MSVC target and LLVM-MinGW’s UCRT linker tools. Each build needs its own SDL2 2.32.10 runtime.

[The packaging script](../tools/package-windows) takes an existing GUI executable, the matching DLL and SDL2’s license. Run it on Linux with `file`, `zip` and `unzip` installed.

```sh
tools/package-windows path/to/Pagehound.exe path/to/SDL2.dll path/to/LICENSE.txt
```

The script checks the architecture of both binaries and writes a ZIP to `.blood/windows/`.

## Platform checks

The HTTPS client uses system libcurl on Linux and macOS and WinHTTP on Windows. Include `-lwinhttp` when linking manually with LLVM-MinGW. The server integration test runs on Linux. The window and playback checks below also include earlier builds.

| Platform | x86-64 | ARM64 |
| --- | --- | --- |
| Linux | Ran on X11 | Ran under QEMU |
| macOS | Ran under Rosetta | Ran on Apple Silicon |
| Windows | Rendered offscreen on Windows 10 | Built only |

- **Linux** runs used Xvfb and Mesa’s software Vulkan driver. The ARM64 cross-build used an Ubuntu 24.04 ARM64 sysroot with SDL2 and wgpu-native. Wayland and physical ARM64 hardware still need testing.
- **macOS** tests used macOS 26.6.2 and Apple Clang 21. Both architectures opened the relocated app with the source files and build tools set aside. Intel hardware and macOS 15 still need testing.
- **Windows** couldn’t open an interactive window in the SSH session. An earlier headless build rendered the library, reader and player with Direct3D 12 and exercised playback and seeking. The current x64 and ARM64 packages passed the build and archive checks. Both still need an interactive Windows run with the server client.

The sample player tests used SDL’s silent driver. The [streaming tests](../tools/test-server) ran with libmpv’s null output on Linux x86-64. A separate macOS test harness ran the [range recovery cases](../range_tests.blood) on Apple Silicon and under Rosetta with libmpv 2 from IINA 1.5.2 in a temporary Frameworks folder. Only that harness trusted the temporary loopback certificate. The app package still requires a separate libmpv installation. Speaker output remains unverified.

On Linux, [`tools/check-targets`](../tools/check-targets) checks code generation for all six targets. It requires Clang, `xargs`, `file` and about 400 MB of temporary space. It stops at object files, before native dependencies are compiled or apps are linked.
