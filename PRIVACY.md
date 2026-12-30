# Pagehound Desktop privacy policy

Last updated December 29, 2026

You can sign in to your own Pagehound server or open the sample library offline. Pagehound Desktop has no ads, analytics or automatic crash reporting. The app does not send your library or reading history to its developers.

## On your device

Pagehound reads the catalog, books, recordings, artwork and fonts that come with the app. It does not scan your folders for books.

The two books with matched narration include timings for each paragraph. Pagehound uses those timings to keep your place when you switch between reading and listening. It draws the waveform from the recording on your computer. Pagehound does not use your microphone.

In the sample library, Pagehound keeps your place, searches, filters, ratings, bookmark labels, collection names and membership, and display and reading preferences in memory until you quit. Returning to the shelf keeps your place. Your changes leave the sample files untouched.

System style reads your computer’s light or dark preference. Day & Night uses your computer’s clock and time zone to estimate sunrise and sunset locally. Pagehound does not request location access.

Errors can appear in the app or in the terminal you started it from. Pagehound does not save a diagnostic log. Your operating system and graphics driver may keep their own logs, crash reports or cache files. Accessibility tools such as screen readers may read text displayed in the app.

## Your Pagehound server

When you choose Sign in, Desktop checks the HTTPS address you entered. If it identifies a Pagehound server, Desktop sends your username and password to that server. Only enter the address of a server you trust. Desktop uses access and refresh tokens to stay signed in during this session. It does not save your password or tokens to disk.

Desktop requests your library, collections, covers, saved positions, bookmarks, ratings and preferences. Choosing Read loads a permitted EPUB into memory. For matched books, Desktop may also load the ebook when you choose Listen. It checks the text against a timing map from the server. Listen and Read Along request portions of a recording as you play or seek. Your server can see your IP address, which files you request and when you use Desktop. Desktop sends an empty activity request when you return to the app and groups interactions over ten minutes. Leaving the window or quitting can send a final report for recent use. Idle windows send no activity reports. Your server operator controls server records, logs and backups.

Searches and filters run on your computer. Desktop sends your reading and listening positions to your server. These include the edition, section and paragraph or playback time, and whether you finished the ebook or recording. For matched books, Desktop can include a timing map ID and a word number. Your server may move both editions according to your follow setting or your choice of starting position. Desktop saves on page changes, during playback and when you pause or seek.

Before sending a position, Desktop writes the pending change to your user account’s Pagehound data folder. This record includes edition identifiers, revisions, the position, a request ID and any choice to move the other edition. If you resolve a listening conflict, return to a previous place, mark a book finished, reset or undo a change, this record can also include the action, the other session’s identifier and the places you confirmed. It contains no password, token, book text or recording. A confirmed save clears the record. An unconfirmed save can survive quitting or signing out so Desktop can retry it when you sign back in to the same account. Desktop asks before retrying a position or progress change from an earlier session.

Desktop sends your switching, highlighting and completion preferences to your server when you save them. Account settings can show library totals, private storage usage and the number of other sessions. Confirming sign-out of other sessions sends the server a reference to the group of sessions you reviewed.

Desktop sends ratings, changes to how you switch formats, bookmarks and private notes to your Pagehound server. Notes are personal to your account. Like other library data, they can be visible to the server operator.

A separate pending edit file can contain the edition, request ID, kind of edit, revisions, star rating, switching preference, bookmark ID and position. For a bookmark with a note or a note edit, Desktop records only the request ID, edition ID and kind of edit. It keeps the note text in memory. If you quit before the server confirms the change, check the bookmark after signing back in. You may need to enter the note again.

Desktop sends collection names and the books you add or remove to your server. While an edit is pending, a separate file in your Pagehound data folder can contain the collection name and ID, edition IDs, action, revisions and request IDs. If you quit or sign out before the reply arrives, Desktop asks before retrying the change on that account. A confirmed or discarded request clears the file. Discarding a request leaves any completed steps on the server.

When you open Activity, Desktop requests the jobs visible to your account. It checks active jobs while their screen is in focus. Analysis commands identify both editions, the job, the action and the revisions you reviewed. Desktop saves this request and its ID in your Pagehound data folder until the server responds or you discard it. After an interruption, Desktop asks before retrying the same change on your account.

When you apply Theme or Style while signed in, Desktop saves that choice to your account if the server supports it.

## Uploading and sharing books

When you choose Upload, Desktop sends the selected filenames, sizes and file contents to your Pagehound server for inspection. It sends the destination and any title or author changes you make. The server can read embedded metadata and artwork. Cancelling an upload asks the server to discard the draft. Interrupted drafts can remain there until they expire.

Private books are visible to your account. The server operator still controls the storage and backups. Adding a book to a shared library or sharing a private edition gives other members access. Desktop asks the server which editions would be shared and shows the original artwork when available. A shared edition can be matched or analyzed according to server settings. Moving it back, withdrawing it or deleting it cannot remove copies other people have already downloaded.

Before confirming an upload or a change to library access, Desktop saves a request in your Pagehound data folder. It can include titles, author, formats, the destination, edition and draft identifiers, and the action, decision and request IDs. It contains no file contents, local paths or account credentials. If the reply is lost, Desktop can offer the same request when you return to that account. It clears the record after confirmation or when you discard it. Discarding the request does not undo a change the server already made.

## Optional internet connections

You can read this policy offline from Sign in or Settings. If you choose Open on GitHub, Pagehound asks your browser to open the public policy page. It passes only the page address. GitHub receives the browser request, including your IP address.

If you build it from source, the build tools may download software from GitHub and your system’s package repositories. Those services receive the download requests and your IP address.

## Deleting data

Choose Sign out in Settings to remove your account from the app and ask the server to revoke this session. If the server cannot confirm sign-out, you can revoke the login on your server. Quitting clears sign-in credentials and sample edits from memory. It does not revoke the server login or delete server records or account preferences.

To discard pending positions and edits for all accounts, quit Desktop and delete the files named `place-*.json`, `place-*.json.book`, `place-*.json.analysis`, `place-*.json.collection` and `place-*.json.transfer` in the Pagehound/Desktop application data folder. An unsent change removed this way cannot be recovered.

To remove the sample books and recordings, delete the app bundle or the folder you extracted. If you built the app from source, the samples are in the fixtures folder of your source copy.

## Children

Pagehound Desktop is for a general audience and is not directed at children. The app does not ask for your age or contact details.

## Contact

For questions about this policy, email [contact@noli.codes](mailto:contact@noli.codes).
