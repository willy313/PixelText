# Pixel Text

An extension for [Clickteam Fusion 2.5+](https://www.clickteam.com) that shows sharp pixel font text: dialog that is typed
letter by letter, with pages and moving letters, and menus and signs that need no events at all.

- One object holds many **text areas**. You set them up in a window with a live preview.
- **Icons and buttons** in the text: a coin, or the key to press, which changes when the player takes another controller.
- **Tags** in the text change colors, sizes and speed, let letters wave and shake, and raise events.
- Works with every script that is written from left to right without joining letters, including Japanese, with small ruby
  text above kanji.
- Fonts are made from `.ttf` and `.otf` pixel fonts with the **font tool**, a web page that is part of the download
  (`font_tool` in this project).

**State:** first version, in test. The Windows version builds and passes its tests, but has not been tried in many games.

## Start here

| You want to | Read |
| --- | --- |
| use it in a game | [User guide](docs/user-guide.md) |
| build or change it | [Building](docs/building.md) |
| know exactly how something behaves | [Spec](docs/spec.md) |

## Download

Open the newest green run under [Actions](../../actions/workflows/build.yml) and download **Pixel Text for Fusion** at the
bottom of the page. You have to be signed in to GitHub. How to install it is in the [user guide](docs/user-guide.md#install).

## License

Pixel Text's own code is in the public domain ([LICENSE](LICENSE)): use it for anything, without credit. The parts from others
have their own licenses, in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). Include that file when you distribute the
extension.
