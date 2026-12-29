<img src="assets/pagehound.png" width="88" height="88" alt="A hound resting on an open book">

# Pagehound Desktop

Read an ebook, listen to its audiobook, or follow the narration paragraph by paragraph. Pagehound keeps your reading and listening positions separate, so you can listen ahead without losing your page.

<p>
  <a href="docs/screenshots/library.png"><img src="docs/screenshots/library.png" width="49%" alt="Four books on the library shelf. Book and headphone icons show which editions are available."></a>
  <a href="docs/screenshots/read-along.png"><img src="docs/screenshots/read-along.png" width="49%" alt="The Sounding Line in dark mode, with a green line beside the paragraph being read aloud."></a>
</p>

This native desktop prototype runs offline with four sample books. It remembers your place until you quit. You can’t import your own books or connect to [Pagehound Server](https://github.com/Pagehound/PagehoundServer) yet.

## Try it

Build from source on [Linux](docs/Build.md#linux) or [macOS](docs/Build.md#macos). [Windows](docs/Build.md#windows) is experimental.

1. Open *The Sounding Line* and turn to page two.
2. Choose **Listen**, press **Play**, then switch to **Read along**.
3. Drag the waveform and watch the green line move to the paragraph you hear. Switch back to **Read** and you’ll still be on page two.

<details>
<summary>Keyboard shortcuts</summary>

| Key | Action |
| --- | --- |
| ← / → | Turn pages in **Read** or skip one second when the waveform has focus. |
| Home / End | Jump to the start or end of the recording when the waveform has focus. |
| P | Play or pause in **Listen** and **Read along**. |
| Space | Activate the focused button or toggle playback if no button has focus. |
| Esc | Stop playback and return to the shelf. Press again to quit. |
| Ctrl+Q | Quit from anywhere. |

</details>

## License

Pagehound Desktop’s source code is licensed under [AGPL-3.0-only](LICENSE). The dog and book artwork is excluded. See [NOTICE](NOTICE) for artwork, fonts and third-party licenses.
