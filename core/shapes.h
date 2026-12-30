// The shapes of letters at a text size, as they are drawn on the screen (docs/spec.md, 5).
#pragma once
#include "font.h"
#include <map>

namespace pixeltext
{

// How much of each screen pixel a letter covers, 0 to 255
struct Shape
{
	int left = 0, top = 0;     // from the pen position on the baseline
	int width = 0, height = 0;
	std::vector<std::uint8_t> cover;
};

// Makes shapes and keeps them. A text area has its own, so shapes never outlive their font.
class ShapeCache
{
public:
	const Shape& get(const Font& font, char32_t character, int size, bool outline);
	void clear() { shapes.clear(); }

private:
	struct Key
	{
		const Font* font;
		char32_t character;
		int size;
		bool outline;
		auto operator<=>(const Key&) const = default;
	};
	std::map<Key, Shape> shapes;
};

}
