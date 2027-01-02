# Pixel Text extension – build spec, version 6

Jan 1, 2027

Version 6 adds pictures in the text: icons and buttons. What changed is listed in section 7.
The section numbers stay the same, because the code refers to them.

## 1. Brief

Build a text extension for Clickteam Fusion 2.5+ that draws crisp pixel-font text, with animated dialog, automatic paging and many texts per object. The user sets up named text areas in a window with a live preview. A companion web tool converts a font file into one `.pixelfont` file that the extension loads.

**Goals**

- Pixel-exact text for pixel-art games, including Japanese and other non-Latin scripts.
- The game developer needs no font knowledge: drop in a font, export, load one file in Fusion.
- The same line breaks, pages, timing and pixels on Windows, HTML5 and Mac.
- Dialog paging and menu text with very few events. Fixed text needs none.
- Low memory use while the game runs: about 1 MB for a 13,781-character font.

**Rules for the code**

- The code must be clean, simple and easy for humans to understand.
- Keep the core free of Fusion and platform code so it can be tested on its own.
- If the SDK makes something here impossible, say so and propose an alternative instead of silently changing behavior.
- US spelling in everything the user sees: color, center, gray.

## 2. Font tool

A static web page in plain JavaScript. It runs in the browser, needs no server, and never uploads the font. Host it on GitHub Pages. The user drags a `.ttf` or `.otf` onto the page and presses **Export**. No settings are required.

**Automatic behavior**

1. Read the glyph outlines (for example with opentype.js) and find the native pixel size from the outline grid. If there is no clean grid, warn that the font is not a pixel font and ask for a size.
2. Turn every mapped character into on/off pixels by testing the center of each grid cell. No anti-aliasing, no hinting.
3. Crop each glyph to its ink and pack all glyphs into one file.
4. Show a preview, the number of glyphs, the file size and any missing Japanese standard characters (JIS X 0208).
5. Show the font’s copyright and license text, and copy both into the file.

**Optional settings** (collapsed by default)

- Which characters to include: Latin (always), Greek, Cyrillic, kana, kanji in JIS X 0208, other Han characters, Korean.
- Only the characters found in chosen text files. Always keep Latin and kana.
- Native size override.
- Also export PNG pages and a readable JSON copy, for looking at only. The extension does not load them.

**Output** for a font named `Silver`: `Silver.pixelfont`.

**`.pixelfont` format**, little-endian, no padding between fields:

| Part | Fields |
| --- | --- |
| Header | magic `PXF1`; u16 native size; i16 line height; i16 ascent; u32 glyph count; u32 bitmap byte count |
| Texts | font name, copyright, license; each as u16 byte length, then UTF-8 |
| Glyphs, sorted by code point | u32 code point; u32 bitmap offset; u16 width, height; i16 offset x, offset y; u16 advance |
| Bitmaps | 1 bit per pixel, row by row from the top. Each row starts on a new byte. The highest bit is the leftmost pixel |

Offsets are measured from the pen position at the top of the line. Characters with no ink have width and height 0. The loader checks all sizes and offsets and rejects a damaged file with a clear message.

**Test font.** `Silver.ttf` (credited in the file to Poppy Works, 2019) has 13,781 mapped characters on a 19 px grid. It covers all but one JIS X 0208 character and only 2,358 Korean syllables. Its license is Attribution 4.0 International (CC BY 4.0), so games that use it must credit the author. Say this in the user guide.

## 3. Tags, layout, paging and timing

Input is UTF-8 or UTF-16 converted to code points. All layout, timing and effects use integers, so every platform gets the same result.

**Not supported:** right-to-left scripts and scripts that need letters to join or stack (Arabic, Hebrew, Hindi, Thai), kerning, and separate combining accents.

### 3.1 Tags

| Tag | Effect |
| --- | --- |
| `[color=#FF8800]…[/color]` | Text color |
| `[size=2]…[/size]` | Text size: 1 = normal, 2 = double, decimals such as 1.5 allowed. Replaces the text area’s own size; it does not multiply it |
| `[wave=4,25]…[/wave]` | Height in px, frames per full wave |
| `[shake=1,4]…[/shake]` | Strength in px, frames between moves |
| `[speed=6]…[/speed]` | Frames per character; decimals allowed |
| `[wait]` | Stop until the player continues, same page |
| `[wait=30]` | Stop for that number of frames, then go on by itself |
| `[page]` | End the page here |
| `[br]` or `[break]` | Line break, for texts that come as one line, such as from a file |
| `[call=name]` | Raise the event “On [call] tag reached” when the text gets to this place. See 3.6 |
| `[ruby=かんじ]漢字[/ruby]` | Ruby (furigana): small text above a kanji that shows how to read it, using a second font. Without a ruby font, only the base text is shown |
| `[icon=coin]` | A picture that is always the same. See 3.7 |
| `[button=jump]` | A picture of what the player presses, on the controller in use. See 3.7 |
| `[space]` | Looks like a space, but the line never breaks there, and it never ends a sentence: `Dr.[space]Brown`. See 3.2 |
| `[[` | A literal `[` |

- The size must be from 0.5 to 32. The first number of `wave` and `shake` is at most 1000, and the second at least 1.
- Ruby text appears together with the first letter below it, and has that letter’s color and effects. A line break or a page inside a ruby group ends the group, and is reported in the debugger.

Tags nest; a closing tag restores the previous value. Unknown or malformed tags are shown as written and reported in the debugger, so mistakes are visible.

### 3.2 Line breaking

