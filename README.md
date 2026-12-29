<img src="assets/pagehound.png" width="88" height="88" alt="A hound resting on an open book">

# Pagehound Desktop

Pagehound keeps an ebook and its audiobook together under one cover. Switch from **Read** to **Listen** and the narration picks up at the paragraph you’re reading. Choose **Read Along** to follow the text as you listen.

<p>
  <a href="docs/screenshots/library.png"><img src="docs/screenshots/library.png" width="49%" alt="The library offers to resume The Sounding Line in Read Along above four book covers."></a>
  <a href="docs/screenshots/read-along.png"><img src="docs/screenshots/read-along.png" width="49%" alt="Read Along in dark mode. A green line marks the paragraph being read aloud in The Sounding Line."></a>
</p>

This native desktop prototype runs offline with four sample books. Two have narration matched to the text, paragraph by paragraph. Your place, bookmarks, collections, ratings and settings last until you quit. Importing books and connecting to [Pagehound Server](https://github.com/Pagehound/PagehoundServer) are still in development.

[Privacy policy](PRIVACY.md) · [Desktop feature status](docs/Parity.md)

## Try it

Build from source on [Linux](docs/Build.md#linux) or [macOS](docs/Build.md#macos). [Windows](docs/Build.md#windows) is experimental.

1. Open *The Sounding Line* and turn to page two. A green line marks the first paragraph.
2. Choose **Listen** and press **Play**. The recording picks up at 0:15 with “At their feet, far below the white foam…”
3. Switch to **Read Along**, pause and drag the waveform back to 0:10. Choose **Read**. The green line now marks “She took it up the cliff to the keeper” on page one.

Click a paragraph in **Read** to choose where the narration starts. If you leave the marker alone, **Play** resumes where you paused.

In a narrow window, the open book means **Read**, the headphones mean **Listen**, and the book inside headphones means **Read Along**.

## Explore the library

- Choose **Filters → Both formats → Done** to see books available in both formats.
- Open **Series → The North Coast** to see the books in reading order. Search for a title, author, narrator or collection from any shelf.
- Use **Book details** to rate a book or add it to a collection. **Bookmarks** saves a passage or listening time. **Reading** lets you find a passage, change the typeface or adjust the text size.
- Open **Settings** to try the Autumn theme or read the privacy policy offline.

<details>
<summary>Keyboard shortcuts</summary>

| Key | Action |
| --- | --- |
| ← / → | Turn pages in **Read** or skip one second when the waveform has focus. |
| Home / End | Jump to the start or end of the recording when the waveform has focus. |
| P | Play or pause in **Listen** and **Read Along**. |
| Space | Select the focused paragraph or button, or toggle playback when neither has focus. |
| Esc | Close the current panel, leave a book, clear a search or go back one level. At the top of the library, quit. |
| Ctrl+Q | Quit from anywhere. |

</details>

## License

Pagehound Desktop’s source code is licensed under [AGPL-3.0-only](LICENSE). The dog and book artwork is excluded. See [NOTICE](NOTICE) for artwork, fonts and third-party licenses.
