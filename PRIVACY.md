# Pagehound Desktop privacy policy

Last updated December 31, 2026

You can sign in to your own Pagehound server or open your own files offline. Pagehound Desktop has no ads, analytics or automatic crash reporting. The app does not send your library or reading history to its developers.

## On your device

When you choose On this device, Pagehound reads the files you select. Add folder lists files directly inside the chosen folder and checks which books are new or changed. Desktop skips hidden files, links and subfolders. It imports the selected books after confirmation and never watches the folder. It stores their paths, sizes, modification dates, book details, reading and listening positions, bookmarks, ratings and collections in device-books.json in your Pagehound data folder. It can save embedded covers there as separate images. It also remembers which library to open. It does not scan your folders or upload device books automatically.

Playback uses your computer’s audio output. Pagehound can keep recording offsets in memory to speed up seeking. It does not use your microphone.

While the player is open, system media controls can show playback status and available actions. Windows receives those details. On macOS, Now Playing also receives the name Pagehound, speed, duration and position. On Linux, other apps in your desktop session can use MPRIS to control playback and see the same information plus a temporary track number. To turn off MPRIS on Linux, set PAGEHOUND_NO_MPRIS=1 before starting the app.

Pagehound keeps the book title, author, cover, file path, account and server details out of these controls.

Desktop saves the typeface, text size, line spacing and page width in typography.json on this computer. It saves the window width and height in window.json. These settings apply across libraries and remain after sign-out. Desktop checks local EPUB styles for font names. It doesn’t load font files from books or contact font providers.

System style reads your computer’s light or dark preference. Day & Night uses your computer’s clock and time zone to estimate sunrise and sunset locally. Pagehound does not request location access.

Errors can appear in the app or in the terminal you started it from. Pagehound does not save a diagnostic log. Your operating system and graphics driver may keep their own logs, crash reports or cache files. Accessibility tools such as screen readers may read text displayed in the app.

## Your Pagehound server

When you choose Sign in, Desktop checks the HTTPS address you entered. If it identifies a Pagehound server, Desktop sends your username and password to that server. Only enter the address of a server you trust. Desktop saves your server address, server and account identifiers, private library setting and access and refresh tokens in macOS Keychain, Windows Credential Manager or Linux Secret Service. It uses that session to reconnect automatically when you launch Desktop. A local marker associates the saved session with this installation. Desktop never stores your password. If secure storage is unavailable, Desktop can keep the session in memory until you quit.

Convert to EPUB sends your file name search and selected file identifier to your Pagehound server. The server keeps a preview for your account for up to an hour. Adding the edition makes the EPUB available to everyone with access to the source library. Previewing text does not record reading progress.

When you open Administration, your server sends its settings, library names and account management information, including users and their access. Desktop keeps the settings in memory while the panel is open. Saving sends the reviewed section and its revision to your server. A manual scan sends a separate request.

Users lets administrators search the returned list on this computer. The server supplies device descriptions, expiry times and identifiers for sign-out. Creating a user or resetting a password sends the new password to your server over HTTPS. Desktop masks the password, omits it from the review screen and clears the password field after submission or discard. It does not save that password to disk or the credential store. Signing out this computer removes its saved session, downloads and offline places.

When a manager adds a reader, Desktop sends the new username, password and selected shared libraries to the Pagehound server. Desktop masks this password and does not save it to disk or the system credential store. Closing the form clears the draft. If the server’s reply is lost, Desktop does not automatically repeat the request.

Find image suggests a search from the book title and author or the author’s name. You can edit it first. When you submit the search, your Pagehound server sends the search text to the selected catalog, Open Library or Audible. This can disclose titles from a private library. Desktop requests previews from your server. Browsing results and going back do not save an image.

When you choose a file with Upload image, Desktop sends the entire image, including any embedded metadata, to your Pagehound server for preview. It uses a generic filename. The server may keep the preview until it expires, even if you go back. Save replaces the cover or portrait for the audience shown. Restore original removes that change.

When you open an author, Desktop requests their profile from your server. The biography stays in memory while you browse that author’s books. Desktop also keeps recently displayed covers and author portraits in memory. With download permission it can also store thumbnails in the artwork folder in your Pagehound data folder, up to 512 images or 64 MiB. Other people using your computer account may be able to view these files. Refresh checks artwork again, as does opening a cached image after a day.

