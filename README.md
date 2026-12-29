<img src="assets/pagehound.png" width="88" height="88" alt="A hound resting on an open book">

# Pagehound Desktop

Pagehound keeps an ebook and its audiobook together under one cover. Switch from **Read** to **Listen** and the narration picks up at the paragraph you’re reading. Switch back and you’ll see the passage you just heard.

<p>
  <a href="docs/screenshots/library.png"><img src="docs/screenshots/library.png" width="49%" alt="Four books on the library shelf. Book and headphone icons show which editions are available."></a>
  <a href="docs/screenshots/read-along.png"><img src="docs/screenshots/read-along.png" width="49%" alt="The Sounding Line in dark mode, with a green line beside the paragraph being read aloud."></a>
</p>

This native desktop prototype runs offline with four sample books. Two have narration matched to the text, paragraph by paragraph. Pagehound remembers your place until you quit. You can’t import your own books or connect to [Pagehound Server](https://github.com/Pagehound/PagehoundServer) yet.

[Privacy policy](PRIVACY.md)

## Try it

Build from source on [Linux](docs/Build.md#linux) or [macOS](docs/Build.md#macos). [Windows](docs/Build.md#windows) is experimental.

1. Open *The Sounding Line* and turn to page two. A green line marks the first paragraph.
2. Choose **Listen** and press **Play**. The recording picks up at 0:15 with “At their feet, far below the white foam…”
3. Switch to **Read along**, pause and drag the waveform back to 0:10. Choose **Read**. The green line now marks “She took it up the cliff to the keeper” on page one.

Click a paragraph in **Read** to choose where the narration starts. If you leave the marker alone, **Play** resumes where you paused.

<details>
<summary>Keyboard shortcuts</summary>

| Key | Action |
| --- | --- |
| ← / → | Turn pages in **Read** or skip one second when the waveform has focus. |
| Home / End | Jump to the start or end of the recording when the waveform has focus. |
| P | Play or pause in **Listen** and **Read along**. |
| Space | Select the focused paragraph or button, or toggle playback when neither has focus. |
| Esc | Stop playback and return to the shelf. Press again to quit. |
| Ctrl+Q | Quit from anywhere. |

</details>

## License

Pagehound Desktop’s source code is licensed under [AGPL-3.0-only](LICENSE). The dog and book artwork is excluded. See [NOTICE](NOTICE) for artwork, fonts and third-party licenses.