- These always break the line: `[br]`, `[break]`, a real line break (CR, LF or CR+LF, such as Fusion’s `NewLine$`), and the two typed characters `\n`. `\\n` shows a literal `\n`.
- One line break at the very end of a text adds no empty line.
- Latin, Greek, Cyrillic and Korean break at spaces. Spaces at a break are dropped: they take no time and do not count as letters. Spaces that the user wrote after a line break of their own are kept.
- `[space]` and the character U+00A0 look like a space and are a letter for every rule: the line never breaks beside them, several in a row are all kept, also at the start of a line, and a dot before them does not end a sentence. `LastTypedLetter$` gives a normal space for them.
- A word longer than the line breaks between characters.
- With auto size “Width”, lines never break by themselves; only the line breaks in the first point apply. See 4.1.
- Japanese and Chinese may break between any two characters, with these exceptions. If no allowed break exists on the line, break at the edge anyway.
  - Must not start a line: `、。，．・：；？！ー…‥」』）】］｝〉》〕々ゝゞヽヾ`, their half-width forms, and small kana.
  - Must not end a line: `「『（【［｛〈《〔` and their half-width forms.
- A ruby group never splits.
- Characters of different sizes on one line share a baseline.
- Line height is the line height of the font at the text size of the area, plus room for ruby when present, plus the text area’s line spacing. Letters that are larger than the text size, and pictures, make the line higher only when their shapes need more room above or below than that. So a large letter does not push the lines apart more than needed, and smaller letters change nothing.

### 3.3 Paging

Pages are used only with auto size off (4.1). A text area with auto size always has one page. There, a `[page]` tag works as a line break and is reported in the debugger.

- A page holds only whole lines that fit the text area’s height minus padding.
- A new page starts after `[page]`.
- A page that begins by itself does not start with empty lines.
- A line taller than the text area gets its own page and is clipped, with a debugger warning.
- **Sentence rule.** This stops a sentence from being cut in half between two pages.
  - It applies only when the remaining text, up to the next `[page]`, does not fit on the current page.
  - Find the last sentence end in the last third of the page’s lines (rounded up, so line 3 of 3, or lines 3–4 of 4). End the page there, also in the middle of a line; the rest is laid out again from the next page on. If there is none, fill the page.
  - A sentence ends at `. ! ? …` followed by a space or line break, or at `。！？`. Closing quotes and brackets directly after it belong to the sentence.
  - The rule is used only for text that is typed letter by letter. The setting “End pages at sentences” turns it off for a text area.

Example with room for three lines. “Ask Marten at the harbor.” moves to page 2 as a whole:

```text
Page 1:  The old bridge is broken.
         You will need a boat to
         cross the river.

Page 2:  Ask Marten at the harbor.
```

A sign reading “Bakery / Open 8 to 16. / Closed today. Sorry!” fits in three lines and must stay on one page.

### 3.4 Timing

- All timing is in frames. Speed is stored as whole hundredths of a frame, so `0.5` types two characters per frame. `0` shows the text all at once (4.4).
- The first letter appears in the first frame after Set text. Every letter then takes its own time before the next one appears.
- Spaces count as characters. Line breaks take no time. The time of a `[wait=30]` comes after the time of the letter before it.
- **Pause typing** stops the typing; effects keep moving. Set text ends a pause. A hidden text area does not type; it starts or goes on when shown.

### 3.5 Effects

Effects depend only on the text area’s frame counter, which runs from the moment the text area exists, and the character’s index in the text. There is no random state and no decimal math.

- **Wave:** there is one stored table of 256 whole-number sine values, scaled by 1024. `step = ((frame mod period) × 256 div period + index × 10) mod 256`. The vertical offset is `(table[step] × height + 512) >> 10`.
- **Shake:** with `n = frame div interval`, use unsigned 32-bit math:
  - `h = n × 374761393 + index × 668265263`
  - `h = (h xor (h >> 13)) × 1274126177`, then `h = h xor (h >> 16)`
  - `dx = (h and 65535) mod (2 × strength + 1) − strength`
  - `dy = (h >> 16) mod (2 × strength + 1) − strength`

### 3.6 Call tags

A `[call=name]` tag is **reached** as soon as everything before it is finished:

- After a letter: in the same frame as that letter appears. This also holds when the tag is the last thing on a page or in the text, or stands before `[wait]` or `[page]`.
- After `[wait]` or `[wait=30]`: when the wait is over. A `[wait]` at the end of a page is one stop together with the end of the page; tags after it are reached with Continue.
- At the start of a text or directly after `[page]`: when that page begins.

**Text that appears all at once** reaches every `[call]` tag on the page in the frame the page is shown, or every one up to the next `[wait]`. A `[wait=30]` is ignored in such text. Tags on later pages are reached when their page is shown. The same goes for tags that the player skips past with Continue.

- Each tag raises its own event, in the order they stand in the text, also when several are reached in one frame. `NameInCallTag$` gives the right name in each.
- The name is free text chosen by the user: any characters except `]`, spaces included. The condition ignores the difference between a–z and A–Z. `NameInCallTag$` returns the name exactly as written, so it can also carry a value, as in `[call=sound:door]`.
- Only `[call=…]` makes a custom trigger. Other unknown tags, such as `[gate]`, are shown as written (3.1).
- A tag is raised once each time the text runs. Setting the same text again while it is in use raises nothing.
- In a hidden text area, no tag is reached until the area is shown.

### 3.7 Icons and buttons

There are two kinds of pictures in a text. They have different tags, lists and windows, because they are different things:

