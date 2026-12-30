# Desktop parity checklist

Neon compared the Web routes and browser, the shared Mobile client, iOS, Android and Desktop on December 29, 2026. These 46 entries retain the audit IDs with the PHD prefix omitted. A check requires a reachable native action and test evidence. Sample-only behavior does not count as server support.

Work starts with connected reading and listening, then switching formats. For implementation evidence and limits, see [Parity](Parity.md). The protocol reference is Pagehound’s `docs/NATIVE.md`. Verify behavior against the implementations when documentation differs.

Private library work added after the audit is tracked in [Private libraries and uploads](Parity.md#private-libraries-and-uploads). [Upload checks](../upload_tests.blood) exercise actual file transfers, server-selected track order, audience changes and receipt recovery. Full platform verification is still open.

## Connect and resume

- [ ] NET-01 · [Loopback tests](../tools/test-network) cover a slow cover during a place save, simultaneous playback and artwork token expiry, and bounded JSON errors. Finish multipart requests, independent transfer scheduling and WinHTTP runtime checks.
- [x] CAT-01 · [Catalog tests](../catalog_tests.blood) verify exact revisions, grants, holds, analysis checkpoints and bookmarks. Track checks run before publishing. Reciprocal links are checked across pages. A malformed final page keeps the previous shelf. [Server checks](../server_tests.blood) use separate download and listen-only accounts.
- [ ] READ-01 · [EPUB tests](../spine_tests.blood) cover 4,096 chapter references, linear order, markup, whitespace, repeated destinations, malformed packages and late bookmarks. [Range tests](../epub_range_tests.blood) cover local and server EPUBs over 16 MiB, interrupted requests and edition changes. The loopback fixture transferred 1,084,514 of 26,250,338 bytes in five ranges. Desktop still loads all linear text before display. Check independent chapter loading and per-section budgets against Mobile.
- [x] READ-02 · [Section navigation](../reading_view.blood), [Contents](../contents.blood), Find, scroll saves and reflow are implemented. [Reader checks](../reading_tests.blood) cover native input and exact restoration. In a Linux window, scrolling saved section two, paragraph three. Resizing left the server revision unchanged. [Loopback checks](../server_tests.blood) verified section search, reopening on a match in section three and finishing at the final paragraph. [Recovery tests](../recovery_tests.blood) cover damaged sections and replaced device files. A disposable server retained the exact paragraph after skipping a malformed section and reopening.
- [ ] AUDIO-01 · [Live MP3 and M4B checks](../stream_tests.blood) cover both grants, seeks in both directions, token renewal and track boundaries. [Range tests](../range_tests.blood) cover dropped transfers, cancel, retry and changed files. [Measured waveform checks](../tools/test-waveforms) cover streaming-only access and reuse of validated levels from disk. macOS passed the range fixture on Apple Silicon and under Rosetta. Check full authenticated playback on macOS and Windows and the Windows interruption cases before closing this entry.
- [x] AUDIO-05 · [Connected playback](../stream_tests.blood) checks a 12-second save across a speed change, pause, seek, track transition, completion, close and stale decoder invalidation. [Recovery checks](../audio_sync_tests.blood) cover closing during a drag and a delayed finish before replay.
- [x] SYNC-01 · [Two clients](../client_tests.blood) check the local journal against the transmitted request, replay lost receipts, retain a later edit and resolve stale reading and listening saves without replacing newer positions.
- [x] ALONG-01 · [Validate](../timing.blood) map identity, generations, track order, spine hashes, bounds and gaps against Mobile. [Native and disposable-server tests](../timing_tests.blood) cover rejection and handoff.
- [x] ALONG-02 · [Continuous Read Along](../along_flow.blood) follows the recording across sections. [Reader tests](../reading_tests.blood) cover tall paragraphs, keyboard focus, reflow, gaps, scrolling, Contents and Rejoin audio. [Playback tests](../timing_tests.blood) exercise a matched paragraph seek during playback and reopening after refresh. Linux window checks covered playback at 1220 points and browsing and rejoining at 320.
- [x] ALONG-03 · [Handoff](../timing_tests.blood) and [saved place tests](../decision_tests.blood) cover switching both ways, held sessions, previous places, finish, reset, undo and conflicts. The [completion checks](../manual_progress_tests.blood) cover manual marks, reset scope and replay. The Linux window check used Manage editions at 1080 and 320 px.
- [x] AUTH-01 · Restore sessions from the OS credential store and clear them on sign-out or revocation.
- [x] TEST-01 · [Disposable HTTPS checks](../tools/test-server) cover users with different grants, stale revisions and discarded replies. [Range checks](../tools/range-fixture) interrupt audio transfers on loopback.
- [ ] TEST-02 · Exercise details, navigation, labels, focus, keyboard activation and size changes for each new view.

## Read, listen and organize

- [x] AUDIO-02 · [Linux decoder checks](../tools/test-audio-tempo) measure pitch, duration and source time at all eight speeds, during continuous playback and on two-hour seeks. [Server checks](../stream_tests.blood) verify 2.5× playback through a track change, the exact boundary save and a speed change near the end.
- [x] AUDIO-03 · Keep listening while browsing. Return from the compact player and stop it on account change.
- [x] AUDIO-04 · [Timeline checks](../chapter_tests.blood) cover chapter dots, a 41-hour recording, pointer and keyboard seeking and the current chapter in the accessibility tree. Verified elapsed and remaining times at 320 and 1080 points on Linux and macOS. Assistive technology testing on each OS is still pending.
- [x] READ-03 · [Reader tests](../typography_tests.blood) cover Web sizing, spacing, page width, per-section typefaces, retained position and separate marker preferences. Linux checks covered a restart, dark and light settings and a 320-point window.
- [x] SYNC-02 · [Bookmark tests](../book_edit_tests.blood) verify both formats, private notes, legacy confirmation, stale revisions and timed undo. Linux window checks cover jumps at 320 px, Add a note and a new time after the server expired a removal.
- [x] SYNC-03 · [Collection tests](../collection_tests.blood) cover personal lists, both formats, scope, shared lists, recovery and stale revisions. Linux window checks covered keyboard creation, removal at 320 px, rename, confirmation and deletion.
- [x] BOOK-01 · The book page has Web’s main layout, byline, metadata, edition details, account ratings and switching choices. Credits link to scoped directories. [Jacket tests](../server_tests.blood) cover edition ownership, dismissal and recovered saves. Linux window checks confirmed two distinct server jackets, the completion prompt at 320 and 1220 points, and keyboard rating after dismissal.
- [x] BOOK-02 · [Related shelves](../related.blood) use directory order, starting after the current volume and wrapping. [Checks](../shelf_tests.blood) cover fractional volumes, distinct works, linked editions, scoped covers and Back. [Playback checks](../device_tests.blood) keep the compact player running across related books and credits.
- [x] BROWSE-01 · [Home](../home.blood) shows Continue, In progress and Recently added. [Tests](../shelf_tests.blood) exercise both See all destinations, the latest active format, equivalent copies, delayed saves and keyboard navigation at 320–1220 points. Linux window checks covered device and disposable server libraries.
- [x] BROWSE-02 · [Library filters](../scope_tests.blood) keep valid choices on refresh and drop revoked views. The disposable account saw 57 books across libraries with 56, 1 and 0 books. Native checks covered keyboard selection and counts at 320 and 1080 points.
- [x] BROWSE-03 · [Author tests](../author_tests.blood) cover scoped profiles, portrait changes, keyboard expansion and series order with fractional, equal and missing numbers. The [HTTPS test](../server_tests.blood) retrieves a biography and portrait from a disposable server. Linux window checks covered Authors, the book byline and returning from a book at 320–1380 points.
- [x] BROWSE-04 · [Jacket checks](../jacket_tests.blood) cover tall, square and wide images. The library uses a monogram when artwork is missing.
- [x] BROWSE-05 · [Search and return tests](../search_tests.blood) cover Unicode matching, scoped results, counts before paging, scroll and keyboard focus after Back and delayed saves.
- [x] CAT-02 · [Refresh](../catalog_changes.blood) applies changes and removals together and reloads expired snapshots. [Loopback tests](../scope_tests.blood) retained the whole shelf until all 54 changes arrived. [Analysis checks](../analysis_tests.blood) refresh both editions without resetting the full or compact player.
- [x] CAT-03 · [Large-library tests](../large_library_tests.blood) cover 12, 24 and 48 books per page, Back, prefetch and texture limits. Linux checks used a 622-book HTTPS library and a separate 50,000-edition synthetic catalog.

## Account and library tools

- [x] AUTH-02 · [Sign-in tests](../login_tests.blood) cover address entry, restore cancellation and sign-out with pending changes. A [seven-second outage](../tools/test-login) checks catalog retries and logout after token expiry.
- [x] AUTH-03 · [Activity tests](../session_use_tests.blood) cover input, focus, renewal, sleep and closing. [Disposable playback checks](../stream_tests.blood) verify which ranges count toward recent use.
- [x] PREF-01 · [Account tests](../personal_tests.blood) verify switching, highlighting, finish defaults, storage and library totals, and revoking other sessions. Linux checks covered a stale session count, drafts and confirmation at 320–1440 px.
- [ ] MGMT-01 · [Activity and analysis](../analysis_tests.blood) cover active jobs, retry, pause, cancel, requests and expired results. [Conversion tests](../conversion_tests.blood) check server choices, job controls and removal for three output formats. [Save As tests](../tools/test-server) validate M4B and both chapter archives. [Waveform status tests](../wave_activity_tests.blood) cover the grouped queue, permission checks, individual and batch retries and live player updates. Verify successful speech processing and approval.
- [x] MGMT-03 · [Manage editions](../edition_views.blood) matches an ebook and audiobook, separates them and edits metadata. [Tests](../curation_tests.blood) cover permissions, recovery and keyboard review. Two clients on a disposable server verified the split, join, six edited fields and a stale save that kept the newer title.
- [ ] NET-02 · Native file and save dialogs use GTK, AppKit and Windows common dialogs. Verify Save As on macOS and Windows and add folder selection.
- [ ] MGMT-02 · Cover permitted administration, invitation, theme, matching, portrait, artwork, conversion and EPUB inspection workflows.
- [ ] MGMT-04 · Upload, preview, cancel and recover interrupted transfers. [Converted file exports](../download.blood) support cancellation and never replace the destination. Add original file exports.
- [ ] OFFLINE-01 · [Waveform tests](../wave_tests.blood) cover disk reuse after restoring permitted metadata, corruption, replacement and sign-out. Verify cold offline startup, automatic and manual downloads, storage limits, checksums, offline lease expiry and sign-out cleanup.
- [ ] OFFLINE-02 · Compare device and server positions after reconnecting. Keep the chosen place for the correct account.
- [x] OFFLINE-03 · Bound the account artwork cache and invalidate changed or revoked items.

## Native desktop verification

- [ ] UX-01 · [Keyboard tests](../form_focus_tests.blood) cover Settings, Reading and listening, Profile, and both appearance dialogs. Verified a previously skipped switch and 20 server themes in Linux at 320×480. [Navigation tests](../keyboard_tests.blood) cover Filters, Find, the book menu and focus after paging. Still cover remaining scroll views, dialogs and radio groups.
- [x] UX-02 · [Keyboard tests](../keyboard_tests.blood) activate author rows, search matches and paragraphs with Enter and Space. Escape stops at Home. Ctrl+Q or ⌘Q queues the latest reading or audio position or saves the device place before quitting.
- [ ] UX-03 · Verify contrast, focus, reduced motion, long titles, scaling, copy and screen-reader output.
- [ ] PLAT-01 · Support Linux, macOS and Windows media controls and audio output changes.
- [ ] PLAT-02 · Verify window restoration, menus and installable packaging on both architectures for each OS.
- [ ] TEST-03 · Record real-device playback, reader, accessibility and lifecycle results separately for all six targets.
- [ ] READ-04 · Optional extension beyond current Web text rendering. Display inert inline formatting and bounded illustrations.

## Scope notes

The existing APIs cover direct saves, streaming and verified handoff. Use native decoding, the catalog and individual author requests, local search and refresh polling. The audit found no need to require a transcoding service, sanitized chapter endpoint, waveform API, server name, bulk author lookup, server search or push events for these flows. Stream-only users retain their existing EPUB restrictions. Manual collection reordering, a sleep timer and the proposed on-device library need evidence of a shipped reference feature before they count as parity gaps.
