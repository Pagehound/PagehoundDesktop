# Pagehound Desktop

## First priority: full Pagehound server support

The [parity checklist](docs/Backlog.md) tracks the Web and Mobile audit. The [server checklist](docs/Parity.md#server-support) tracks the native v1 client. Keep accounts separate from the on-device library. Ship the native player in each package and keep synthetic books in the test suite. Test with disposable accounts and synthetic books.

1. **Connected library.** Verify sign-in, token renewal, logout, grants, complete snapshots and appearance against a local HTTPS Pagehound server. Exercise permission changes and failed refreshes.
2. **Connected media.** Extend native EPUB reading with accurate locations, authenticated audio range playback and seeking. Validate server analysis maps before Read Along. Respect the account’s follow setting, book overrides and pending choices.
3. **Sync and recovery.** Add platform credential storage and an account-scoped receipt journal. Test places, undo, bookmarks, ratings and collections across two devices, including conflicts and restarts.
4. **Full parity.** Implement incremental refresh, offline access, activity, matching and management according to server permissions. Verify each workflow on all six targets.

## Original experiment

Can a Blood 0.0.26 app open a native library and let readers switch between text and narration without losing their place? Start on Linux. Render the interface and book text natively, without a browser, WebView or web server. Use bundled synthetic data and keep progress in memory.

1. Prove a native window with ui.app and a responsive shelf. Decode a small local subset of the v1 catalog. Join only reciprocal EPUB and audio IDs once under the EPUB, keep both IDs, leave unmatched editions separate. Use the original Pagehound artwork with its notice and both Paper & Ink variants. Prefer Source Serif 4, system controls and Literata where supported.
2. Open a jacket into Read, Listen or Read Along. Use Blood zip and xml on small known EPUB fixtures, displaying reflowed chapter prose. No arbitrary imports, script execution, external resources or general EPUB layout claims.
3. Share one place across Read, Listen and Read Along for books with matched narration. A page turn selects the first paragraph. Selecting a paragraph chooses its start. Returning to the text shows the passage being narrated and preserves the playback time. Only mark paragraphs inside validated cue intervals. Never guess at a match when timings are missing.
4. Run check, test, lint and build. Cover pairing, cues and seek boundaries. Drive the real Linux app on an isolated display, use SDL dummy audio to verify queue movement, paused stability and seeks without speaker output. Capture the window and document limitations. Council reviews the plan before code and the result after.

## Historical prototype decisions

The production builds use the native streaming decoder and a persistent device library. These notes describe the original fixture harness.

- Use ui.app.Runner with window image uploads, font registration and a 100 ms Shell.every while playing. Check native rendering, scroll, the timer and SDL linking early. Include artwork and font notices. Stage missing Linux compiler, headers and wgpu-native locally.
- Bundle original single-chapter EPUBs and offline FFmpeg Flite speech. Each cue covers one synthesized paragraph. Gate Read on text, Listen on playable media and Read Along on both plus valid cues. Test one-way, missing, self and same-kind links.
- Open SDL audio only, fixed 16 kHz signed 16-bit mono little-endian with no format changes. Pause, clear, clamp and queue from a whole frame, preserving pause. Share a queue between Listen and Read Along. Stop audio when switching to Read or closing the app. Keep listening while browsing. Play after end restarts. Close the device on exit with defer. Queue progress is approximate, with no claim of physical output.
- Check exact paused byte counts after backward and forward seeks, resume, end and cleanup using the dummy driver. Exercise the real window via Xvfb, software Vulkan and keyboard and pointer input.

## Layout

    A   dog Pagehound                              Appearance
        Library
        [jacket]     [jacket]    [jacket]    [jacket]
        title        title       title       title
        author       author      author      author

    B   dog Pagehound | Library
        navigation    | text rows with format buttons

Use A. A persistent sidebar would suggest destinations we cannot open. Keep the web shelf's left edges, generous gutters and artwork as the focus. A single mode selector sits above a narrow left-aligned reading column or centered player. Keep the transport close to the text. Favor 8 pt spacing and 44 pt targets. Check keyboard focus and compact widths. Paper #fcfbf8, ink #272722, spruce #23594a, night #211f1c, ivory #f6f2e9 and mint #a8d9c4 come from the native appearance contract.

## Desktop target matrix

All three operating systems target both x86-64 and ARM64, including Intel Macs and Windows on ARM. For each combination verify code generation, native UI and SDL linking, then opening, input, seeking, audio output and shutdown on that OS. Use native UI on every target. Check the six combinations individually before claiming parity.

## Later gates

- Confirm macOS and Windows toolchains, window backends, audio and packaging on each OS before claiming support. Evaluate a full native EPUB renderer and a streaming decoder with range and seek support.
- Use a disposable v1 server for discovery, session handling, permissions, paginated snapshots, exact 64-bit revisions, account appearance and authenticated media. Use the server’s passage matches, account and book preferences, consent rules and saved progress receipts when syncing a reader’s place.
- Expand toward web parity with collections, authors, series, genres, ratings, bookmarks and synced places. Matching, analysis and cue generation stay on the server.

References are the sibling Pagehound web styles, screenshots and docs/NATIVE.md and PagehoundMobile PLAN.md and docs/{Library,API,Parity}.md.
