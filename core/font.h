// A pixel font: the .pixelfont file that the font tool exports (docs/font-format.md).
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace pixeltext
{

struct Glyph
{
	int width = 0, height = 0;        // the ink, in font pixels; 0 = nothing to draw, such as a space
	int offsetX = 0, offsetY = 0;     // from the pen position at the top of the line to the ink
	int advance = 0;                  // how far the pen moves
	std::size_t bitmap = 0;           // where its pixels start in the file
	bool missing = false;             // not in the font: a hollow box is drawn
};

class Font
{
public:
	// Null when the file is damaged; `error` then says why.
	static std::shared_ptr<const Font> read(std::string file, std::string& error);

	// The small font that is always there: basic Latin letters. Used by text areas without a font.
	static const std::shared_ptr<const Font>& builtIn();

	std::string name, copyright, license;
	int size = 0;                     // the pixel size the font was drawn at
	int lineHeight = 0;
	int ascent = 0;                   // from the top of the line to the baseline
	int glyphCount = 0;
	int overhang = 0;                 // how far ink sticks out of the line or over the next letter, at most
	int reach = 0;                    // how far ink is from the pen position, at most

	Glyph glyph(char32_t character) const;
	bool pixel(const Glyph& glyph, int x, int y) const;
	const std::string& file() const { return bytes; }

private:
	std::string bytes;                // the font stays as it is in the file: 1 bit per pixel
	std::size_t glyphTable = 0, bitmaps = 0;
};

// Writes a .pixelfont file from drawn letters: rows of text in which '#' is ink. `top` is the row of the line the first row is on.
struct DrawnGlyph
{
	char32_t character;
	std::vector<std::string> rows;
	int top;
	int advance;
};
std::string makeFontFile(std::string_view name, int size, int lineHeight, int ascent, std::vector<DrawnGlyph> glyphs);

}
