<img src="assets/pagehound.png" width="88" height="88" alt="A hound resting on an open book">

# Pagehound Desktop

Pagehound keeps an ebook and its audiobook together under one cover. Sign in to your Pagehound server to read, listen or follow the narration in **Read Along**. You can also try the four books in **Sample library** offline.

<p>
  <a href="docs/screenshots/library.png"><img src="docs/screenshots/library.png" width="49%" alt="The library offers to resume The Sounding Line in Read Along above four book covers."></a>
  <a href="docs/screenshots/read-along.png"><img src="docs/screenshots/read-along.png" width="49%" alt="Read Along with Paper & Ink’s dark colors. A line marks the current paragraph in The Sounding Line."></a>
</p>

[Privacy policy](PRIVACY.md) · [Desktop feature status](docs/Parity.md)

## Try it

[Download Pagehound Desktop](https://github.com/Pagehound/PagehoundDesktop/releases) for Linux, macOS or Windows. Choose the [installer for your processor](docs/Build.md#downloads). Server audiobooks require [libmpv 2](docs/Build.md#server-audio). The sample library works without it.

### Connect to your library

Enter the HTTPS address of your [Pagehound Server](https://github.com/Pagehound/PagehoundServer), including the port if needed. Use the server root, such as `https://books.example.com:8080`. Sign in with your Pagehound username and password. The certificate must be trusted on your computer.

Open a book to see its editions, bookmarks and saved place. Choose **Read** for a supported EPUB up to 16 MiB, or **Listen** to stream an audiobook. Reading requires download permission. Streaming works with a listen-only account and [libmpv](docs/Build.md#server-audio).

Open **Contents** to jump to a section, find a passage or adjust the text. Scroll, select a paragraph or seek in a recording to update your place on the server. **Resume** returns to the latest book in progress. Desktop also saves while you listen and when you pause.

Open **Manage editions (•••)** and select **Ebook**, **Audiobook** or **Both**. **Mark finished** keeps your page and listening time on servers that support it. Older servers move playback to the end, so Desktop asks first. **Reset progress** clears the selected places on all devices and keeps your bookmarks.

If another app saved a different listening time, **Review listening times** lets you choose which one to keep.

Choose **••• → Add to collection** to organize a book. Create, rename or delete personal collections under **Library → Collections**. Removing a book from a collection affects only the formats visible in your current library filter. Shared collections are read-only.

Select a star on the book page to rate both editions. Choose **Clear** to remove your rating. In **Read**, open **Bookmarks → Add bookmark** to save the current paragraph. In **Listen** or **Read Along**, the bookmark button saves the time while playback continues. Select a saved time or passage to return to it. Servers with private notes also let you edit a note and undo a deletion for one minute.

Use **Filters** to view Private or a shared library. A lock beside an ebook or audiobook belongs to that format. If your server allows uploads, choose **Upload**, pick a destination, and select an EPUB, M4B, M4A or a group of MP3 tracks. Review the book details and playback order before adding it.

Choose **••• → Read Along analysis** to match narration with text. Depending on your permissions, you can start analysis or request it for a shared book. Open **Settings → Activity** to check progress. Choose a job to see its controls.

In **Settings → Reading and listening**, choose what happens when you switch formats, highlight the narrated paragraph or mark the ebook read when you finish listening. Theme and Style sync separately.

Select your name in **Settings** to see storage and library totals or sign out other sessions. Desktop keeps your login in memory until you quit. Choose **Sign out** to revoke it on the server.

### Switch between text and narration

For books your server has matched, **Keep together** lets you turn a page and pick up the recording at that passage. Seek in **Listen** and the ebook moves with you. With **Ask me**, choose which saved place to start from. **Keep separate** disables Read Along for that book. Change this under **When switching formats** on the book page.

In **Read Along**, the page follows the recording. Use **Previous** or **Next** to look around, then **Rejoin audio** to return to the narration. When a passage has no matching audio, Desktop keeps the last page in view and hides the marker.

**Listen** marks chapter starts with dots above the waveform. For server recordings, its shape follows Pagehound Web’s design. The samples use measured audio levels. **Read Along** has a plain progress bar. Drag either one to seek.

### Try the sample library

Choose **Sample library** on the sign-in screen. Two of the four books have narration matched to the text, paragraph by paragraph. Sample changes last until you quit.

1. Open *The Sounding Line*, choose **Read** and turn to page two. A line in the margin marks the first paragraph.
2. Choose **Listen** and press **Play**. The recording picks up at 0:15 with “At their feet, far below the white foam…”
3. Switch to **Read Along**, pause and drag the progress bar back to 0:10. Choose **Read**. The marker now points to “She took it up the cliff to the keeper” on page one.

Click a paragraph in **Read** to choose where the narration starts. If you leave the marker alone, **Play** resumes where you paused.

![Listen at 0:15 in The Sounding Line, with A line of lamps selected in the chapter list.](docs/screenshots/listen.png)

Choose a chapter to jump to its start. In **Listen** and **Read Along**, use the **15** arrows to skip back or ahead, or select **1×** to change speed. The bookmark button saves the current time without pausing. Open **Bookmarks** to return to it.

In a narrow window, the open book means **Read**, the headphones mean **Listen**, and the book inside headphones means **Read Along**.

## Explore the sample library

- Choose **Filters → Both formats → Done** to see books available in both formats.
- Open **Series → The North Coast** to see the books in reading order. Search for a title, author, narrator or collection from any shelf.
- Use **Book details** to rate a book or add it to a collection. **Bookmarks** saves a passage or listening time. **Reading** lets you find a passage, change the typeface or adjust the text size.

## Theme and Style

**Theme** sets the colors. Try Paper & Ink in the light and Autumn in the dark by checking **Choose separate light and dark themes**. In the sample library, **Follow server default** uses Paper & Ink.

**Style** determines which colors you see. **System** follows your computer. **Light** and **Dark** keep one look all day. **Day & Night** switches at estimated sunrise and sunset. **High contrast** uses black on white and keeps your theme choices for later.

<p>
  <a href="docs/screenshots/theme.png"><img src="docs/screenshots/theme.png" width="49%" alt="Theme previews Paper & Ink for light and Autumn for dark."></a>
  <a href="docs/screenshots/style.png"><img src="docs/screenshots/style.png" width="49%" alt="Style with Dark selected over the library."></a>
</p>

Open either picker while a sample book is playing. You can preview changes without stopping the narration. Press **Esc** to cancel. When signed in, Apply saves the choice to your account on servers that support appearance settings.

<details>
<summary>Keyboard shortcuts</summary>

| Key | Action |
| --- | --- |
| ← / → | Turn pages in **Read** or skip one second when the playback slider has focus. |
| Home / End | Jump to the start or end of the recording when the playback slider has focus. |
| P | Play or pause in **Listen** and **Read Along**. |
| Space | Select the focused paragraph or button, or toggle playback when neither has focus. |
| Esc | Cancel a preview, dismiss the speed choices, close a panel, leave a book, clear a search or go back one level. At the top of the library, quit. |
| Ctrl+Q | Quit from anywhere. |

</details>

## License

Pagehound Desktop’s source code is licensed under [AGPL-3.0-only](LICENSE). The dog and book artwork is excluded. See [NOTICE](NOTICE) for artwork, fonts and third-party licenses.
