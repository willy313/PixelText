# Pixel Text: user guide

## Install

1. Close Fusion.
2. Unpack the download. Copy its folders `Extensions` and `Data` into your Fusion 2.5+ folder, so that they are merged with
   the ones that are there.
3. Start Fusion. The object is in *Insert > New object* under the name **Pixel Text**.

To see what it can do, open `Pixel Text example.mfa` from the folder `Examples` of the download.

## Your first text

1. Insert a **Pixel Text** object in a frame and run the frame. The text of the new object is typed in the top left corner,
   without any events.
2. Double-click the object. The Text areas window opens.
3. Change the text under **Text**, and its place under **Position X/Y**. The preview shows the text.
4. Click **OK** and run the frame again.

An object can hold as many **text areas** as you like: a dialog, a menu, the name of a place. Each has its own name, size and
look. Events use the name.

In the frame editor the object is only an icon. It is not shown in the game, and it does not matter where you put it: **Position
X/Y** are frame coordinates, in the window as in events.

## Your own font

1. Open the font tool: the file `index.html` in the folder `Font tool` of the download. It opens in your browser. Your font
   is not uploaded anywhere.
2. Drag a `.ttf` or `.otf` pixel font onto the page and click **Export**. You get a `.pixelfont` file.
3. In the Text areas window, click **Add...** under *Fonts in this object*, and choose the file.
4. Choose the font under **Font**.

The font is now part of the object. Players need no font files. Objects do not share fonts, so put text areas with the same
big font in one object.

**Check the license of a font before you use it.** Many free fonts ask you to name their author, for example in the credits
of your game.

