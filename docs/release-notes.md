This is a **beta**: everything is in, and it is ready to be tried in real games. It runs in Fusion 2.5+ on Windows.

**Keep a copy of your project before you use it.** The menus can still change before version 1.0. Events that you made with the
beta may then have to be made again.

## New in beta 2

- **Errors in the output window.** Fusion's debugger now lists what goes wrong, with the number of the event:
  `Pixel Text: Event 42: There is no text area "dialog"`. Turn it off with *Send errors to output window* in the properties.
- **More mistakes are found:** letters that the font does not have, text that restarts all the time, misspelled text areas in
  conditions, buttons without a picture, `[call]` tags that no event uses, and values that are out of range.

**Projects made with beta 1 can be opened.** Fusion tells you once that the new property was added. After you save, the project
needs beta 2 or newer. The example was made with beta 1, so it shows this message too.

## Download

**Pixel-Text-….zip** has everything: the extension, the font tool, the button and icon sheet slicer, an example and the user
guide.

## Install

1. Close Fusion.
2. Unpack the zip, and copy its folders `Extensions` and `Data` into your Fusion 2.5+ folder.
3. Start Fusion. The object is in *Insert > New object* under the name **Pixel Text**.

The [user guide](https://github.com/willy313/PixelText/blob/HEAD/docs/user-guide.md) goes on from here.

To see it at work, open `Examples/Pixel Text example.mfa` and run it: colored and waving text, icons, pages, and buttons that
change with the controller. Its pictures were drawn for it. You can use them in your own games.

## The two tools

Open `index.html` in their folders. They run in your browser, and your files are not uploaded anywhere.

- **Font tool**: makes a font for Pixel Text from a `.ttf` or `.otf` pixel font.
- **Button and icon sheet slicer**: cuts a sheet of controller buttons, keys or icons into named pictures for Pixel Text.

## Something is wrong?

Tell it under [Issues](https://github.com/willy313/PixelText/issues), if you can with a small `.mfa` that shows it.
