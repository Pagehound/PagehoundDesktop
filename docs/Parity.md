# Pagehound Desktop feature status

The native Blood app opens the four books bundled with it. Changes last for one session. There is no account connection or background sync.

Desktop follows the [web client](https://github.com/Pagehound/PagehoundServer/blob/main/docs/WEB.md), the [native server API](https://github.com/Pagehound/PagehoundServer/blob/main/docs/NATIVE.md), and the mobile [library rules](https://github.com/Pagehound/PagehoundMobile/blob/main/docs/Library.md) and [feature audit](https://github.com/Pagehound/PagehoundMobile/blob/main/docs/Parity.md). For appearance and wording, the running clients take precedence over early design drafts.

| Area | Working with the samples | Still needed |
| --- | --- | --- |
| Home and library | Resume a book, search across editions, switch between covers and rows, filter by format and progress, sort by title, author, last opened, date added or rating | Home shelves, library selection, permissions, large-library scrolling and incremental refresh |
| Authors, series and genres | Browse both editions’ metadata, distinguish contributor and series IDs, order numbered books including fractional volumes | Portraits, biographies, linked credits and artwork caching |
| Collections and ratings | Create, rename and delete personal collections, add or remove a book, browse shared collections in order, set and clear stars | Bulk membership changes, server writes and conflict recovery |
| Reading | Open the sample EPUB chapter, search paragraphs, choose type and size, show or hide the marker | Multiple spine items, contents, images, reflow, spacing and measure |
| Listening | Play, pause, skip, seek and scrub a waveform from local PCM audio | Range requests, compressed formats, chapters, tracks, speed and system controls |
| Switching formats | Switch between Read, Listen and Read Along at the same passage when local timings cover the text | Verify server cue maps and follow settings, handle gaps, held places, finish actions, undo and other devices’ changes |
| Bookmarks | Save, rename, revisit and delete a passage or time | Private notes, server restore deadlines and synchronization |
| Account | Preview Paper & Ink and Autumn in light or dark mode, read the offline privacy policy | Sign-in, account preferences, system appearance, sign-out and removal of cached data |
| Management and activity | No server operations | Permission-aware matching, analysis, metadata and artwork edits, uploads, conversions, jobs, exports and administration |

## What the catalog test proves

The [sample catalog](../fixtures/catalog.json) splits six editions across two responses. Only reciprocal ebook and audiobook links produce a single work. The **Both formats** filter tests format availability. **Read Along** also requires usable audio, text and verified timing coverage. Sorting changes display indices without changing the book that owns a bookmark or playback position.

The [native controls](../icons.blood) use Pagehound Mobile’s icons for Read, Listen, Read Along, Library, Books, Authors, Series, Genres and Collections. The library tabs and reading modes each show labels when the whole group fits. The [control tests](../mode_tests.blood) check accessible names, selection and keyboard focus across window sizes.

The [library tests](../browse_tests.blood) exercise the catalog rules without a network connection. In a separate local check, a disposable Pagehound server supplied 13 full-catalog pages of invented data. Blood decoded 616 editions into 615 works and five collections, preserved the 64-bit generation, sorted the Salt Coast series and found a narrator across both formats. The test harness supplied saved responses. Desktop has no network client yet.

## Next steps

1. **Connect read-only.** Use a disposable HTTPS server to test discovery, sign-in, protected token storage and logout. Keep requests bound to the chosen server, check grants and page cursors, and replace a cached snapshot only after the full response validates. Test revoked access, changed generations and interrupted refreshes.
2. **Open server media.** Read permitted sections and audio ranges through native controls. Keep the two edition records and their places. Only move between verified locations when the server allows it or the reader chooses to follow. Test gaps, different editions and stale responses.
3. **Sync changes.** Journal operations before sending them. Reconcile revision conflicts, retries and receipts for places, bookmarks, stars and collections. Test with two disposable clients, including a restart during a write.
4. **Complete the remaining screens.** Compare the reader, home, account, activity and management tools with both mobile clients and the web app. Check administrator and limited-access accounts separately. Repeat keyboard, accessibility, playback and packaging checks across the [six platform targets](Build.md#platform-checks).
