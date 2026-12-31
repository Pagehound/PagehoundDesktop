<img src="assets/pagehound.png" width="88" height="88" alt="A hound resting on an open book">

# Pagehound Desktop

Pagehound keeps an ebook and its audiobook together under one cover. Sign in to your Pagehound server to read, listen or follow the narration in **Read Along**. Choose **On this device** to open your own files without an account.

<p>
  <a href="docs/screenshots/library.png"><img src="docs/screenshots/library.png" width="49%" alt="Home shows Night Mail, three other books in progress and six recently added books."></a>
  <a href="docs/screenshots/read-along.png"><img src="docs/screenshots/read-along.png" width="49%" alt="Read Along follows the third paragraph of Night Mail while the audiobook plays."></a>
</p>

[Privacy policy](PRIVACY.md) · [Desktop feature status](docs/Parity.md)

## Try it

[Download Pagehound Desktop](https://github.com/Pagehound/PagehoundDesktop/releases) for Linux, macOS or Windows. Choose the [installer for your processor](docs/Build.md#downloads). All six packages include audiobook playback.

### Connect to your library

Enter your [Pagehound Server](https://github.com/Pagehound/PagehoundServer) address, such as `books.example.com:8080`. Desktop uses HTTPS and requires a certificate your computer trusts. Press Enter to move to your username, then your password, then sign in.

If the library is updating, Desktop tries again automatically. Choose **Retry library** if it takes longer. You won’t need to enter your password again.

If your server allows conversion, **Settings → Convert to EPUB** finds MOBI and AZW3 files in your libraries. Check the text before adding an EPUB for everyone with access to that library. The original stays in place.

Managers with permission to add readers can open **Settings → Add reader**. Enter a username and a new password, then choose which shared libraries the reader can use. **Add without books** creates an account with no library access.

Administrators can open **Settings → Administration** to rename the server, run a library scan, set the default theme or adjust permissions, private storage, analysis and conversion. Review the changes before saving. Once you enable private libraries, you can pause uploads but can’t turn the feature off.

In **Administration → Users**, choose **Add user** or search for an account. Select **Edit account** to change its role, shared libraries, permissions or private storage limit. **Devices** lets you sign out one device or all of them. Saving access changes or resetting a password also signs the user out. When you edit your own account, this computer stays signed in unless you reset your password.

**Home** opens with your most recent unfinished book. Choose **Read** or **Listen** to continue, or select the cover for book details. **See all** beside **Recently added** opens the library by date added.

Open a book to see its editions, bookmarks and saved place. Follow the author, series or genre to browse more books. Escape takes you back. Choose **Read** for a [supported EPUB](docs/Parity.md#reading) up to 128 MiB, or **Listen** to stream an audiobook. Reading requires download permission. Streaming works with a listen-only account.

Open **Contents** to jump to a section or find a passage. Use **Text** to adjust the type. Scroll, select a paragraph or seek in a recording to update your place on the server. Desktop also saves while you listen and when you pause.

Select a book and open **••• → Book details** to see its editions, saved places and publishing information.

Under **••• → Manage editions**, choose **Join editions** to find the other format by title or author. **Separate editions** splits the book again. You can also edit the details of each format. These actions depend on your library permissions.

To replace a cover, choose **Ebook cover** or **Audiobook cover** in **Manage editions**. For an author photo, open the author and choose **Change portrait**. **Find image…** searches Open Library for portraits and covers, or Audible for covers. Edit the suggested search before sending it. You can also choose **Upload image…** to preview a file. Check who will see the picture before choosing **Save**.

To change your progress, select **Ebook**, **Audiobook** or **Both**. **Mark finished** keeps your page and listening time on servers that support it. Older servers move playback to the end, so Desktop asks first. **Reset progress** clears the selected places on all devices and keeps your bookmarks.

If another app saved a different listening time, **Review listening times** lets you choose which one to keep.

Choose **••• → Add to collection** to organize a book. Create, rename or delete personal collections under **Library → Collections**. Removing a book from a collection affects only the formats visible in your current library filter. Shared collections are read-only.

Select a star on the book page to rate both editions. Choose **Clear** to remove your rating. When you finish a book, **Maybe later** dismisses the rating prompt for both editions. In **Read**, open **Bookmarks → Add bookmark** to save the current paragraph. In **Listen** or **Read Along**, the bookmark button saves the time while playback continues. Select a saved time or passage to return to it. Servers with private notes also let you edit a note and undo a deletion for one minute.

Use **Filters** to view Private or a shared library. A lock beside an ebook or audiobook belongs to that format. If your server allows uploads, choose **Upload**, pick a destination, and select an EPUB, M4B, M4A or a group of MP3 tracks. Review the book details and playback order before adding it.

If you quit during an upload, choose **Resume upload** when you return. **Check files** reopens a complete draft for review. If any bytes are missing, choose **Start over** and select the destination and files again. The server expires idle drafts after 30 minutes.

Choose **••• → Read Along analysis** to match narration with text. Depending on your permissions, you can start analysis or request it for a shared book. Open **Settings → Activity** to check progress. Choose a job to see its controls.

To keep an original file, open the book and choose **••• → Download**. Select the ebook, audiobook or an individual track, then choose a new filename. This requires download permission.

With download and conversion permissions, choose **••• → Convert audio** on an audiobook. The server can make an M4B copy or, for books with multiple chapters, a ZIP of MP3 or Opus files. Check progress in **Settings → Activity**. Open a finished copy in Activity or on the book and choose **Save as…**. Removing a copy from the server leaves your saved file in place.

In **Settings → Reading and listening**, choose what happens when you switch formats, highlight the narrated paragraph or mark the ebook read when you finish listening. Theme and Style sync separately.

Select your name in **Settings** to see storage and library totals or sign out other sessions. Desktop saves your server address and session in your computer’s credential store and reconnects when you reopen it. Your password is never saved. If the store is unavailable, you can still sign in for this session. Choose **Sign out** to forget the login and revoke it on the server.

### Switch between text and narration

For books your server has matched, **Keep together** lets you turn a page and pick up the recording at that passage. Seek in **Listen** and the ebook moves with you. With **Ask me**, choose which saved place to start from. **Keep separate** disables Read Along for that book. Choose **••• → Book details → When switching formats** to change this for a book.

**Read** and **Read Along** open with just the text and a footer showing the chapter and your progress through the book. Click the footer or the top edge of the page, or press **F10**, to show the controls. **Text** and **Bookmarks** are at the top, with **Contents** at the bottom. Scroll or press **Esc** to tuck them away. In **Read Along**, you can play or pause right from the footer.

In **Read Along**, the text scrolls with the narration. Scroll on your own or use **Contents** or **Find** to look ahead while the recording plays. Choose **Rejoin audio** to follow along again. Select a matched paragraph to move the recording there. The marker disappears during gaps in the timing data.

Drag the waveform in **Listen** or the progress bar in **Read Along** to seek. When your server has measured a recording, the bars show where it gets louder and quieter. You can still seek along the flat line while the server works. Open **Activity** under the timeline to check progress. If you have permission to start analysis, you can retry a failed measurement there. Use the **15** arrows to skip back or ahead, or choose **1×** to change speed. A first jump deep into a variable-rate MP3 can take longer while the player indexes the recording.

Select **Library** or press **Esc** with the controls hidden to browse while you listen. Click the title in the bottom player to return to the book. If you paused before leaving, the recording stays paused.

In **Text**, preview a passage as you change the typeface, size, spacing and page width. **Book’s own** uses the section’s typeface when Desktop recognizes it. Text settings stay on this computer.

### Browse the library

- Choose **Refresh** beside the search field to get the latest books and artwork from your server.
- Open **Authors** or select an author’s name on a book to see their portrait, biography and books. Open **Series** to see books in order. **Genres** and **Collections** show covers as you browse.
- **Filters → Read Along** finds books with both editions. Synchronized playback requires a matching timing map.

### Read and listen offline

With a saved sign-in and download permission, open **••• → Download** and choose **Keep offline** for an ebook or **Keep audiobook offline** for all tracks. Once both editions are saved, choose **Download Read Along timing** if your server has matched them.

To save books automatically, open **Settings → Downloads** with all libraries selected. Turn on **Ebooks**, **Audiobooks** or **Read Along timing**. Desktop starts with books in progress after the library has been idle for 15 seconds. These switches are off by default and can use metered data and battery power.

Once part of an audiobook is saved, use **Pause download** or **Esc**. After a pause, quit or connection loss, choose **Resume download** in the book’s Download menu. Desktop checks the saved tracks and continues from the last complete 512 KiB block, even in a single-file audiobook. **Cancel** discards the unfinished download.

If the server is unavailable at launch, choose **Open downloads**. In **Read Along**, the text follows your recording. Opening Contents, Find or Text pauses narration. Offline, only your listening time changes as you follow along. Reconnect at least every seven days. Use **Settings → Downloads** to check space or remove copies. Select all libraries to see the total and **Remove all**.

When you reconnect, open the book and choose **Review offline place**. Compare the passages or listening times. **Use offline place** updates the server. **Keep server place** updates your download. If the match between editions has changed, you can bookmark the offline place instead. Close the book to decide later.

In **On this device**, choose **Add books** for individual EPUB, MP3, M4A or M4B files. **Add folder** previews new and changed files directly inside a folder. Each audio file appears as a separate book. To pick up changes later, choose the folder again.

Desktop remembers file locations, your place, bookmarks, ratings and collections. Leave the files where they are. **••• → Remove from library** leaves the original file on your computer.

Device books stay local. Matching an ebook to narration and syncing your place with other devices require a Pagehound server.

## Theme and Style

**Theme** sets the colors. Try Paper & Ink in the light and Autumn in the dark by checking **Choose separate light and dark themes**.

If your account can install themes, go to **Settings → Install a theme**. Choose a VSIX, JSON or JSONC file, or search Open VSX. Preview both styles before you make the theme available to everyone on your server. Each reader keeps their current choice.

**Style** determines which colors you see. **System** follows your computer. **Light** and **Dark** keep one look all day. **Day & Night** switches at estimated sunrise and sunset. **High contrast** uses black on white and keeps your theme choices for later.

<p>
  <a href="docs/screenshots/theme.png"><img src="docs/screenshots/theme.png" width="49%" alt="Theme previews Paper & Ink for light and Autumn for dark."></a>
  <a href="docs/screenshots/style.png"><img src="docs/screenshots/style.png" width="49%" alt="Style with Dark selected over the library."></a>
</p>

Open either picker while an audiobook is playing. You can preview changes without stopping the narration. Press **Esc** to cancel. When signed in, Apply saves the choice to your account on servers that support appearance settings.

<details>
<summary>Keyboard shortcuts</summary>

| Key | Action |
| --- | --- |
| F10 | Show or hide the controls in **Read** and **Read Along**. |
| ↑ / ↓ or Page Up / Page Down | Scroll by a line or a screen in **Read** and **Read Along**. |
| ← / → | Go to the previous section or advance at the end of a section in **Read**. Skip one second when the playback slider has focus. |
| Home / End | Jump to the start or end of the recording when the playback slider has focus. |
| P | Play or pause in **Listen** and **Read Along**. |
| Space | Select the focused paragraph or button, or toggle playback when neither has focus. |
| Esc | Cancel a preview, dismiss the speed choices, close a panel, leave a book, clear a search or go back one level. |
| Arrow keys, then Enter or Space | Move between filters, reading modes or playback speeds and apply the highlighted choice. |
| Ctrl+F or ⌘F | Focus the visible library search field or find a passage in the open EPUB. |
| Ctrl+, or ⌘, | Open Settings from the library. |
| Ctrl+R or ⌘R | Refresh the server library when Refresh is available. |
| Alt+Left or ⌘[ | Go back from a book. In a text field, keep using the usual editing keys. |
| Ctrl+O or ⌘O | Add books to your device library, or start a permitted upload from your server library. |
| Ctrl+Shift+O or ⇧⌘O | Choose a folder in On this device. |
| Ctrl+Q or ⌘Q | Quit from anywhere. Ctrl+W or ⌘W also closes the window outside the book menu and appearance dialogs. |

</details>

## License

Pagehound Desktop’s source code is licensed under [AGPL-3.0-only](LICENSE). The dog and book artwork is excluded. See [NOTICE](NOTICE) for artwork, fonts and third-party licenses.