A good font to start with is [Silver](https://poppyworks.itch.io/silver) by Poppy Works, which also has Japanese, Chinese and
Korean letters. It is not part of this download. Its page names the license Creative Commons Attribution 4.0, so credit Poppy
Works in your game, and asks larger productions to get in touch first. Read the page before you use the font: terms can change.

## Tags

The button **Insert tag** in the Text areas window puts a tag into the text, around the words that you selected.

| Tag | What it does |
| --- | --- |
| `[color=#FFD040]...[/color]` | Text color |
| `[size=2]...[/size]` | Text size; 1 = normal |
| `[wave=4,25]...[/wave]` | Waving letters: 4 pixels high, one wave in 25 frames |
| `[shake=1,4]...[/shake]` | Shaking letters: by 1 pixel, every 4 frames |
| `[speed=6]...[/speed]` | Typing speed: 6 frames per letter |
| `[wait]` | Stops until the player continues |
| `[wait=30]` | Stops for 30 frames |
| `[page]` | Goes on on a new page |
| `[br]` or `[break]` | New line. Good for texts from a file, where each text is on one line |
| `[call=door]` | Raises the event *On [call] tag reached*, with the name `door` |
| `[ruby=かんじ]漢字[/ruby]` | Small text above other text; needs a ruby font |
| `[icon=coin]` | An icon, see [below](#icons) |
| `[button=jump]` | What the player presses, see [below](#buttons) |
| `[space]` | A space where the line never breaks: `Dr.[space]Brown`. With it, a page also doesn't end after "Dr." |
| `[[` | A single `[` |

A tag with a mistake is shown as you wrote it, so you see it at once.

Use the expression `IgnoreTags$(...)` for text that comes from players: tags in it do nothing, and are shown as typed.

## Icons

An icon is a picture that is always the same: a coin, a heart, a key.

1. In the Text areas window, click **Add...** under *Icons in this object*, and choose one or more `.png` files, or `.gif` files
   if the icon should move. The name of the file is the name of the icon.
2. Put `[icon=coin]` in a text, or choose it under **Insert tag > Icon**.

An icon is like a letter: it is typed, and it grows, waves and shakes with the text. It keeps its own colors, and has no
outline. One pixel of the picture is as large as one pixel of the font, so draw it for your font. About as high as a capital
letter, or a few pixels more, looks best. It also works as a waiting symbol, for example `[icon=arrow]` with an animated GIF.

To change an icon, add a file with the same name again.

## Buttons

A button is what the player presses. In your texts you write what it is **used for**, such as `[button=jump]`, and the picture
changes when the player takes another controller.

1. Make a folder with pictures for each controller, for example `xbox` with `a.png`, `b.png` and `keyboard` with `space.png`,
   `m.png`. Pixel Text has no pictures of its own. There are many free ones to find; check their license. If they are all on
   one sheet, [cut it](#cut-a-sheet-into-pictures) first.
2. Select the object and click **Edit buttons** in its properties. The Buttons window opens.
3. Click **Add folder...** and choose a folder. The folder is the name of the controller. If you choose the folder in which
   `xbox` and `keyboard` are, you get both.
4. Click **Add** below the table and type what the player can do, such as `jump`.
5. Click a cell of the table, then the picture for it on the right. Double-click a name to change it. The sample below shows a
   text on each controller.
6. Choose the **Controller at start**, and click **OK**.

Your events tell which controller the player uses:

```text
* Upon pressing any key
     Pixel Text : Set controller to "keyboard"

* Upon pressing any button of the gamepad
     Pixel Text : Set controller to "xbox"
```

Texts on the screen change at once, and the typing goes on where it was. If players can choose their own keys, use *Set
button*: `Set button "jump" on controller "keyboard" to picture "m"`. *Reset buttons* goes back to the table.

A hollow box in a text means that a picture is missing. The debugger tells which one.

## Cut a sheet into pictures

Buttons and icons often come as one large picture with all of them: a sheet. The *button and icon sheet slicer* cuts it into the
files that Pixel Text needs. Your sheet is not uploaded anywhere.

1. Open the file `index.html` in the folder `Button and icon sheet slicer` of the download, and drop your sheet on the page.
2. Choose what is on it under **What type of picture is it?** The slicer finds the names of buttons and keys by itself. Icons
   you name yourself.
3. Check the names, choose the styles you want, and click **Download**.
4. Unzip the file. Add buttons with **Add folder...** in the Buttons window, and icons with **Add...** in the Text areas window.

## Use them in another object

Click **Import or export** in the properties of the object. **Export...** saves its fonts, icons and buttons in one `.pixelkit`
file. In another object or game, choose that file under **Import**. You see what is new and what is replaced before anything
changes. The text areas are not part of the file.

## A dialog with events

Make a text area `dialog` with **Show at start** off. Three more, `menu1` to `menu3`, have the texts "New game", "Options" and
"Quit".

```text
* Player overlaps Guard  +  Upon pressing "Z"  +  X Text area "dialog" is shown
     Pixel Text : Set text : "dialog", "Hello [wave=4,25]there[/wave]!"

* Upon pressing "Z"
     Pixel Text : Continue : "dialog"

* Pixel Text : On dialog ended "dialog"
     Pixel Text : Hide text area : "dialog"

* Upon pressing "Down"
     Pixel Text : Set text color : "menu" + Str$(Selected), white
     Selected : Add 1
     Pixel Text : Set text color : "menu" + Str$(Selected), yellow
```

"X" is a negated condition: the guard only starts a dialog when none is open.

- **Continue** does the right thing by itself: it finishes the typing, then goes to the next page, and at the end raises
  *On dialog ended*. In the frame in which a dialog opens it does nothing, so one key can do both.
- **Set text** may stand in an *Always* event. The same text does not start again.
- To tell players that they can go on, type a sign such as ▼ under **Waiting symbol**. The **offset X/Y** beside it moves the
  sign, for example onto the edge of your own dialog box, or out of the way of the text. Or show an object of your own with *On waiting for Continue*, and
  hide it with *On typing started*.
- **Typing speed** 0 shows a text all at once. **Page scroll** is the number of frames in which the text moves up to the next
  page.
- For typing sounds, use *On letter typed*.
- For a menu with the mouse, use *Mouse pointer is over text area*. For any other object there is *Object overlaps text area*.

An empty name means the first text area. In the *On ...* conditions it means any, and `TextAreaOfEvent$()` tells which one.

## Auto size

| Auto size | What happens to text that doesn't fit | Good for |
| --- | --- | --- |
| Off (use pages) | It goes on on a new page | Dialog |
| Width | One line, and the text area gets as wide as needed | Menus, names, scores, damage numbers |
| Height | The text area gets as tall as needed | Speech bubbles, descriptions |

With auto size there is no limit, so a long text can leave the screen. Choose **Off** for texts whose length you do not know.
**Alignment** decides which way a text area grows: text on the right grows to the left. It never gets smaller than its size.

`TextAreaX`, `TextAreaY`, `TextAreaWidth` and `TextAreaHeight` give the place and size as shown, to put a speech bubble behind the text.

## Sharp pixels

- Text sizes 1, 2 and 3 are perfectly sharp. 1.5 has slightly soft edges.
- A game window that is stretched by an uneven factor, such as 1.5, blurs or bends all pixels, not only text. Choose
  window sizes that are 2, 3 or 4 times the size of your frame.
- *Anti-aliasing when resizing*, in the properties of your application, makes stretched pixels soft. Turn it off.

## Good to know

- **Position.** Text areas keep their place on the screen when the level scrolls. With Fusion's own option *Follow the frame*,
  in the object's Runtime Options, all of them scroll with the level instead. Use two objects to have both.
- **Speech bubbles.** *Attach to object* lets a text area follow another object. Moving the Pixel Text object itself does not
  move its text areas.
- **Copies.** *Create text area* makes a new one with the look of another one, for example for damage numbers.
- **In front or behind.** Later text areas in the list are drawn on top. Other objects can only be in front of or behind the
  whole Pixel Text object, so use two objects for that.
- **Fonts from files.** *Set font* takes the name of a font in the object. It also takes a `.pixelfont` file: add it to your
  application's *Binary Data*, or put it next to your game.
- **Effects.** Effects from Fusion's *Effects* tab apply to all text areas of the object. They need the display mode
  Direct3D 9 or 11.
- **Something is wrong?** Fusion's debugger lists every text area, the last problem that Pixel Text found, and how often the
  object was drawn. All problems are in its output window, with the number of the event that caused them:
  `Pixel Text: Event 42: There is no text area "dialog"`. *Note:* means that it may be all right. Turn this off with *Send errors
  to output window* in the properties of the object.
- **Not supported:** Arabic, Hebrew, Hindi, Thai and other scripts whose letters join, stack or run from right to left.
