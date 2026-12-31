// Draws lines of letters into an image: first all shadows, then all outlines, then all letters and pictures.
#pragma once
#include "image.h"
#include "settings.h"
#include "shapes.h"
#include "layout.h"

namespace pixeltext
{

class Painter
{
public:
	Painter(Image& image, const AreaSettings& settings, const Font& font, const Font* rubyFont, ShapeCache& shapes, std::uint32_t frame, int time)
		: image(image), settings(settings), font(font), rubyFont(rubyFont), shapes(shapes), frame(frame), time(time) {}

	Rect clip;      // nothing is drawn outside of it

	// Adds the letters of a line that stand before the character `shown`. x is the left end of the line, y the top of its page.
	void add(const TaggedText& text, const Layout& layout, const Line& line, int x, int y, int shown);
	void paint();   // draws what was added

private:
	struct Letter
	{
		const Font* font;
		char32_t code;
		const Picture* picture;   // drawn instead of the letter; null: none
		int size;
		int x, y;               // the pen position on the baseline
		std::uint32_t color;
	};
	void add(const TaggedText& text, const Font& font, const std::vector<PlacedLetter>& letters, Range range, int farthest, int x, int y, int shown);
	void draw(const Shape& shape, int x, int y, std::uint32_t color);
	void drawPicture(const Letter& letter);

	Image& image;
	const AreaSettings& settings;
	const Font& font;
	const Font* rubyFont;
	ShapeCache& shapes;
	const std::uint32_t frame;      // for moving letters
	const int time;                 // for animated pictures
	std::vector<Letter> added;
};

}