Desktop also requests loudness measurements for audiobooks you open or have in progress. It saves them in the waveforms folder, up to 200 MiB, even for streaming-only accounts. These files contain recording identifiers, durations and sound levels. They contain no playable audio. Desktop removes outdated files when it loads a different account or learns that a recording changed.

Desktop requests your library, collections, covers, saved positions, bookmarks, ratings and preferences. Choosing Read loads a permitted EPUB into memory. For matched books, Desktop may also load the ebook when you choose Listen. It checks the text against a timing map from the server. Listen and Read Along request portions of a recording as you play or seek. Your server can see your IP address, which files you request and when you use Desktop. Desktop sends an empty activity request when you return to the app and groups interactions over ten minutes. Leaving the window or quitting can send a final report for recent use. Idle windows send no activity reports. Your server operator controls server records, logs and backups.

Searches and filters run on your computer. Desktop sends your reading and listening positions to your server. These include the edition, section and paragraph or playback time, and whether you finished the ebook or recording. For matched books, Desktop can include a timing map ID and a word number. Your server may move both editions according to your follow setting or your choice of starting position. Desktop saves on page changes, during playback and when you pause or seek.

Before sending a position, Desktop writes the pending change to your user account’s Pagehound data folder. This record includes edition identifiers, revisions, the position, a request ID and any choice to move the other edition. If you resolve a listening conflict, return to a previous place, mark a book finished, reset or undo a change, this record can also include the action, the other session’s identifier and the places you confirmed. It contains no password, token, book text or recording. A confirmed save clears the record. An unconfirmed save can survive quitting or signing out so Desktop can retry it when you sign back in to the same account. Desktop asks before retrying a position or progress change from an earlier session.

Keep offline stores the EPUB or audiobook tracks, title, author, chapter names, edition and library identifiers, file checksums, reading or listening position, completion status and access dates in the downloads folder. If you download Read Along timing, Desktop also stores the correspondence between words and audio times, the edition match and your switching preference. Anyone with access to your computer account can read these files. Desktop requires the matching saved login to open them and checks server access at least every seven days. Access can change while you’re offline. Desktop removes copies when it learns you’ve lost access.

If you enable automatic downloads, Desktop requests files from all libraries you can access while the library is idle. It may use battery power or a metered connection. The downloads folder stores your choices for this saved sign-in and hashes of the identifiers of downloads you remove. That keeps removed books and timing from downloading again unless you save them manually. Remove all turns off automatic downloads.

Offline Read Along saves your listening time. Removing either edition removes its timing. When an audiobook transfer pauses or the app closes, Desktop keeps complete tracks, any complete 512 KiB blocks of the current track and a list of what’s left on your computer. To resume, it checks the saved bytes and requests the rest of the track from the server. Cancel the transfer or remove the unfinished audiobook in Settings → Downloads to delete them. When you reconnect, Use offline place sends the chapter and paragraph or the listening time and completion status to your server. Depending on your server settings, finishing an audiobook may also mark an untouched ebook as read. Bookmark offline passage and Bookmark listening time send the corresponding position to create a bookmark without changing progress. Keep server place replaces your offline position without sending it. Removing a download deletes its files and its offline place, including any unsynced changes. In Settings → Downloads you can remove one edition or all saved copies. Files you exported with Save as and books you added to your device library stay on your computer.

When you download an original ebook or audio track, Desktop sends the edition ID and file number to your server. Desktop saves originals and converted audiobooks in the folder you select. It writes a temporary file there while saving. A crash may leave a partial file. Saved files stay on your computer when you sign out or remove the copy from the server. Anyone with access to those files can open them.

Desktop sends your switching, highlighting and completion preferences to your server when you save them. Account settings can show library totals, private storage usage and the number of other sessions. Confirming sign-out of other sessions sends the server a reference to the group of sessions you reviewed.

Desktop sends ratings, changes to how you switch formats, bookmarks and private notes to your Pagehound server. Notes are personal to your account. Like other library data, they can be visible to the server operator.

A separate pending edit file can contain the edition, request ID, kind of edit, revisions, star rating, switching preference, bookmark ID and position. For a bookmark with a note or a note edit, Desktop records only the request ID, edition ID and kind of edit. It keeps the note text in memory. If you quit before the server confirms the change, check the bookmark after signing back in. You may need to enter the note again.

