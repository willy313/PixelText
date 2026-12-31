// The shapes of letters at a text size, as they are drawn on the screen (docs/spec.md, 5).
#pragma once
#include "font.h"
#include "image.h"
#include <map>
#include <tuple>

namespace pixeltext
{

// How much of each screen pixel a letter covers, 0 to 255
struct Shape
{
	int left = 0, top = 0;     // from the pen position on the baseline
	int width = 0, height = 0;
	std::vector<std::uint8_t> cover;
};

// The color of a screen pixel, counted from the pen position, of a picture that is drawn at a text size. The top of the
// picture is given in hundredths of a pixel, also from the pen position.
std::uint32_t pictureColor(const Image& picture, int top, int size, int x, int y);

// Makes shapes and keeps them. A text area has its own, so shapes never outlive their font.
class ShapeCache
{
public:
	const Shape& get(const Font& font, char32_t character, int size, bool outline);
	void clear() { shapes.clear(); }

private:
	using Key = std::tuple<const Font*, char32_t, int, bool>;   // the arguments of get()
	std::map<Key, Shape> shapes;
};

}
