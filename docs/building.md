# Building Pixel Text

## What is where

| Folder | Content |
| --- | --- |
| `core/` | Everything that is not about Fusion: tags, pictures, lines, pages, typing, drawing, saving. Read it in this order: `tags`, `kit` (fonts, icons and buttons), `layout`, `playback`, `painter`, `text_area`, `area_list`, `saved_data` |
| `extension/` | The Fusion object. `menus.py` is the one list of all actions, conditions and expressions. `Platform.hpp` is all that a new platform has to provide |
| `extension/windows/` | The Windows versions of `Platform.hpp` and of the three windows of the editor. `Window.hpp` is what they share. What they do without Windows is in `AreaFields`, `KitEditing` and `Preview` |
| `font_tool/` | The web page that makes `.pixelfont` files |
| `sheet_slicer/` | The web page that cuts a sheet of buttons or icons into pictures. It reads the letters on them (`letters.js`, `read.js`), names them (`names.js`, `groups.js`), and finds the grid and the styles (`sheet.js`) |
| `examples/` | An example for Fusion. All pictures in it were drawn for it: only add pictures that may be passed on |
| `tests/` | Tests. `tests/fusion/` has a small stand-in for the SDK, so that events and drawing are tested without Fusion |
| `tools/` | Programs that help while working on it |
| `ci/` | The script that puts the extension into the SDK |

## Without Fusion, on Linux or a Mac

```bash
make -j test          # all tests
make -j test-safe     # the same with checks for memory errors
make preview          # draws a text into a picture, see tools/preview.cpp
make windows          # the windows of the editor as a Windows program, see tools/windows.cpp (needs MinGW)
```

## The extension

GitHub builds it on every push (`.github/workflows/build.yml`). To build it on Windows yourself you need Visual Studio 2022
with *Desktop development with C++*, Git and PowerShell 7:

```powershell
git init sdk
git -C sdk remote add origin https://github.com/SortaCore/MMF2Exts.git
git -C sdk fetch --depth 1 origin 6bdf798e7733806a53fca3a7ac36e6eb6b8db57b
git -C sdk checkout -B master FETCH_HEAD
./ci/assemble.ps1 -Sdk sdk
```

Then open `sdk/DarkEdif/Pixel Text/Pixel Text.Windows.vcxproj` and build *Edittime Unicode* (for the editor) and *Runtime
Unicode* (for built games). The files are in `sdk/MFX`.

## Changing actions, conditions and expressions

1. Change the list in `extension/menus.py`.
2. Run `python3 extension/menus.py`. It writes `DarkExt.json`, `MenuIds.hpp` and the links in `Extension.cpp`, and tells you
   which function is missing in `Extension.hpp`.
3. Before the first final version is published, run `python3 extension/menus.py --release` once. From then on every entry keeps its number,
   which the events in people's games refer to.

## Adding a setting to text areas

1. Add it to `AreaSettings` (`core/settings.h`), and **at the end** of the list in `forEachSetting` (`core/saved_data.cpp`).
   Older projects then still load.
2. Add a field to the window's table in `extension/AreaFields.cpp`, and an action to `extension/menus.py`.

## Changing the properties

Text areas, fonts, icons and buttons are saved behind the object's own data (`extension/ObjectData.hpp`), and DarkEdif does not know
them. To keep them when somebody opens an older project:

1. Change `PROPERTIES` in `extension/menus.py`, and run it.
2. Raise `Extension::Version` in `extension/Extension.hpp` by one. Fusion then lets DarkEdif make new data for older objects.
   Without it they break. Actions, conditions, expressions and repairs don't need this.
3. `EDITDATA::MigrateMiddle` copies what DarkEdif does not know, and needs a change when other fields are added to `EDITDATA`.
   DarkEdif reserves the room for it because of a line that `ci/assemble.ps1` changes.
4. The build converts an object of the first beta with the real extension (`ci/test-upgrade.ps1`). If people already use another
   version, add an object of that one too.

An older extension can't open a project that a newer one has saved.

## Making a release

1. Describe it in `docs/release-notes.md`.
2. On GitHub, open *Actions > Build > Run workflow* and type the version: `1.0.0-beta.2` for a beta, `1.0.0` for a final
   version. GitHub builds it and makes a draft under *Releases*.
3. Try the files of the draft in Fusion. Then click *Edit* and *Publish release*.

Before the first final version, freeze the numbers of the menus (see above).

## A newer SDK

Releases are built with one fixed version of the SDK. Every Monday the newest one is built as a test, so an update can be
planned. To update:

1. Look at the last Monday build. If it failed, `ci/assemble.ps1` says which line of the SDK it no longer finds.
2. Check that `Properties::VersionFlags` in the SDK's `DarkEdif.hpp` has not changed. If it has, DarkEdif converts all
   older objects: `ci/test-upgrade.ps1` must still pass.
3. Change `SDK_VERSION` in the workflow, and the command above.
4. Open an older project in Fusion before you publish.