- An **icon** is a picture that is always the same, such as a coin. `[icon=coin]` shows the icon with that name. Icons are listed in the Text areas window (4.3).
- A **button** is what the player presses. `[button=jump]` names what it is used for, and the picture depends on the **controller** that is shown, such as xbox or keyboard. The Buttons window (4.9) has a table with the picture of each button on each controller. Events can change the controller, and the picture of a button when the player chooses another key (4.4).

Pictures are .png files, and .gif files that may be animated. The name of the file is the name of the picture. There are no pictures of our own: the user adds them.

**In a text, a picture is one letter.**

- It is typed, counted, waves and shakes like a letter, and works in the waiting symbol. `LastTypedLetter$` gives an empty text for it. A line may break before and after it.
- It takes its own width plus one font pixel. Its middle stands at the middle of the capital letters.
- One pixel of the picture is one font pixel. So it grows with the text size, with the same rules as letters (5): sharp in whole sizes, mixed by coverage in between.
- It keeps its own colors, and has no outline and no shadow.
- A picture that is not there is drawn as a hollow box and reported in the debugger, with the reason: no icon or button with this name, or no picture for the controller.

**Another controller or another picture for a button** lays out the texts with buttons again and keeps the first visible character on screen. Nothing starts again: the typing goes on where it was, and no event is raised twice.

**Animated pictures** repeat for ever, with the times of the file. A time under 2 hundredths of a second counts as 10, as in web browsers. The time runs from the start of the frame with the frame rate of the application, for all pictures together, so the same picture shows the same frame everywhere. It also runs in a text that is all at once or paused.

A picture can have up to 256 × 256 pixels, and all frames of one picture together up to 1,000,000. The pictures are turned into finished frames when they are added in the editor, so the game never reads .png or .gif files.

## 4. Fusion interface

### 4.1 Text areas

One Pixel Text object holds any number of **text areas**. A text area is a place where text is shown. It has a name, a position, a size and settings for how its text looks. It is invisible in itself and draws no background or frame. **Text** is what the window or an event puts into it.

