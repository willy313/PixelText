# The `.pixelfont` file

The font tool writes this file and the extension reads it. All numbers are little-endian, with no padding between fields.

| Part | Fields |
| --- | --- |
| Header | the letters `PXF1`; u16 pixel size; i16 line height; i16 ascent; u32 number of letters; u32 number of bitmap bytes |
| Texts | font name, copyright, license. Each is a u16 length in bytes, then the text in UTF-8 |
| Letters, sorted by code point | u32 code point; u32 where its bitmap starts; u16 width, height; i16 offset x, offset y; u16 advance |
| Bitmaps | 1 bit per pixel, row by row from the top. Each row starts on a new byte. The highest bit is the leftmost pixel |

- Lengths are in font pixels.
- The ascent is the distance from the top of the line down to the baseline.
- The offsets go from the pen position at the top of the line to the ink of the letter. They can be negative.
- The advance is how far the pen moves for the next letter.
- A letter without ink, such as a space, has width and height 0.
- No letter, offset or advance is larger than 256.

The extension checks all of this when it reads a file, and refuses a damaged one with a message.