Desktop sends collection names and the books you add or remove to your server. While an edit is pending, a separate file in your Pagehound data folder can contain the collection name and ID, edition IDs, action, revisions and request IDs. If you quit or sign out before the reply arrives, Desktop asks before retrying the change on that account. A confirmed or discarded request clears the file. Discarding a request leaves any completed steps on the server.

When you join or separate editions, Desktop sends both edition IDs and their versions to your server. An edit sends the edition ID, its version and the fields you changed, which may include a description or contributor names. Desktop saves the request in your Pagehound data folder until the server responds or you discard the request. Discarding a request cannot undo a change the server already accepted.

When you open Activity, Desktop requests the jobs visible to your account. It checks active jobs while their screen is in focus. Analysis commands identify both editions, the job, the action and the revisions you reviewed. Desktop saves this request and its ID in your Pagehound data folder until the server responds or you discard it. After an interruption, Desktop asks before retrying the same change on your account.

When you apply Theme or Style while signed in, Desktop saves that choice to your account if the server supports it.

When you search for a theme, your server sends the search terms to Open VSX. Choosing a result asks the server to fetch that package. For a file on your computer, Desktop sends the contents to your server only after you confirm you can share the colors and choose **Preview colors**. It uses a generic filename. The server keeps one preview per account for up to 15 minutes. A new preview replaces it. Installing shares the theme with everyone on the server.

## Uploading and sharing books

When you choose Upload, Desktop sends the selected filenames, sizes and file contents to your Pagehound server for inspection. It sends the destination and any title or author changes you make. The server can read embedded metadata and artwork. Cancelling an upload asks the server to discard the draft. Interrupted drafts can remain there until they expire.

To recover an upload, Desktop saves the draft ID, destination, filenames, sizes and order in your account’s Pagehound data folder. It also records a pending cancellation. This record contains no file contents, folder paths or credentials. Desktop replaces it when you confirm the upload and clears it after cancellation or sign-out. A failed disk write can leave a record behind.

Private books are visible to your account. The server operator still controls the storage and backups. Adding a book to a shared library or sharing a private edition gives other members access. Desktop asks the server which editions would be shared and shows the original artwork when available. A shared edition can be matched or analyzed according to server settings. Moving it back, withdrawing it or deleting it cannot remove copies other people have already downloaded.

Before confirming an upload or a change to library access, Desktop saves a request in your Pagehound data folder. It can include titles, author, formats, the destination, edition and draft identifiers, and the action, decision and request IDs. It contains no file contents, local paths or account credentials. If the reply is lost, Desktop can offer the same request when you return to that account. It clears the record after confirmation or when you discard it. Discarding the request does not undo a change the server already made.

## Optional internet connections

You can read this policy offline from Sign in or Settings. If you choose Open on GitHub, Pagehound asks your browser to open the public policy page. It passes only the page address. GitHub receives the browser request, including your IP address.

If you build it from source, the build tools may download software from GitHub and your system’s package repositories. Those services receive the download requests and your IP address.

## Deleting data

Choose Sign out in Settings to remove your account from the app and ask the server to revoke this session. If the server cannot confirm sign-out, you can revoke the login on your server. Sign-out also requests removal of the saved login, offline copies and their places, cached server artwork and waveforms. Quitting keeps your saved sign-in. Neither action deletes server records, account preferences or books you added on this device.

To discard pending positions and edits for all accounts, quit Desktop and delete the files named `place-*.json`, `place-*.json.book`, `place-*.json.analysis`, `place-*.json.collection`, `place-*.json.edition` and `place-*.json.transfer` in the Pagehound/Desktop application data folder. An unsent change removed this way cannot be recovered.

Choose Remove from library on a device book to remove its entry and local cover. The original file stays where you put it. To clear all device entries and covers, quit Desktop and remove device-books.json and cover-*.jpg from the Pagehound/Desktop application data folder. You can also delete the artwork folder to clear cached server images.

## Children

Pagehound Desktop is for a general audience and is not directed at children. The app does not ask for your age or contact details.

## Contact

For questions about this policy, email [contact@noli.codes](mailto:contact@noli.codes).