- A new object has one text area named `main`, with a text that shows what tags can do: “Pixel Text can show [color=#FFD040]colored[/color] and [wave=4,25]waving[/wave] text.” The user sets up the rest in the Text areas window (4.3).
- Names ignore the difference between a–z and A–Z, and must be unique within the object.
- **Empty names.** In actions, state tests and expressions, an empty name means the first text area in the list. In “On …” conditions, it means any text area, and `TextAreaOfEvent$` then tells which one.
- An action on a text area that does not exist does nothing and is reported once in the debugger.
- Text areas are drawn in list order. Ones created during the game are drawn last. For different depths, use one object per layer.

**Position**

- Positions are frame coordinates, the same in the window, in actions and in expressions. With Fusion’s own “Follow the frame” option off, they are measured from the corner of the game window: the text keeps its place on the screen while the level scrolls. With it on, they are positions in the frame, and the text scrolls with the level.
- Where the Pixel Text object itself stands does not matter. To move text areas with something, attach them to it.
- Use Fusion’s own “Follow the frame” option (Properties, Runtime Options) instead of a property of our own. In the SDK this is `OEPREFS::SCROLLING_INDEPENDENT`. A new object should start with it off, so that text stays in place when the level scrolls. It applies to the whole object. Use two objects to have both kinds.
- A text area attached to an object always follows it on the screen, whatever this option says. Its position is measured from the object’s own position (its hot spot). “Set position” detaches it. “Detach from object” leaves it where it is.
- The object must keep working when it is outside the visible area. The SDK flags `NEVER_SLEEP` and `NEVER_KILL` are meant for this.

**Auto size**

| Auto size | Lines | Size | Good for |
| --- | --- | --- | --- |
| 0: Off (use pages), the standard | Wrap at the width | Fixed. Text that does not fit goes on to new pages | Dialog |
| 1: Width | Never wrap by themselves | Gets as wide as the longest line needs | Menu items, names, scores, damage numbers |
| 2: Height | Wrap at the width | Gets as tall as the text needs | Speech bubbles, item descriptions |

- With auto size, the size of the text area is its **smallest** size. It grows only when the text and padding need more room, and goes back when the text gets shorter.
- **Alignment decides the direction.** Left grows to the right, Center grows both ways, Right grows to the left. Top grows down, Middle grows both ways, Bottom grows up. When growing both ways, half of the extra size, rounded down, goes to the left or to the top.
- Line breaks written by the user are always kept. With auto size “Width”, two written lines stay two lines, and the area grows in height too if they need it.
- With auto size “Height”, a ruby group or a single character wider than the area makes it wider.
- Typed text gets its final size before the first character appears, so the text does not move while it is typed.
- There is no maximum size. The user guide must say that long text can leave the screen, and recommend auto size off for text of unknown length.

**In the frame editor**, the object is only its icon, 32 × 32 pixels. One object holds many text areas, which can overlap and which events move and make, so outlines in the frame would confuse more than they explain. The Text areas window shows what each text area looks like.

### 4.2 Properties

The Properties panel has four items of our own. Three have a button that opens a window:

| Property | Button | Window |
| --- | --- | --- |
| Text areas | Edit text areas | 4.3. The Edit command in the object’s right-click menu opens it too |
| Buttons | Edit buttons | 4.9 |
| Import/Export | Import or export | 4.10 |

The fourth is a check box, **Send errors to output window**, which is on at first. See “Debugger” in section 5.

### 4.3 Text areas window

A window for setting up text areas. It shows and previews **one text area at a time**. Seeing them all together, and dragging them, is not part of version 1. The window never refers to other Fusion objects. It uses the same groups, names and order as the menus of the event editor.

**Text areas:** the names of all text areas, with the buttons Add, Duplicate, Remove, Up and Down. Add makes one with the standard settings and places it below the last one. Duplicate copies everything, raises the number at the end of the name (`menu1` becomes `menu2`), and places the copy directly below the original. At least one text area must remain.

**Fonts in this object:** a second list with the buttons Add and Remove. A font is stored in the object once, however many text areas use it. Adding a font with the name of one that is there replaces it. Text areas that used a removed font get the built-in one.

**Icons in this object:** a third list, with a small picture and the name of each icon, and the buttons Add and Remove. Add takes several files at once. An icon with the name of one that is there replaces it.

**Settings of the selected text area**

| Group | Setting | Type |
| --- | --- | --- |
| Text | Show at start | checkbox, on by default |
| | (no label) | text, several lines; tags allowed |
| Typing and pages | Typing speed | number, frames per letter, decimals allowed; 0 = all at once |
| | Page scroll | number of frames; 0 (default) = the new page appears at once; only with auto size off |
| | Waiting symbol | text, empty by default; empty means no symbol |
| | (position of the waiting symbol) | Bottom left, Bottom center, Bottom right (default), After the text |
| | offset X/Y | numbers; pixels from that position |
| | End pages at sentences | checkbox, on by default; only when typed and with auto size off |
| Position and size | Name | text; the window refuses empty and duplicate names |
| | Position X/Y, Size W/H | numbers |
| | Auto size | Off (use pages), Width, Height |
| Style | Font | one of the fonts in the object, or the built-in font |
| | Ruby font | one of the fonts in the object, or none. Help text: “Ruby (furigana) is small text above a kanji that shows how to read it. This is the font for that small text. None = no ruby text is shown” |
| | Text size | number from 0.5, decimals allowed |
| | Text color | color |
| | Alignment | Left, Center, Right |
| | Vertical alignment | Top (default), Middle, Bottom |
| | Line spacing, Padding | number |
| | Outline | checkbox, on by default, and its color, black by default. White text with a black outline can be seen on every background |
| | Shadow offset X/Y, Shadow color | numbers, color; offset 0, 0 means no shadow |

Settings that have no effect with the current choices are grayed out, for example Page scroll with auto size, and the position of a waiting symbol that is empty.

**Text** is the text the area holds when the frame starts. Fixed menus and signs then need no events. If the area is not shown at start, the text waits until the area is shown. An empty text shows nothing, in the preview as in the game.

**Insert tag** opens a menu with the tags. The tag goes around the selected words, which stay selected.

| Entry | Tag |
| --- | --- |
| Color... (opens the color picker first) | `[color=#FFD040]...[/color]` |
| Size | `[size=2]...[/size]` |
| Wave | `[wave=4,25]...[/wave]` |
| Shake | `[shake=1,4]...[/shake]` |
| Typing speed | `[speed=6]...[/speed]` |
| Ruby | `[ruby=small text]...[/ruby]` |
| Button, a menu with the buttons of the object and their pictures | `[button=jump]` |
| Icon, a menu with the icons of the object and their pictures | `[icon=coin]` |
| Line break | `[br]` |
| Space without line break | `[space]` |
| Wait for Continue | `[wait]` |
| Wait 30 frames | `[wait=30]` |
| New page | `[page]` |
| Raise an event | `[call=name]` |

**Waiting symbol** is an optional sign, such as `▼`, that tells the player to press a button.

- Off unless the user types something in the field. Without it, nothing is drawn and nothing else changes.
- Shown exactly while “Text is waiting for Continue” (4.5) is true, and hidden otherwise. The events are raised as usual, so users can still show their own object instead.
- Placed at its position inside the padding, moved by its offset. It can leave the text area, for example to stand on the edge of the user’s own dialog box. It always stays where it was put, also when the text gets there. The user then moves it with the offset.
- “After the text” is directly after the last visible letter, also at a `[wait]` in the middle of a page.
- Uses the text area’s font, size, color, outline and shadow. The tags `color`, `size`, `wave`, `shake`, `icon`, `button` and `space` work in it. Other tags are ignored and reported in the debugger.
- Never affects line breaks, pages, the size of the area, or the text expressions.

**Preview**

- Shows the selected text area with its text, drawn by the same core as in the game.
- Zoom steps: 25 %, 50 %, 100 %, 200 %, 300 %, 400 %. From 100 % up, every pixel matches the game. **Fit** picks the largest step that shows the whole area. Drag to pan when the area is larger than the preview.
- Buttons are shown for the “Controller at start” (4.9).
- **Play** runs typing, effects, animated pictures and page changes as in the game. A click in the preview works as Continue.
- The background color of the preview can be changed, so that white and black text can both be seen. This is not saved in the object.

**OK** saves all changes. **Cancel** discards all changes since the window was opened.

**Storage.** The settings, fonts, icons and buttons are saved inside the object, with a version number, little-endian, readable by every runtime (`core/saved_data.cpp`). A later version adds its settings at the end of each text area. Older data simply ends before them, and they keep their standard values. Data of the first test builds (version 1 of the data) can still be read.

### 4.4 Actions

| Menu | Action | Parameters |
| --- | --- | --- |
| Text areas | Create text area | new name, name to copy, x, y |
| | Delete text area | name |
| | Show text area | name |
| | Hide text area | name |
| Text | Set text | name, string |
| Typing and pages | Continue (finish typing or next page) | name |
| | Pause typing | name |
| | Resume typing | name |
| | Set typing speed | name, frames per letter (decimals allowed); 0 = all at once |
| | Set page scroll | name, frames; 0 = no scroll |
| | Set waiting symbol | name, string; empty means no symbol |
| | Set waiting symbol position | name, 0 bottom left, 1 bottom center, 2 bottom right, 3 after the text; offset x, offset y |
| | End pages at sentences (on or off) | name, on/off |
| Position and size | Set position | name, x, y |
| | Set size | name, width, height; with auto size the smallest size |
| | Set auto size | name, 0 off, 1 width, 2 height |
| | Attach to object | name, object, offset x, offset y |
| | Detach from object | name |
| Style | Set font | name, font: the name of one in the object, or a `.pixelfont` file |
| | Set ruby font | name, font; empty means no ruby text |
| | Set text size | name, size from 0.5, decimals allowed |
| | Set text color | name, color |
| | Set alignment | name, 0 left, 1 center, 2 right |
| | Set vertical alignment | name, 0 top, 1 middle, 2 bottom |
| | Set line spacing | name, pixels |
| | Set padding | name, pixels |
| | Set outline | name, on/off, color |
| | Set shadow | name, color, offset x, offset y; offset 0, 0 means no shadow |
| Buttons | Set controller | name of a controller in the Buttons window |
| | Set button | button, controller (empty = the one that is shown), name of a picture of that controller |
| | Reset buttons | none; undoes every Set button |

**Same settings in the window and in actions.** Every setting in the Text areas window can also be changed during the game, except the name. The submenus have the same names and the same order as the groups of the window. When a setting is added to one, add it to the other.

- “Typing and pages” and “Style” actions change the text area’s defaults: for the text it shows now and for all later texts. Tags in the text override them for the part they surround.
- **Typing speed 0** also works in the middle of a text: the rest appears at once. A text that is already there does not start to be typed when the speed is raised again; the next one does.

**Set text**

- The typing speed of the text area decides whether the text is typed. With 0 it appears all at once.
- The same text again does nothing while it is still in use, so Set text is safe in an “Always” event.
- The same text starts again if its dialog has ended. When it is typed, it also starts again if the area is hidden. A player can then talk to the same character twice.
- Set text with a typed text shows the area if it was hidden. With typing speed 0 the area stays hidden, and an empty text shows nothing and raises no events.

**Continue**

- While typing, show everything up to the next `[wait]` or the end of the page. A `[wait=30]` in between is skipped. `[call]` tags in the skipped part still raise their events, in order.
- At a `[wait]`, go on typing. On a full page, go to the next page.
- After the last page, raise “On dialog ended” once. After that, do nothing until new text starts.
- During a page scroll, complete the scroll at once.
- Do nothing in a hidden text area and while typing is paused.
- Ignore Continue in the same frame as the text was set. Otherwise the key press that opens a dialog also skips its first page.

**Buttons**

- These actions are for the whole object, so they have no name of a text area. They hold until the frame ends.
- Which controller the player uses is up to the events, because a game decides this in its own way.
- Set controller with the controller that is shown does nothing, so it is safe in an “Always” event.
- A controller, button or picture that does not exist changes nothing and is reported in the debugger.

**Other rules**

- Create text area copies the size and all settings of an existing text area, but not its text. The new one is shown and empty. The user can style one text area in the Text areas window and reuse it during the game.
- Create text area with a name that exists replaces the old one and reports it in the debugger.
- Attach to object uses Fusion’s normal object picker in the event editor, so no object names are typed. It follows the first object picked by the event. If that object is destroyed, the text area is hidden and detached.
- Set font first looks for a font with this name in the object; the folder and `.pixelfont` do not matter. Otherwise it loads the file, once: every text area and object that uses the same file shares it, and it stays loaded until the application ends. An empty name is the built-in font.
- Page scroll moves the old page up and out over that many frames, while the new page follows from below. Typing starts when the scroll ends.
- Changing the size, the auto size, or the text size, font, ruby font, alignment, padding or spacing, lays the text out again and keeps the first visible character on screen.

### 4.5 Conditions

| Menu | Condition | When |
| --- | --- | --- |
| Text areas | Text area is shown (name) | State test |
| Typing and pages | On typing started (name) | A page begins typing, or typing goes on after a `[wait]`. Hide the “next” arrow here |
| | On letter typed (name) | A character appeared by typing, spaces included; for typing sounds. At most once per frame |
| | On [call] tag reached (name, call name) | The text got to a `[call]` tag (3.6). An empty call name means any |
| | On waiting for Continue (name) | The text has stopped at a full page, a `[wait]` or the end of the last page. Show the “next” arrow here |
| | On dialog ended (name) | Continue was used after the last page |
| | Text is being typed (name) | State test |
| | Text is waiting for Continue (name) | State test |
| | Text area is on the last page (name) | State test |
| Position and size | Mouse pointer is over text area (name) | State test; the area as shown, with auto size. Never true for a hidden one |
| | Object overlaps text area (object, name) | State test; compares the object’s rectangle with the area as shown. Never true for a hidden one. When there are several copies of the object, only those that overlap stay picked for the actions. When none does, the picked objects stay as they are, for a negated condition |

- **Text that appears all at once** raises no “On typing started” or “On letter typed”. It counts as waiting for Continue only when it has more than one page or a `[wait]`. Score displays, signs and menus therefore raise no events by themselves.
- Several events raised in one frame must all be delivered, once each and in order. The core puts them in a queue, and the extension delivers them at the object’s next update with the SDK’s `GenerateEvent`.
- An event raised while others are being delivered waits until the next frame, so events cannot loop endlessly.
- When several apply at once, the order is: typing started, letter typed, [call] tag reached, waiting for Continue.

### 4.6 Expressions

| Menu | Expression | Returns |
| --- | --- | --- |
| Text areas | `TextAreaOfEvent$` | In any “On …” event: the name of the text area that triggered it |
| Text | `TextWidth(name)`, `TextHeight(name)` | Size in px of the text on the current page, fully shown, without padding |
| | `NumberOfLines(name)` | Lines on the current page |
| | `LineY(name, line)` | Y position of a line on the current page, for placing a menu cursor |
| | `IgnoreTags$(text)` | The text with its tags turned off (`[` becomes `[[`), for names typed by the player |
| Typing and pages | `NumberOfLettersShown(name)` | Characters shown so far on the current page, without tags |
| | `LastTypedLetter$(name)` | The last character typed |
| | `CurrentPage(name)`, `NumberOfPages(name)` | Current page and number of pages, both from 1 |
| | `NameInCallTag$` | In “On [call] tag reached”: the name in the tag |
| Position and size | `TextAreaX(name)`, `TextAreaY(name)` | Left and top edge as shown, with auto size. Same coordinates as Set position |
| | `TextAreaWidth(name)`, `TextAreaHeight(name)` | Size as shown, with auto size and padding. For fitting a bubble graphic behind the text |

### 4.7 Expected usage

The Text areas window has a typed text area `dialog`, not shown at start, and `menu1` to `menu3` with the texts “New game”, “Options” and “Quit”.

```text
* Player overlaps Guard  +  Upon pressing "Z"  +  Pixel Text : X Text area "dialog" is shown
     Pixel Text : Set text : "dialog", "Hello [wave=4,25]there[/wave]!"

* Upon pressing "Z"
     Pixel Text : Continue : "dialog"

* Pixel Text : On waiting for Continue "dialog"
     NextArrow : Reappear

* Pixel Text : On typing started "dialog"
     NextArrow : Make invisible

* Pixel Text : On dialog ended "dialog"
     NextArrow : Make invisible
     Pixel Text : Hide text area : "dialog"

* Upon pressing "Down"
     Pixel Text : Set text color : "menu" + Str$(Selected), white
     Selected : Add 1
     Pixel Text : Set text color : "menu" + Str$(Selected), yellow
```

“X” marks a negated condition: the guard only starts a dialog when none is open. Loaded fonts are shared by all objects.

### 4.8 Texts in the Fusion editor

Every parameter prompt explains itself, for example “Alignment (0 = left, 1 = center, 2 = right)”. Actions that take a number as a choice repeat its meaning in the event text, so that a finished event can be read without opening it. Keep prompts under 70 characters and event texts under 90, because Fusion has shown a very long prompt as blank. The build checks this.

### 4.9 Buttons window

- **Controllers:** the list of controllers, each with the number of its pictures. **Add folder...** adds one from a folder: the folder is the name of the controller, and each .png and .gif file in it a picture. A folder without pictures, but with folders that have some, adds a controller for each of those. Adding a controller that is there adds its pictures, and replaces those with the same name. **Remove** removes a controller with its pictures.
- **Controller at start:** the one that is shown until an event sets another one, also in the preview of the Text areas window.
- **Buttons:** a table with a row for each button and a column for each controller. A cell shows the picture and its name, or “! missing” in red. **Add** makes a button and lets the user type its name, **Rename** and **Remove** are for the selected one. A double-click on a name renames it too. A click selects a cell at once, also the one with the name. Beside them stands the tag of the selected button. The window refuses empty and duplicate names, and names with a `]`.
- **Pictures:** the pictures of the controller of the selected cell, and none while a name is selected. A click on one uses it. **Find** shows only those with the typed letters in their name.
- **Sample:** a text, as each controller shows it, one below the other. The text and the **Font** beside it are only for trying, and are not saved.
- Below, the window lists the cells without a picture. This is no error: OK works anyway.
- **OK** saves all changes, **Cancel** discards them.

### 4.10 Import/Export window

Takes the fonts, icons and buttons of an object to another object or game. Text areas are not part of it.

- **Export** shows what is in the object, and saves all of it in one `.pixelkit` file.
- **Import** shows what is in the chosen file, and what will happen: what is new, and what is replaced because the object has something with the same name. Everything else in the object stays. Nothing changes before the user clicks **Import**.
- The table of buttons is joined cell by cell: a picture that the file has for a button on a controller replaces the one in the object. The “Controller at start” stays, unless the object has no controllers yet.
- Import is done at once, and **Close** only closes the window.

A `.pixelkit` file has the magic `PXTK` and the same parts as the saved object (`core/saved_data.cpp`). A damaged file is refused with a message.

## 5. Architecture, drawing and ports

**The core draws, the platform shows.** The core parses tags, lays out, pages, keeps timing and draws each text area into its own image: 32-bit color with alpha. The platform code only puts that finished image on screen at normal size. It never scales, rotates or tints it. The one exception are Fusion’s own effects (the Effects tab), if the user chooses one; they apply to the whole object. This keeps each port small, and makes sharpness independent of the platform.

| Platform | Language | Order |
| --- | --- | --- |
| Windows | C++ with the DarkEdif SDK | First |
| HTML5 | The same core as JavaScript (Emscripten), plus JavaScript to show the image | Second |
| Mac | C++ with the DarkEdif SDK, plus Mac code to show the image | Third |

Start with Windows for this first version.

There is one core, in C++. For HTML5 it is converted to JavaScript with Emscripten, so there is no second implementation that could differ. Only the thin layer that shows the images is written again for each platform (`extension/Platform.hpp`).

**Text sizes**

- Sizes are stored as whole hundredths, so `1.5` is 150. The smallest is 50.
- **Whole sizes** (1, 2, 3) are perfectly sharp. Every pixel is either fully on or fully transparent.
- **Sizes in between** use coverage: a screen pixel that a letter covers by half becomes half transparent. The result is the same as enlarging to the next whole size and averaging down, but needs no large temporary image. All letters keep even stroke widths, with slightly soft edges. Do not use nearest-neighbour for these sizes, because some strokes would become wider than others.
- Coverage uses whole numbers only. One font pixel is `size` units wide, and one screen pixel is 100 units wide. Add up the overlap areas of all “on” font pixels with the screen pixel, from 0 to 10000. `alpha = (area × 255 + 5000) div 10000`. For whole sizes this gives only 0 and 255.
- Letters are measured from the baseline, so the baseline is sharp at every size.
- Add up letter widths in hundredths of a pixel, and round each letter’s start position to a whole pixel. Letter shapes can then be cached per size.
- Outline and shadow offset scale with the text in the same way. The shadow offset is rounded to whole pixels.

**Drawing rules**

- Letters start at whole-pixel positions. No other smoothing than the coverage above.
- Blend in 8 bits per channel with colors already multiplied by alpha, and round every step as `(a × b + 127) div 255`. On the screen, Fusion’s own blending may differ by one color level for half transparent pixels.
- Draw order: all shadows, then all outlines, then all glyphs, so effects never cover neighboring letters.
- The outline is 1 font pixel wide, includes the corners, and scales with the text.
- The shadow is a copy of the glyph, and of its outline when that is on, moved by the shadow offset in font pixels.
- The image of a text area has a margin for outline, shadow and effects, so they are never cut off at the edge. Clip only lines that are taller than an area without auto size, and text that moves during a page scroll.
- A missing character draws as a hollow box and is logged once.

**Memory and speed**

- Keep the font in memory as 1-bit data, exactly as in the file. Do not expand the whole font to color.
- Set no limit of our own on the length of a text. Texts are often loaded from a file, and Fusion’s expression editor only limits what is typed into it.
- Lay out only when text or layout settings change.
- If a text area is larger than the screen, make an image only for the part that is on the screen. Otherwise a very long line with auto size would need a huge image.
- Redraw a text area’s image only when its content changes: a new character, a moving effect or a changed setting. A text area that stands still costs one image copy per frame.

**The object covers the window.** While the game runs, the object is as large as the game window, because Fusion draws an object only when its rectangle can be seen. It has an empty collision mask, so nothing collides with it.

**In the editor.** The windows use the same C++ core as the Windows runtime, so the preview cannot differ from the game. They run inside Fusion’s own process, and a crash there could close Fusion and lose unsaved work. Check all input, and never let an error leave a window’s code.

**Scaling the whole game.** A game window stretched by a non-whole factor can blur or distort any text, and the extension cannot prevent it. Test how each runtime scales its frame, and document the settings that keep pixels sharp.

**Files.** Fonts must be packageable inside the built application on every target. The fonts chosen in the Text areas window are stored inside the object, so they are always part of the game. Only a font that an event loads from a file has to be added by the user: it is looked for in the application’s Binary Data and then next to the application, by file name. A path from the developer’s computer does not exist on the player’s computer.

**Saving.** Not part of version 1. DarkEdif removed its support for Fusion’s frame save/load.

**Debugger.** List each text area with its text, page, state, position and font, and the last problem.

Every problem is also written to the output window of the debugger, unless “Send errors to output window” is off: `Pixel Text: Event 42: There is no text area "dialog"`.

- The number is that of the event that was running. Problems that do not come from an event have none, such as those in the start text, or those found while the text is being typed.
- Each different message is written once.
- A message starts with “Note:” when it may be meant like that: a button without a picture for one of the controllers, a `[call]` tag that no event reacts to, and an “On ...” condition for a text area that does not exist at that moment.
- Also reported: letters that the font does not have, text that is replaced again and again before it is typed out, and values that are out of range.
- Players never see any of this.

**Build.** GitHub Actions builds the extension on every push, runs the tests, and offers the `.mfx` files for download. The DarkEdif SDK (https://github.com/SortaCore/MMF2Exts) is fixed to one commit, the one that the author’s other extensions use and that is known to work in Fusion. Once a week the newest SDK is built as a test, so that an update can be planned: SDK version 20 and the new HTML5 runtime are expected to bring some. See `building.md`.

## 6. Milestones and acceptance

| Milestone | Done when |
| --- | --- |
| 1. Windows drawing | Pictures appear pixel for pixel in Direct3D 9 and Direct3D 11, in a scrolling frame, on a second layer, with the object outside the visible area, and next to objects drawn before and after it. The effect of a stretched window is written down. A bare test extension is not needed: the author’s Tiled extensions already draw and open windows in the same way |
| 2. Font tool | `Silver.ttf` exports with no settings. Text rebuilt from `Silver.pixelfont` matches a 19 px monochrome FreeType rendering pixel for pixel in an automated test |
| 3. Core | The stress test below passes. Automated tests pass for tags, line breaking, ruby, paging, the sentence rule, sizes, auto size, the waiting symbol, call tags, effects, Continue in every state and the storage format |
| 4. Windows extension | The example in 4.7 runs in Fusion, with the text areas made by actions. Events fire once each. Continue in the frame that opens a dialog is ignored. 50 static text areas and one typing hold 60 fps on a test machine whose specification is recorded |
| 5. Text areas window | Everything in 4.2 and 4.3 works. The example in 4.7 runs with text areas made in the window. The preview at 100 % matches the running game pixel for pixel. Text areas survive saving, closing and reopening the project, and copying the object to another frame. |
| 6. HTML5 | Layout and image tests match the Windows output exactly. The same example runs in a browser |
| 7. Mac | Same tests and example pass in a Mac build |

**Stress test with very long text.** Run it in the core tests (milestone 3), in Fusion with the text loaded from a file (milestone 4), and on HTML5 and Mac.

- Texts of 10,000 and 100,000 characters: English with tags, Japanese, and one single word without spaces.
- Each text with all three choices of auto size, both typed and all at once.
- Nothing crashes, and no text is lost: the pages put together contain every character.
- 100,000 characters take about ten times as long to lay out as 10,000, not much more. Record both times.
- Typing holds 60 fps, also near the end of the text.
- Set text with the same long text in an “Always” event holds 60 fps.
- Setting long texts 1,000 times in a row does not make memory use grow.

**Not in version 1:** saving the state of texts, showing or dragging several text areas at once in the window, fade, pop and slide-in reveals, gradients, named styles, a message backlog, a maximum for auto size.

### Open questions

1. Which HTML5 runtime should the port target? A new one was announced in April 2025. Check whether it has been released before starting milestone 6.
2. How are data files read on HTML5 and Mac?
3. Is a Mac with Xcode, and Fusion’s Mac exporter, available for building and testing? Both are needed for milestone 7.

## 7. What changed since version 3

**Decided before the build**

- The name is Pixel Text, and the font file is `.pixelfont` with the magic `PXF1`.
- US spelling.
- The Effects tab is on. Effects are nice to have, and may not hold up a release.
- New condition “Mouse pointer is over text area”.
- Fonts are stored in the object. Set font takes the name of a font or a file.
- One C++ core for all platforms instead of a second one in JavaScript.
- The bare drawing test of milestone 1 is part of the first real build.

**Settled during the build.** Each of these is written in its section above.

- 3.1: limits of `size`, `wave` and `shake`; when ruby text appears; line breaks inside ruby.
- 3.2 and 3.3: spaces and empty lines at breaks; a page can end in the middle of a line. The example has a shorter sentence, because the old one did not fit on one line of its own page.
- 3.4: when the first letter appears; the order of a letter’s time and a wait; Set text ends a pause.
- 3.6: `[wait]` at the end of a page is one stop.
- 4.1: attached text areas are measured from the object’s hot spot; what detaches them.
- 4.4: Continue in hidden and paused text areas; empty texts; the same text again.

**Changed after the first try in Fusion**

- 4.1: in the frame editor the object is only its icon. Before, it drew the outline, name and text of every text area.
- 4.3: new text areas have an outline, because white text cannot be seen on Fusion’s white frames.

**Version 5: one language for the window and the menus**

- 4.1: positions in the window are frame coordinates, as in events. Before, they were measured from the object’s icon, so moving the object moved its text areas.
- 4.1: “If text doesn’t fit” (stay inside, grow wider, grow taller) is now “Auto size” (off, width, height).
- 4.3 to 4.6: the window and the three menus have the same groups in the same order: Text areas, Text, Typing and pages, Position and size, Style. “Show at start” belongs to Text areas, as the actions Show and Hide text area do.
- 4.3: “Default text” is now “Text”, and new text areas start with a real text instead of a sample in the preview. The button Insert tag replaces the list of tags.
- 4.3 and 4.4: typing speed 0 replaces “Text appears: all at once”. Page scroll, a number of frames, replaces the page transition. The waiting symbol has a position and an offset.
- 4.5: new condition “Object overlaps text area”. “Text area is visible” is now “Text area is shown”.
- 4.6: `PlainText$` is now `IgnoreTags$`.
- The numbers of the actions, conditions and expressions changed, so events made with the first test builds have to be made again.

**Version 6: icons and buttons**

- 4.2, 5: the property “Send errors to output window”, event numbers, and more kinds of problems that are reported. Objects of 1.0.0-beta.1 get the property when their project is opened, and keep everything else.
- 3.7, 4.9: icons and buttons, two new kinds of pictures in a text, with the Buttons window and three actions.
- 4.10: the Import/Export window and the `.pixelkit` file.
- 3.1, 3.2: the tag `[space]`, for a space where the line must not break and no sentence ends.
- 3.2: larger letters only make a line higher when they need it. Before, a line got the full line height of its largest letter.
- 3.1: `[break]` is another way to write `[br]`, and Insert tag has the entry Line break.
- 4.6: the names of the expressions have the words of their menu entries: `EventArea$` is now `TextAreaOfEvent$`, `LineCount` is `NumberOfLines`, `VisibleLetters` is `NumberOfLettersShown`, `LastLetter$` is `LastTypedLetter$`, `Page` is `CurrentPage`, `PageCount` is `NumberOfPages`, `CallName$` is `NameInCallTag$`, and `AreaX`, `AreaY`, `AreaWidth` and `AreaHeight` start with `TextArea`. Their numbers stay, so events keep working.
- 4.2: three properties instead of one. Objects made with earlier test builds lose their text areas and fonts once, because Fusion’s data for them is made anew. Events keep working.
- 4.3: the waiting symbol stays where it was put. Before, it moved away from the text. “Create” and “Delete” are now “Add” and “Remove”, and “Show at start” is in the group Text.
