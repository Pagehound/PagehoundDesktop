# Pagehound Desktop feature status

Desktop signs in to a Pagehound v1 server or opens a persistent device library. The [parity checklist](Backlog.md) tracks outstanding Web and Mobile work.

Desktop follows the [web client](https://github.com/Pagehound/PagehoundServer/blob/main/docs/WEB.md), the [native server API](https://github.com/Pagehound/PagehoundServer/blob/main/docs/NATIVE.md), and the mobile [library rules](https://github.com/Pagehound/PagehoundMobile/blob/main/docs/Library.md) and [feature audit](https://github.com/Pagehound/PagehoundMobile/blob/main/docs/Parity.md). For appearance and wording, the running clients take precedence over early design drafts.

| Area | Available in Desktop | Still needed |
| --- | --- | --- |
| Home and library | Continue the latest unfinished edition, browse other active and recently added books, search across editions, switch between covers and rows, filter by format and progress, sort by title, author, last opened, date added or rating | Large-library scrolling |
| Authors, series and genres | Show server portraits, biographies and cached covers, browse both editions’ metadata, distinguish contributor and series IDs, open linked credits and related books, order numbered books including fractional volumes | Find and change portraits with permission |
| Collections and ratings | Create, rename and delete personal collections, add or remove a book, browse shared collections in order, rate a finished book, dismiss the prompt, set and clear stars | Bulk membership changes |
| Reading | Open supported EPUBs, browse contents, search paragraphs, adjust type, size, spacing and page width, show or hide the marker | Images and richer layout |
| Listening | Play, pause, skip 15 seconds, drag the waveform, jump to a chapter, change speed and bookmark without pausing, browse with a compact player | System controls |
| Switching formats | Switch between Read, Listen and Read Along at the same passage when verified server timings cover the text | Check multiple clients changing the same place while both are open |
| Bookmarks | Save, rename, revisit and delete a passage or time | Offline note editing |
| Appearance | Preview and apply separate light and dark themes, follow the system, switch at sunrise and sunset or use high contrast | Verify keyboard and screen reader behavior on macOS and Windows |
| Account | Store and restore a session through the OS credential store, read the offline privacy policy and clear the session on sign-out | Wider verification across operating systems |
| Management and activity | Uploads, sharing, Activity, Read Along analysis, joining and separating editions, quick metadata edits and audio conversion | Artwork edits, original file exports and administration |

## Home and book details

**Manage editions** offers [matching and quick edits](../edition_views.blood) on the server. Shared matches require management permission. A match involving a private edition is personal. Both editions must be in the selected library scope. The picker excludes existing matches and shows the affected audience before confirmation.

Metadata permission is independent. The editor changes the title, authors, first series and number, genres and description. Existing paragraphs keep their line breaks. Use **Add paragraph** for new lines because the native field flattens a multi-paragraph paste. Backspace edits one paragraph at a time. [Only changed fields](../curation.blood) go to the server. Desktop [saves the request](../edition_sync.blood) before sending it and reloads the catalog to pick up any changes to the match. After a lost response, retry requires the same editions, revisions and permissions. Discard removes the local request. [Two clients](../curation_tests.blood) check that an older edit cannot overwrite a newer title.

[Home](../home.blood) follows the last unfinished edition. A finished ebook can still have an audiobook in progress. **See all** beside **In progress** opens this same set in recency order. The ordinary **Finished** filter counts the whole book. **Recently added** shows six unstarted books, or the twelve newest books of any status when nothing is in progress. Its **See all** opens the full library by date added.

[Related books](../related.blood) use the selected library, including for cover requests. Series start with the next volume, then wrap. A book already shown in the series stays out of the author row. When there are fewer than two rows, Desktop also checks genres. With no match it shows other library titles. **Back** or Escape retraces the books you opened. **Library** goes directly to the shelf.

[Author profiles](../author_profile.blood) use the contributor ID from the selected library. Two editions may credit the same name in different libraries. Their books can appear together, but the portrait and biography both come from the selected ID. Desktop displays the biography as plain text on the first page. Opening a book and returning preserves an expanded biography. When the server removes a photo, Desktop drops its cached copy.

[Native tests](../shelf_tests.blood) cover scope, links, progress receipts and accessible targets. Desktop uses the places the server supplies. Web’s hidden listening state is absent from the native catalog.

Select a book, then choose **••• → Book details** to see each edition’s jacket, saved place and publishing information. Listen prefers the audiobook cover. [Artwork](../artwork.blood) loads the second image only for the open book, uses a separate cache entry when downloads are allowed and resumes a cover request interrupted by opening the book.

Desktop keeps the Web fan angles and stacking order. [Cover sizing](../details.blood) fits the whole image inside each slot, including landscape scans that Web crops to a portrait. A missing jacket gets a cloth binding and the title’s initial. List thumbnails and multi-book stacks use a book symbol.

When you finish a book, [the rating prompt](../rating_offer.blood) uses the stars on the book page. A server finish waits for confirmation. **Maybe later** dismisses the prompt for both editions in this session. Dismissal never submits a rating. Reopening the app or recovering a pending save does not create a prompt. [Device tests](../device_tests.blood) cover playback ending while browsing. [Server tests](../server_tests.blood) cover late replies, refresh and dismissal.

## Library search

Search checks both formats of a book, including contributors, narrators, series, genres, tags, identifiers, publisher and collection names. A library selection limits which editions can match. A linked book contributes one result. When browsing authors, series, genres or collections, the count refers to the groups on that screen.

As on Mobile, search ignores case and surrounding spaces. “Straße” matches “STRASSE”. Accents and punctuation still matter. Desktop uses Unicode 17 data built into the app. [The generator](../tools/search-tables) runs only when updating the tables. Search leaves display names, server IDs and Read Along word positions unchanged.

Returning from a book keeps the search and filters. When a save moves a book in **Last opened**, Desktop finds its new page. If it no longer matches, focus goes to another result or to Search when the list is empty.

## What the catalog test proves

The [catalog reader](../catalog.blood) stages all pages before replacing the library. It checks track sizes, block digest format, ordered offsets and positive audio durations. A listen-only account can see an ebook with an empty download path. After the last page arrives, every linked ebook and recording must point back to each other, even across libraries. A malformed link or track leaves an existing library in place. An access change clears it until a new snapshot confirms the grants.

[Catalog tests](../catalog_tests.blood) cover revisions above 2⁵³, aliases, migration and listening holds, previous places, text profiles, job checkpoints and bookmark coordinates. Desktop keeps the supported numeric anchor fields and reset flag. It discards locator text. A change to the account’s finish preference leaves access intact. The native Linux **Refresh** action kept the query and matching book in a 56-book library on a disposable server.

The [sample catalog](../fixtures/catalog.json) splits six editions across two responses. Only reciprocal ebook and audiobook links produce a single work. The **Read Along** filter tests format availability. Synchronized playback also requires usable audio, text and verified timing coverage. Sorting changes display indices without changing the book that owns a bookmark or playback position.

[Listen](../waveform.blood), the compact player on wide windows and Home draw 96 bars from the [recording’s measured levels](../wave_levels.blood). Desktop gives the open player priority over background requests for books in progress. A flat line keeps seeking available on older servers and for unmeasured recordings. Read Along keeps its simple progress bar.

[tools/test-waveforms](../tools/test-waveforms) runs against a disposable server with a synthetic MP3. It verifies a stream-only account can seek, receive the measured shape and reload it from disk with the same catalog metadata. Desktop checks the edition, account, generation and level count before reuse. The 200 MiB budget is independent of the artwork cache. A cold start still requires the server to load the catalog.

The [player](../listen.blood) reads chapter times from the audio edition, including on books without an ebook. Listen marks chapter starts above the waveform and keeps every chapter in the list, even when the dots would overlap. Both timelines support drag, one-second arrow steps and Home and End. The accessibility label names the current chapter and the range uses seconds. The [native decoder](../stream.c) changes tempo without transposing the narration. The compact player holds the active recording independently of the selected book. [Playback tests](../stream_tests.blood) exercise track changes, seeking and a continuous clock while browsing.

The [device library](../device_library.blood) stores file references, collections and reading state locally. EPUB, MP3, M4A and M4B imports stay separate from the server catalog. Local books do not have server alignment maps. The source tree keeps synthetic books as test inputs only.

The [native controls](../icons.blood) use Pagehound Mobile’s icons for Read, Listen, Read Along, Library, Books, Authors, Series, Genres and Collections. The library tabs and reading modes each show labels when the whole group fits. The [control tests](../mode_tests.blood) check accessible names, selection and keyboard focus across window sizes.

The [library tests](../browse_tests.blood) exercise the catalog rules without a network connection. In a separate local check, a disposable Pagehound server supplied 13 full-catalog pages of invented data. Blood decoded 616 editions into 615 works and five collections, preserved the 64-bit generation, sorted the Salt Coast series and found a narrator across both formats. That earlier test used saved responses. The HTTPS test below exercises the live client.

## Theme and Style

The palette opens **Theme** and the half-filled circle opens **Style**. Both are also under **Settings → Appearance**. The [sample preferences](../fixtures/appearance.json) use the server’s IDs. An empty theme ID follows the server default. For the dark theme, `night: "same"` follows the light selection even when it changes, while `night: ""` independently follows the server default. The [appearance tests](../appearance_tests.blood) cover preview, playback and cancellation.

**Tab** and **Shift+Tab** scroll through Settings and stay inside an open Theme or Style dialog. Arrow keys preview a choice. **Escape** cancels the preview and returns to the button that opened it. The [keyboard tests](../form_focus_tests.blood) cover 20 server themes, separate light and dark choices, resizing, switching formats and canceling account changes.

**System** reads the Linux desktop portal through GIO (`libgio-2.0.so.0`), macOS appearance preferences or the Windows app color preference. It starts with light colors if the preference is unavailable. On Linux a portal timeout keeps the last known choice.

**Day & Night** estimates local sunrise and sunset from the time zone using [the same reference coordinates as Web](../fixtures/zones.json). On Windows the app uses ICU when available to map the zone name. An unknown zone falls back to light from 6 am to 6 pm local time. If the local time offset is unavailable, the app follows System.

## Server support

| Native v1 API | Desktop today | Next test or implementation |
| --- | --- | --- |
| `info`, `session`, `refresh`, `session/activity`, `logout` | HTTPS sign-in, credential-store restore, rotation, coalesced [activity on use](../session_use.blood) and sign-out here or on other devices | Offline server access |
| `catalog`, `changes`, `covers`, `authors`, `portraits` | Full and incremental refresh, account and grant checks, authenticated artwork, search, filters and groups | Large-library scrolling and memory use |
| `appearance`, `reading` | Save Theme, Style, the paragraph marker and switching choices with revision checks | Verify native assistive technology on each platform |
| `files` | Verify permitted downloads or request selected byte ranges, search and navigate by section | Loading one chapter at a time and inline images |
| `files`, `playback` | Authenticated streaming, chapter jumps, speed and seeking across tracks with the bundled decoder | Device controls and offline playback |
| `maps`, `change` | Verify timing maps, follow the live clock, rejoin narration and move between formats with consent. Journal and retry saves, resolve competing times, return to an earlier place, finish, reset and undo | Offline changes |
| `change`, `items` | Rate and clear both editions, set per-book switching, save a time or passage, jump, edit private notes, remove and undo | Bulk edits and offline changes |
| `change`, `catalog` | Create, rename and delete personal collections. Add a visible edition or remove the visible members of a book. Recover interrupted edits. | Bulk collection edits |
| `change`, `items`, `catalog` | Match or separate editions, edit six metadata fields and reload after a conflict | Advanced metadata and cover editor |
| `activity`, `manage`, uploads and output | Native uploads, sharing, Activity, waveform retries, audio conversion and Read Along analysis controls | Library management and administration |

The [session client](../server.blood) loads the full library at sign-in. **Refresh** requests changes since the last confirmed snapshot. [Desktop](../catalog_changes.blood) keeps that snapshot in memory for the current connection, separate from pending edits. It replaces changed editions, removes deleted editions and updates collections together after the last page. Recovery, unsupported servers and incomplete pairs use a full load.

[Refresh tests](../catalog_change_tests.blood) cover changed bookmarks, token rotation, failed pages, conflicting IDs and revoked access. A [disposable server](../scope_tests.blood) changed 53 titles and removed one book across two pages. All 57 original books stayed visible through page one. The final shelf had 56. [Individual edition checks](../analysis_tests.blood) refresh analysis and timing map IDs without interrupting playback or changing a saved place.

If the server rejects the previous snapshot (HTTP 410), Desktop hides the old library and immediately starts a full load. If a cursor expires during a load, Desktop discards partial pages and retries after 0.3, 0.6, 1.2 and 2.4 seconds. It skips retries that would start 15 seconds or more after the first request. Changed permissions have a separate one-restart limit. A temporary connection failure alone keeps the previous complete library. A snapshot can hold up to 1,000 server pages, 50,000 editions or 96 MiB of JSON, whichever limit comes first. Refresh applies the same limits to a merged library.

**Filters → Books per page** offers 12, 24 or 48 books. The session starts at 24. Directory pages keep 24 rows. A page change loads current artwork first, then up to four jackets or author photos from the following page. The shelf holds up to 73 jacket textures (352 × 528 maximum), 48 square portraits (160 × 160 maximum) and 24 cover fans. Back restores focus and scroll by book. If the order changes, Desktop finds the book on its new page.

[Large-library checks](../large_library_tests.blood) exercise 616 editions, forward and backward paging, focus and artwork eviction. A Linux window connected to a disposable server showed 622 books and restored the same row on page two. Run `PAGEHOUND_LARGE_TEST=50000 tools/blood-linux test -k 'large library synthetic catalog ceiling'` to exercise 1,000 in-memory responses. On Linux x86-64 this run loaded in 1.69 s and peaked at 829 MiB of resident memory. Opening the last page took 3 ms and 40 simulated scroll steps took 11 ms. Those timings exclude the network and GPU rendering. Library metadata and hardware affect the results.

**Settings → Reading and listening** uses one versioned save for all three choices on servers with native management. Earlier servers can save switching and paragraph marking through `reading`. [Account tests](../personal_tests.blood) verify conflicting edits, a lost reply, and a session added after confirmation. Only a new confirmation signs out the two other disposable logins.

**Settings → Activity** groups waveforms, Read Along analysis and conversion jobs under each book. It shows the estimated wait when the server knows it. With analysis permission, select **Try again** for one failed measurement or **Try all again** for a group of more than three. The player checks for progress every six seconds while visible and waiting. It stops while the server rests between jobs. A [disposable server test](../tools/test-waveforms) checks that a newly measured shape appears without reopening the book or moving its playhead. Earlier servers with no measurement status keep their existing job list.

**••• → Read Along analysis** checks both current editions before showing available actions. The [analysis tests](../analysis_tests.blood) exercise reader requests, a lost response, a second account, administrator cancellation, private book restrictions, rejection and replacement of an old timing map. On a Linux test server with no speech model, Desktop displayed the server error, retried, paused and canceled a job. A newer server can also let the requester cancel a pending job. Desktop checks the job ID and revision on opening, keeps the same job selected across refreshes and honors explicit denials. A full analysis run with a speech model still needs verification.

**••• → Convert audio** shows the formats, bitrates and channels the server offers for that recording. Activity opens the current controls for a job. The book also lists retained copies outside the latest 80 jobs. [Tests](../conversion_tests.blood) cover pause, resume, retry, cancellation, removal, stale revisions, lost responses, token rotation and keyboard access to conversion options. The disposable HTTPS server produced M4B and both MP3 and Opus chapter archives. Choose **Save as…** from either screen to save a finished copy up to 16 GiB under a new name. Desktop streams into a temporary file in the selected folder. It checks the job tag, type and exact byte count before publishing the file. The job tag identifies the copy. It is not a file checksum. If interrupted, start the download again.

[tools/test-server](../tools/test-server) opens the saved M4B with ffprobe and verifies both ZIPs. [tools/test-export](../tools/test-export) exercises a 35 MiB transfer, a competing file, cancellation, permission loss and malformed replies over loopback HTTPS. Native dialog and download checks on macOS and Windows remain open.

The [collection tests](../collection_tests.blood) use the disposable upload server. They drop both replies to **Create and add**, switch accounts before each retry, then add an audiobook from the shared library and remove both formats from All books. The server supplies the new membership order and revision after each edit. The book stays open during a collection refresh.

### Reading

**Text** on the top bar previews the current paragraph. Read and Read Along share [text settings](../typography.blood). The defaults match Web’s Source Serif at 22 px. Choose 10–32 px, normal or wide line spacing and a standard, narrow or wide column. Changing the layout keeps the current paragraph and does not request a progress save. The paragraph marker follows the account setting.

**Book’s own** checks the first paragraph and body in each section for [font family hints](../publisher_face.blood). Desktop recognizes Source Serif, Literata, Atkinson Hyperlegible and generic serif and sans families. It falls back to Source Serif when no supported family is available. It considers up to four styles before the first paragraph, with a 128 KiB limit per stylesheet and a 1 MiB budget for linked CSS in each EPUB. Chapters that share a stylesheet reuse its parsed rules. It never runs CSS or opens a font from a book.

The [reader](../epub.blood) accepts one EPUB file up to 128 MiB, with up to 4,096 chapter references and 8 MiB of chapter markup. The [package reader](../epub_package.blood) counts all direct references in the reading order toward this limit. Nonlinear references have no saved position. Images, missing sections and repeated chapters keep their positions. Each paragraph retains its zero-based linear spine and paragraph number. The [section view](../reading_view.blood) lays out the visible paragraphs and nearby text. [Native input tests](../reading_tests.blood) cover a 50,000-paragraph section. In **Read**, Desktop saves the top paragraph 450 ms after scrolling stops. Clicking a paragraph or choosing a passage saves it directly. Opening a book or resizing the window leaves the saved place alone.

Desktop verifies the size and block digest of complete server downloads through 16 MiB. For larger EPUBs, the [range reader](../epub_ranges.blood) reads the ZIP directory and selects the package, linear text, navigation and linked stylesheets. The server must return HTTP 206 with the exact byte range, total size and edition tag for each 256 KiB window. The client validates the track against its edition generation before requesting or accepting data. It checks individual ZIP entries when decoding them. It cannot recompute the digest of the skipped bytes.

Large local books use the same reader. Import reads the package and optional jacket. Opening the book reads the text from the selected file. Large books require a single-disk ZIP32 archive, at most 8 MiB of directory data, 16 MiB of selected ZIP records and 32 MiB of distinct windows per open. The reader loads all linear text before display for whole-book search, progress and timed reading. A chapter can use the remaining 8 MiB markup budget, including repeated references.

The [disposable HTTPS check](../tools/test-server) opens a 25 MiB book with a damaged middle chapter and a linked stylesheet. The [instrumented server](../tools/range-fixture) served 1,084,514 bytes in five requests. Local import and reopening produced the same text, fonts, locations and contents. In the native Linux window, a 1,440 px page reflowed at 375 px. After a restart, **Read** returned to the second paragraph of the third section.

[Keyboard navigation](../keyboard_tests.blood) scrolls to the focused filter, chapter, passage or text setting. Arrow keys move between choices. Enter or Space applies the focused filter, reading mode or playback speed. Ctrl+F or ⌘F opens Find in an EPUB, including when the controls are hidden. Pressing it again keeps the query and results page. Read Along keeps playing while Find is open. Selecting a passage takes you to that text.

On Linux, a disposable HTTPS library at 430×550 opened a whole-book result at the fourth paragraph. Alt+Left returned to Home with that location. Device tests quit and reopen the stored book. Server tests check that the last paragraph or playback time enters the save queue. An interrupted connection can still leave a save pending.

The [reading footer](../quiet_reader.blood) uses the section label and an estimate of whole-book progress. It counts characters once per EPUB and tracks the offset within a paragraph while scrolling. In Read Along it follows the timed word or the passage being browsed. Unreadable sections do not contribute to the count. Only a completed ending in an intact book can show 100%. Opening the controls leaves the saved place alone. [Reader interface tests](../quiet_reader_tests.blood) exercise both views, keyboard focus, long titles, narrow windows and chapter boundaries.

**Contents** lists readable sections and marks gaps as unavailable. In books with more than 32 entries it opens near the current chapter and shows up to 32 entries at a time. Desktop reads plain labels from a local NCX file or EPUB navigation document up to 1 MiB, falling back to a short excerpt. **Find** searches this section or the whole book locally. **Text** controls size, typeface and the paragraph marker. **Finish book** saves the final paragraph as finished when the ending is readable.

If a chapter is missing or malformed, **Contents** marks it unavailable. You can skip it, go back or search the remaining text. Desktop keeps the original section numbers and never saves a gap as a paragraph. A damaged ending disables **Finish book**. Server books still support manual completion. Device books need a readable ending to finish. Read and Listen remain available separately when a damaged section prevents Read Along.

To retry a repaired copy, refresh the server library or add the updated local file again. [Device places and bookmarks](../recovery_tests.blood) keep their section and paragraph across repairs. If a changed file has only a legacy row number, choose where to resume. An unresolved bookmark stays in the list.

**Read Along** [follows the recording](../along_flow.blood) across section boundaries. Scrolling, Contents and Find let you browse without moving the recording or changing the saved reading position. Playback continues to save normally. **Rejoin audio** restores following. Selecting a matched paragraph seeks to it and preserves play or pause. During gaps the last timed passage stays in view without a marker. For paragraphs taller than the window, Desktop estimates the visible line from the matched word’s position in the paragraph.

[Sign-in tests](../login_tests.blood) cover bare hostnames, per-field validation, restore cancellation, sign-out with pending changes, and expired sessions with private or shared libraries. On Linux, [tools/test-login](../tools/test-login) runs a loopback HTTPS server that returns HTTP 410 for seven seconds. It checks the retry intervals, one password submission across **Retry library**, and logout with a rotated token. The first sign-in stays in memory until the complete catalog arrives. **Stop loading** during an automatic catalog restore keeps the saved sign-in.

[Network tests](../tools/test-network) hold a cover request open until the server receives a playback checkpoint. Desktop cancels the waiting cover and queues it once more if it still belongs on screen. The player uses a separate range request. When both requests expire together, one token renewal resumes both. Uploads and other account changes still share a queue.

Account settings recognize complete JSON errors up to 8 KiB with a matching HTTP status. The app supplies its own message and keeps uncertain saves in the verification flow. The Linux fixture checks oversized, truncated, stalled and malformed responses. Both Windows architectures passed compiler checks. WinHTTP runtime coverage remains open.

On Linux, run [tools/test-server](../tools/test-server) with the path to a built Pagehound server, or place the release build in the sibling Pagehound checkout. The script uses OpenSSL, Python 3, curl, FFmpeg and Bubblewrap. It creates a temporary loopback server with disposable accounts, 54 generated EPUBs, two multi-track MP3 books, an M4B and a matched ebook and recording. The test checks certificate and hostname rejection, pagination, artwork, token rotation, opening an EPUB, account style changes, sign-out and an empty library. It drops an accepted position receipt, restarts the session and checks a later rewind against a fresh snapshot. Both download and streaming grants exercise playback, seek, pause, resume, track transitions and completion on a silent sink. Only the isolated test process trusts the temporary certificate.

The [two-client test](../client_tests.blood) signs in twice to one disposable account with separate local journals. It drops a successful reply, retries the same request after signing in again and checks the saved paragraph from the other client. A later edit gets its own request ID once the first save is confirmed. If someone else has moved ahead, **Use server** clears the pending edit and reloads the library. Opening the book restores the latest place. The same test checks a listening seek against a stale reading save, then switches the direction.

The [range tests](../range_tests.blood) run against a separate [loopback fixture](../tools/range-fixture) with synthetic credentials. The player requests 256 KiB at a time and verifies the byte span, total length, entity tag and body size. A dropped connection gets one retry after a second. Pause cancels the retry. A rejected recording offers a library refresh. The server suite also expires a test access token after playback starts, checks that renewal keeps the same decoder and seeks across an MP3 track boundary in both directions. Linux runs both suites. The current decoder still needs the same network recovery checks on macOS and Windows.

The [tempo test](../tools/test-audio-tempo) captures decoded MP3 and M4B audio on Linux with SDL’s disk driver. It compares the signal with timed reference tones at all eight speeds from 0.75× to 3×. It also checks the playback clock, three uninterrupted minutes of source audio at 3× and seeks two hours into both formats. For MP3, variable bitrate MP3 and M4B, it verifies the sound after resuming two seconds beyond a deliberately short duration estimate.

The [connected player](../stream.blood) saves after 12 seconds of playback and on pause, seek release, track change, completion and close. Changing speed preserves elapsed time. If playback has passed a track’s estimated end, Desktop lets the remaining audio finish and applies the speed on the next decoder start. Pause, resume, a canceled seek and connection retry keep the actual time in the open player, including the compact player. Saved progress stays just inside the track until its audio ends. Closing the player loses any extra time beyond the estimate. Closing during a drag saves the position before the drag. A server move invalidates the old decoder before another clock reading can replace the new position. [Playback tests](../stream_tests.blood) check server revisions while the decoder runs. [Recovery tests](../audio_sync_tests.blood) hold a seek receipt until after completion and replay, then check that the server can mark both editions finished before saving the new listening time.

The [timing tests](../timing_tests.blood) verify the edition generations, ordered tracks, word counts and hashes of all spine entries, and each anchor’s paragraph and time. A gap starts one millisecond after an isolated anchor. The [disposable fixture](../tools/seed-map) uses a silent 46-second recording and four paragraphs with known word offsets. Selecting paragraph three of Night Mail moves the server’s listening position to 0:12. Seeking to 0:07 sets the reading position to paragraph two. The test also checks a gap, consent, marker-off following, browsing during playback, rejoining and reopening after refresh.

The [bookmark controls](../bookmark_views.blood) use the server’s removal deadline and HTTP Date to show remaining time on a local monotonic timer. When a proxy omits Date, Desktop counts a minute from its first request. The server decides whether an undo is still valid. Servers without note support require confirmation before permanent deletion.

The [book edit tests](../book_edit_tests.blood) exercise paired ratings, quick successive clicks, clearing stars and stale revisions. After a follow change breaks a tie, the test chooses which place to use. It saves an EPUB paragraph and a time during Read Along playback, edits a note, restores a deleted bookmark, refreshes the library and jumps to each saved place. It also drops two responses. The rating retries with the same ID after sign-in. The private note is checked against the server copy without writing note text to disk. A separate playback test loses the response to a seek just before the recording ends and verifies both editions finish after reconnecting with the account’s mark-read setting enabled.

The [progress tests](../decision_tests.blood) return to a displaced place, reject a stale return and retry a lost response after a new sign-in. A separate account resolves competing listening times. On older servers Desktop warns that finishing audio moves playback to the end and offers Undo when the previous positions are available.

With `progressActionsV1`, [completion changes](../manual_progress.blood) preserve positions and anchors. The server checks both editions even for a change to one. Choose **Both** explicitly to apply a change to both formats. Confirmed resets keep bookmarks and clear previous places. [Compatibility tests](../manual_progress_tests.blood) cover all three switching preferences, server upgrades and downgrades, a saved manual finish, natural completion and a canceled seek. [Playback tests](../stream_tests.blood) replay from the start after a natural end and Mark unfinished on single and multiple tracks. A newly opened audiobook offers replay at the end or in the last ten seconds of a recording longer than fifteen seconds. A manual finish follows the same audio rule. An explicit seek overrides replay. A finished edition puts the whole visible work under Finished. Clear filters keeps the search, scope, sort and layout.

## Next steps

1. Recover interrupted uploads after quitting.
2. Make server books available offline and add controls for managing downloads.
3. Complete permission-aware management and activity views across the [six platform targets](Build.md#platform-checks).

## Private libraries and uploads

**Filters** lists the libraries you can browse. Each count includes all books in that library before search, format and progress filters. A linked ebook and recording count once in the same library. If they belong to different libraries, each counts the book once. With a private library, choose **Shared** to see the individual shared libraries.

**Refresh** keeps your current library, search, layout, sort and filters when you still have access. It returns to the directory if your group disappeared and to **All books** if the selected library is no longer available. [Library tests](../scope_tests.blood) cover a renamed library, an expired snapshot, a lost grant, an empty library and signing out.

Desktop negotiates private library support at sign-in. Filters apply to editions before search, grouping, artwork and counts. A book can have a private ebook and a shared audiobook. Each lock refers to one format. The server decides which libraries and actions the account can use.

The native chooser accepts one EPUB, M4B or M4A, or up to 512 MP3 tracks. The local limits are 128 MiB per EPUB and 8 GiB total. The server may impose smaller limits. Desktop sends one chunk at a time and shows the server’s track order. If the server finds a companion, the default is Keep private. A readable identical edition can be opened even without permission to contribute to its library. Changing the destination requires a new review. A removed destination never switches to another library automatically.

From Editions, eligible accounts can review sharing, moving an edition back to Private, withdrawal or deletion. Share series separates available editions from skipped ones. Confirmation is tied to the preview and to one operation ID. The [transfer tests](../transfer_tests.blood) exercise changed permissions, reordered tracks, busy inspection, retry, confirmation and cancellation. [The upload integration test](../tools/test-uploads) uses disposable users and an HTTPS server with private libraries enabled. It checks both users’ views and replays lost upload and share replies. [Direct save tests](../direct_tests.blood) cover a visible edition whose companion is unavailable.

Desktop currently keeps the upload screen open during transfers. An interrupted draft cannot resume after quitting. A saved confirmation can be retried on the same account. Windows native picker and live Windows network behavior still need an interactive run. The Linux file chooser requires GTK 3.
