# Installing and building Pagehound Desktop

## Downloads

Choose a file from [GitHub Releases](https://github.com/Pagehound/PagehoundDesktop/releases). The first preview has an ad hoc Mac signature without Apple notarization. The Windows installers are unsigned.

| System | Intel or AMD | ARM |
| --- | --- | --- |
| macOS 15 or later | `Pagehound-macOS-x86_64.dmg` | `Pagehound-macOS-arm64.dmg` (Apple silicon) |
| Windows | `Pagehound-Windows-x64-Setup.exe` | `Pagehound-Windows-arm64-Setup.exe` |
| Linux | `Pagehound-Linux-x86_64.AppImage` | `Pagehound-Linux-aarch64.AppImage` |

- On macOS, open the disk image and drag Pagehound to Applications.
- On Windows, run Setup. Find Pagehound in Start. To remove it, use Settings → Apps → Installed apps. Uninstalling leaves your application data in place.
- On Linux, make the file executable with `chmod +x Pagehound-Linux-*.AppImage` and open it. The build targets Ubuntu 24.04 or a compatible desktop with glibc 2.38 or newer, Vulkan, X11 or Wayland, libxcb-randr, libxkbcommon, libcurl, GLib with GIO, Fontconfig, FreeType and HarfBuzz. GTK 3 provides the file chooser. If FUSE is unavailable, run the AppImage with `--appimage-extract-and-run`.

The release includes `SHA256SUMS.txt`. Compare your file’s digest with the matching line using `shasum -a 256` on macOS, `Get-FileHash` in PowerShell or `sha256sum` on Linux.

### First launch

If your computer warns that the publisher is unknown, check the download source and checksum before proceeding. Stop if the file differs or your computer reports malware.

- **macOS** may ask for confirmation after you try to open the app. For a copy you trust, follow [Apple’s instructions](https://support.apple.com/en-us/102445) under System Settings → Privacy & Security → Open Anyway.
- **Windows** may show a [SmartScreen warning](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/publish-first-app). For a trusted installer, choose More info → Run anyway if your device policy permits it.

## Build from source

Install [Blood 0.0.26](https://github.com/anomalyco/blood/releases/tag/v0.0.26) and put `blood` on your `PATH`. Run the commands for your platform from the repository root.

```sh
git clone https://github.com/Pagehound/PagehoundDesktop.git
cd PagehoundDesktop
```

## Audio and saved sign-in

The packages include SDL2 and [PagehoundAudio](../stream.c). The build compiles an audio-only configuration of FFmpeg 8.1.4. The decoder reads blocks supplied by Desktop and has no network protocols enabled. No separate player or codec installation is needed. Each package includes the decoder sources, build instructions and licenses.

Automatic sign-in uses macOS Keychain, Windows Credential Manager or an unlocked Secret Service provider on Linux. Without a working store, you can sign in for the current session.

On Linux, run [tools/test-login](../tools/test-login) to check busy-library recovery and sign-out. Run [tools/test-network](../tools/test-network) for artwork, audio, session renewal and error responses. Add `--ranges` to test EPUB opening, dropped connections, cancellation and timeout recovery without a Pagehound server. The network test uses FFmpeg to generate silent audio. Both use Python 3, OpenSSL and bubblewrap to give only the test process trust in a temporary localhost certificate.

### Test speech alignment on Linux

[tools/test-analysis](../tools/test-analysis) takes a Pagehound server built with the speech feature and a read-only source directory containing the server’s approved CPU models (`zipformer-en-20m/` and `ggml-base.bin`). It also needs FFmpeg with the Flite filter, Python 3, OpenSSL, curl and bubblewrap with network namespaces.

```sh
tools/test-analysis /path/to/pagehound-server /path/to/models
```

The test builds a short EPUB and MP3 from the same passage. The server and two Desktop clients run on isolated loopback with a temporary certificate and fresh accounts. No timing map is supplied. The test checks approval, analysis and silent playback, then removes its working directory.

## Linux

Use a Vulkan-capable desktop. The native upload chooser uses GTK 3. On Ubuntu 24.04 or Linux Mint 22, install the build tools, desktop headers and audio runtime.

```sh
sudo apt install build-essential bubblewrap curl dpkg-dev unzip \
  libglib2.0-dev libatspi2.0-dev libwayland-dev libxcb1-dev libxcb-randr0 libxkbcommon-dev \
  libharfbuzz-dev libfreetype-dev libfontconfig-dev libsdl2-2.0-0 libcurl4t64 libgtk-3-0t64
```

Run [the setup script](../tools/setup-linux) again if your SDK predates the audio output checks. It downloads Clang 19, LLD, SDL2, PulseAudio, libcurl and RandR headers, and wgpu-native 29.0.1.1 into `.blood/linux`. The [Blood wrapper](../tools/blood-linux) uses Bubblewrap to make the headers available during compilation.

```sh
tools/setup-linux
blood check
tools/blood-linux test
blood lint
tools/blood-linux build
./pagehound_desktop
```

Launch `./pagehound_desktop` from the repository root so it can find `assets/` and `PRIVACY.md`. Rebuild after moving the checkout because the binary stores the path to its local libraries.

### Audiobook checks

Run [tools/test-media-keys](../tools/test-media-keys) after building to exercise the Linux player on a private session bus and virtual display. It uses Python 3, FFmpeg, dbus-run-session, gdbus, Xvfb, xauth, xwininfo and xdotool. Use `tools/test-media-keys ./pagehound_desktop --routes` to also check output changes. This test runs a private PulseAudio daemon with two silent sinks and uses pactl. Both Linux AppImage jobs run the extended test on the extracted executable. The Linux build links GIO for accessibility. Playback works without a session bus or with PAGEHOUND_NO_MPRIS=1.

After building on Linux, run `tools/test-audio-tempo` to measure pitch, duration and the playback clock. Run `tools/test-audio-seek` to check the number of reads for late MP3 seeks. Both checks use Python 3 and the FFmpeg command-line tool to generate temporary fixtures. They use SDL's disk and dummy drivers so playback stays silent.

## macOS

Build on an Apple Silicon Mac with Xcode, CMake and Ninja. The Universal app targets macOS 15 or later on Apple Silicon and Intel.

```sh
tools/build-macos
open .blood/macos/Pagehound.app
```

[The build script](../tools/build-macos) downloads and verifies SDL2 2.32.10 on the first run. It runs the tests, builds both architectures and signs the app locally. You can move the entire app and launch it from Finder. The bundle includes the fonts, artwork and audio library. It has an ad hoc signature and hasn’t been notarized.

## Windows

First run `tools/release/windows audio-x64` on Ubuntu to build the x64 audio library. The workflow transfers the resulting app directory and import library to the Windows runner. The [x64 build](../tools/release/windows-x64.ps1) uses Windows, the Visual Studio C++ workload, LLVM, 7-Zip, ImageMagick and NSIS. The [ARM64 build](../tools/release/windows) runs on Ubuntu x86-64 with LLVM-MinGW, SDL2 built from source and NSIS. Both use the [same installer](../windows/installer.nsi). The setup program runs as a 32-bit process and checks the native Windows architecture before installing the 64-bit app.

## Release builds

The [Desktop workflow](../.github/workflows/desktop.yml) builds on pushes to main, pull requests, version tags and manual runs. [Actions](https://github.com/Pagehound/PagehoundDesktop/actions/workflows/desktop.yml) keeps build artifacts for 14 days. The packaging scripts write to `.blood/release/dist/`.

Only a pushed version tag publishes a release. Match the version in [package.blood](../package.blood), for example `v0.1.0-preview.1` or `v0.1.0`. A suffix of `alpha.N`, `beta.N`, `rc.N` or `preview.N` marks a prerelease. The workflow checks all six packages and their checksums before publishing. A failed upload leaves the release unpublished.

## Platform checks

The HTTPS client uses system libcurl on Linux and macOS and WinHTTP on Windows. Include `-lwinhttp` for networking and `-lruntimeobject` for media commands when linking manually with LLVM-MinGW. The server integration test runs on Linux. The window and playback checks below also include earlier builds.

[Dialog checks](../tools/test-dialogs) run in fresh temporary folders on all six hosted targets. On Linux the [GTK test](../tools/test-dialogs-gtk.c) uses a private Xvfb display and local file chooser. It clicks the mapped buttons for both actions, checks the exact folder and suggested Save path, and verifies cancellation leaves the output buffer unchanged. The desktop portal needs separate testing. The [Windows test](../tools/test-dialogs.c) accepts and cancels the folder and save dialogs using controls on the test thread. It compares the full returned path including the terminating NUL. The [Mac test](../tools/test-dialogs.m) runs on the Apple silicon build runner and the Intel launch runner. It opens and cancels each AppKit panel and checks file URL conversion separately. [AppKit limits programmatic confirmation](https://developer.apple.com/documentation/appkit/nssavepanel/ok%28_%3A%29), so selecting a folder and saving a file with the Mac buttons still need an interactive check.

[Media control tests](../tools/test-transport.c) exercise stale commands and unavailable services on Linux. The Apple silicon and Windows x64 jobs register controls with the system and check playback state, chapter availability and release. They simulate commands. Physical media keys and headset buttons still need device tests.

The [desktop workflow](../.github/workflows/desktop.yml) runs HTTPS tests on disposable GitHub-hosted Apple silicon (on the macOS build runner after both disk images are built and signed) and Windows x64 machines. Each job generates its own one-day certificate for localhost and checks rejection before installing it. The [macOS test compiler](../tools/transport-clang) supplies a temporary certificate file to libcurl for that step only. It leaves the system keychain untouched. On Windows, the [test helper](../tools/hosted_https.py) adds the certificate to the disposable runner’s trust store and removes it by fingerprint. The client must accept localhost and reject the numeric address. Both jobs check rejection again after removal and run cleanup on failure. The keys stay on that runner. The jobs use a silent output and synthetic accounts.

| Platform | x86-64 | ARM64 |
| --- | --- | --- |
| Linux | Launched AppImage on X11 | Launched AppImage on X11 |
| macOS | Launched DMG on Intel | Launched DMG on Apple Silicon |
| Windows | Installed and launched on Windows Server 2025 | Installed and launched on Windows 11 |

- Run [tools/test-accessibility](../tools/test-accessibility) with a Linux build, at-spi2-core, python3-pyatspi, dbus-daemon, Xvfb, xauth and xdotool. It inspects the app through a separate accessibility bus on a virtual display. Both Linux AppImage jobs run this check.
- `tools/test-accessibility --orca ./pagehound_desktop` also checks the English announcements in Orca’s log and Speech Dispatcher’s output log. Run it from a checkout outside `/tmp` with Bubblewrap, Orca 46.1 and Speech Dispatcher 0.12 with its dummy module and ALSA plugin installed. It uses a private process namespace, a virtual display and silent output.
- Run [tools/test-appearance](../tools/test-appearance) with a Linux build, Python 3 with PyGObject, ImageMagick, D-Bus, Xvfb and xdotool. It checks a delayed high contrast change on a private desktop and exercises missing and cleared portal keys.
- [Window tests](../tools/test-window) resize and reopen the app on X11 using a temporary data directory. Both AppImage jobs run them on the extracted executable. The checks include moving to a smaller virtual display, restoring the previous size and recovering from damaged settings.
- **Linux** runs used Xvfb and Mesa’s software Vulkan driver. Both architectures ran natively on Ubuntu 24.04 GitHub runners. [tools/test-wayland](../tools/test-wayland) uses Sway with a private headless display and software rendering. It resizes the app at 1×, closes it from the compositor, then checks that its logical dimensions survive a relaunch at 2×. Both Linux x64 and ARM64 AppImage jobs passed this check in [run 52974361669](https://github.com/Pagehound/PagehoundDesktop/actions/runs/52974361669).
- **macOS** local tests used macOS 26.6.2 and Apple Clang 21. Both architectures opened the relocated app with the source files and build tools set aside. The deployment target is macOS 15. Earlier hosted launch tests used macOS 26 on Apple silicon and macOS 15 on Intel. [Both hosted Mac targets](https://github.com/Pagehound/PagehoundDesktop/actions/runs/52948585553) passed on macOS 15.
- **Windows** runners installed each package twice, opened a native window, checked protection against reinstalling while open, then uninstalled the app. Hosted [HTTPS and media controls checks](https://github.com/Pagehound/PagehoundDesktop/actions/runs/52974361669) passed on Windows x64 and Apple silicon with disposable accounts, recordings and binary upload cancellation. This remains untested on Windows ARM64.

The installed app’s `--check-audio` test opens synthetic MP3 and M4B files, seeks and plays at 1.25× using SDL’s silent driver. [Streaming tests](../tools/test-server) exercise authenticated playback and recovery on Linux x86-64 using a disposable HTTPS server. Speaker output remains unverified.

On Linux, [`tools/check-targets`](../tools/check-targets) checks code generation for all six targets. It requires Clang, `xargs`, `file` and about 400 MB of temporary space. It stops at object files, before native dependencies are compiled or apps are linked.
