# Pagehound Desktop

Pagehound Desktop is a native ebook reader and audiobook player built with [Blood 0.0.26](https://github.com/anomalyco/blood/releases/tag/v0.0.26). Open a paired book to switch between Read, Listen and Read along.

This prototype uses bundled sample books. It runs offline without a Pagehound account or server and keeps your place only while the app is open. Blood renders the library, reader and playback controls. A small C bridge opens and closes the SDL2 audio device.

## Try it on Linux

Run the commands below from the checkout root so the app can find its fonts, artwork and samples.

For Ubuntu 24.04 or Mint 22 with Blood on PATH, use a Vulkan-capable desktop with Wayland and XCB headers, xkbcommon, HarfBuzz, FreeType, Fontconfig and the SDL2 and XCB RandR runtimes. The setup script uses apt-get download, dpkg-architecture, curl and unzip. It unpacks Clang 19, LLD, SDL2 and RandR headers and a checksum-pinned wgpu-native 29.0.1.1 into `.blood/linux`. The wrapper uses Bubblewrap to expose those headers under /usr/local/include during compilation. Neither script installs system packages.

```sh
tools/setup-linux
blood check
tools/blood-linux test
blood lint
tools/blood-linux build
./pagehound_desktop
```

The wrapper is for building and testing. Launch the binary directly in a graphical session. With the full SDK already installed in system paths, use Blood directly with Clang 19+ and an ELF linker that handles LLVM dependent libraries. The local build embeds a library search path into the checkout. Rebuild after moving it.

## Try it on macOS

Build on Apple Silicon with Blood 0.0.26, Xcode, CMake and Ninja on PATH. The Universal app targets macOS 15+ and includes the SDL2 library, fonts, icon and samples. Move the complete app and launch it via Finder or `open` so that it can locate its resources. Its ad hoc signature is for local testing. It has no Developer ID signature or notarization.

```sh
tools/build-macos
open .blood/macos/Pagehound.app
```

The first build downloads and verifies SDL2 2.32.10, then builds both architectures in a private SDK under `.blood/macos`. Each run checks the package, runs tests on the host, lints, builds both executable slices, assembles the app and verifies its signature. Homebrew's installed SDL architecture does not affect the bundle.

## Using the samples

Open **The Sounding Line** or **Night Mail**. Change pages with Previous and Next or the arrow keys. Switch to Listen, press Play or P, then choose Read along. Drag or click the waveform to seek. Space activates a focused button or toggles playback when no button has focus. The waveform’s focused arrow keys move one second, Home and End jump to the bounds, and the buttons move five seconds. Escape returns to the shelf and stops playback. Escape on the shelf or Ctrl+Q closes the window.

Read along and Listen share a queue. Returning to Read preserves your independent page. A gap clears the paragraph marker. All places, the filter and the Paper & Ink light or dark choice last only for this run. Audio output opens on Play. Tests use SDL's dummy backend.

## What this proves

- A local subset of Pagehound v1 catalog JSON joins reciprocal editions by ID. Two pairs, a standalone ebook and a standalone recording produce four works. The account palette is the built-in default. Account theme fetching and saving are future work.
- The three original, single-chapter EPUBs contain a known `chapter.xhtml` entry. Blood's bounded ZIP reader and XML scanner extract paragraphs for native Literata text. The sample layout groups two paragraphs per page. There is no arbitrary EPUB import, general spine resolution, publisher CSS, embedded media or DRM support.
- The supplied stories, jackets and author names are fictional. FFmpeg's Flite source rendered each paragraph offline with the slt or rms voice. Audio is raw signed little-endian 16-bit mono at 16 kHz. Each sidecar entry covers one paragraph in sample frames, with 400 ms of silence between cues. SDL copies the suffix on seek. Queue consumption estimates playback, without measuring speaker latency. The prototype loads all samples into memory. Large and compressed audiobooks need a streaming decoder.
- Only trusted bundled files are in scope. No networking or edits to personal data. See [PLAN.md](PLAN.md) for the v1 integration and feature sequence, and [assets/NOTICE](assets/NOTICE) for artwork and font terms.

## Six desktop targets

All six share the same app and SDL boundary. On Linux, `tools/check-targets` uses Blood to emit LLVM IR and Clang to compile every unit for each target, then checks the object files. It requires Clang, xargs, file and about 400 MB of temporary space. It does not compile the native dependencies or link foreign applications.

| OS | x86-64 | ARM64 | Native host |
| --- | --- | --- | --- |
| Linux | Built and exercised on X11 | Cross-linked ELF, exercised under QEMU | Blood XCB or Wayland, wgpu-native and Vulkan |
| macOS | Cross-built and exercised under Rosetta | Built and exercised on Apple Silicon | AppKit, Metal and CoreText |
| Windows | Linked, tested offscreen on Windows 10 | Cross-linked, untested | Win32, D3D12 and DirectWrite |

Linux x86-64 and emulated Linux ARM64 were exercised on Xvfb with Mesa software Vulkan and dummy audio. The Linux ARM64 cross-link used a separate Ubuntu Noble ARM64 sysroot with its C runtime, desktop libraries, SDL2 and ARM64 wgpu-native. Use the matching native SDK on ARM64 Linux to build there.

On macOS 26.6.2 with Apple Clang 21, both slices of a relocated app opened native windows through Launch Services and quit normally with the source assets and SDK set aside. A separate test build sent the app's own messages to open a book, switch modes, play and seek with dummy audio. Blood's Metal frame captures of the library, reader and paused player matched across architectures. Physical audio output, macOS 15, Intel Mac hardware, Linux on ARM hardware and Wayland remain unverified.

Windows x64 linked on Linux using the Windows 10.0.26100 SDK, MSVC 14.44 libraries, Clang 19, LLD and SDL2 2.32.10. A normal window failed to open in the noninteractive Windows SSH session. A separate Blood headless build rendered Direct3D frames on Windows 10 x64 and exercised mode changes, dummy playback and a seek. The ARM64 build uses Blood's Windows MSVC target with an experimental LLVM-MinGW UCRT link and a matching SDL2 build. Neither interactive Windows input nor execution on Windows ARM64 has been verified.

For the Windows sample, extract the complete archive and open `Pagehound.exe` from that folder. Keep `SDL2.dll`, `assets` and `fixtures` beside it. The x64 build needs the Microsoft Visual C++ x64 runtime.

To assemble a local sample after linking, run `tools/package-windows path/to/Pagehound.exe path/to/SDL2.dll path/to/LICENSE.txt` on Linux with `file`, `zip` and `unzip`. Use the matching SDL2 2.32.10 runtime and its license. The script checks both architectures and writes a ZIP to `.blood/windows`. It does not provision a Windows compiler or SDK.

## License

Pagehound Desktop's original source code is licensed under the [GNU Affero General Public License, version 3 only](LICENSE) (`AGPL-3.0-only`). See [NOTICE](NOTICE) for the separate artwork, font and dependency terms.
