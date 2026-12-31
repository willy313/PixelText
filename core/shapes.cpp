#include "shapes.h"

namespace pixeltext
{

namespace
{

// Lengths are measured in units: a screen pixel is 100 units wide and a font pixel `size` units, so nothing has to be rounded.
constexpr int pixelUnits = 100;

bool nextToInk(const Font& font, const Glyph& glyph, int x, int y)
{
	for (int dy = -1; dy <= 1; ++dy)
		for (int dx = -1; dx <= 1; ++dx)
			if (font.pixel(glyph, x + dx, y + dy))
				return true;
	return false;
}

int overlap(int begin, int end, int pixel) { return std::min(end, (pixel + 1) * pixelUnits) - std::max(begin, pixel * pixelUnits); }

Shape makeShape(const Font& font, char32_t character, int size, bool outline)
{
	const Glyph glyph = font.glyph(character);
	if (glyph.width == 0)
		return {};
	const int border = outline ? 1 : 0;
	const int left = (glyph.offsetX - border) * size, top = (glyph.offsetY - font.ascent - border) * size;
	const int columns = glyph.width + 2 * border, rows = glyph.height + 2 * border;

	Shape shape;
	shape.left = floorDivide(left, pixelUnits);
	shape.top = floorDivide(top, pixelUnits);
	shape.width = ceilDivide(left + columns * size, pixelUnits) - shape.left;
	shape.height = ceilDivide(top + rows * size, pixelUnits) - shape.top;

	std::vector<int> area(static_cast<std::size_t>(shape.width) * shape.height);
	for (int row = 0; row < rows; ++row)
		for (int column = 0; column < columns; ++column)
		{
			if (outline ? !nextToInk(font, glyph, column - 1, row - 1) : !font.pixel(glyph, column, row))
				continue;
			const int x0 = left + column * size, y0 = top + row * size;
			for (int y = floorDivide(y0, pixelUnits); y * pixelUnits < y0 + size; ++y)
				for (int x = floorDivide(x0, pixelUnits); x * pixelUnits < x0 + size; ++x)
					area[static_cast<std::size_t>(y - shape.top) * shape.width + (x - shape.left)] += overlap(x0, x0 + size, x) * overlap(y0, y0 + size, y);
		}
	constexpr int fullArea = pixelUnits * pixelUnits;
	shape.cover.reserve(area.size());
	for (int covered : area)
		shape.cover.push_back(static_cast<std::uint8_t>((covered * 255 + fullArea / 2) / fullArea));
	return shape;
}

}

// The average of the font pixels that the screen pixel shows, each as far as it is inside
std::uint32_t pictureColor(const Image& picture, int top, int size, int x, int y)
{
	const int pixelTop = y * pixelUnits - top, pixelLeft = x * pixelUnits;
	const int firstRow = std::max(0, floorDivide(pixelTop, size)), firstColumn = std::max(0, floorDivide(pixelLeft, size));
	std::uint32_t sums[4] = {};
	for (int row = firstRow; row < picture.height && row * size < pixelTop + pixelUnits; ++row)
		for (int column = firstColumn; column < picture.width && column * size < pixelLeft + pixelUnits; ++column)
		{
			const int covered = overlap(column * size, column * size + size, x) * overlap(top + row * size, top + row * size + size, y);
			for (int channel = 0; channel < 4; ++channel)
				sums[channel] += (picture.at(column, row) >> (8 * channel) & 255) * static_cast<std::uint32_t>(covered);
		}
	constexpr std::uint32_t fullArea = pixelUnits * pixelUnits;
	std::uint32_t color = 0;
	for (int channel = 0; channel < 4; ++channel)
		color |= (sums[channel] + fullArea / 2) / fullArea << (8 * channel);
	return color;
}

const Shape& ShapeCache::get(const Font& font, char32_t character, int size, bool outline)
{
	constexpr std::size_t mostShapes = 4096;
	const Key key{ &font, character, size, outline };
	if (const auto found = shapes.find(key); found != shapes.end())
		return found->second;
	if (shapes.size() >= mostShapes)
		shapes.clear();
	return shapes.emplace(key, makeShape(font, character, size, outline)).first->second;
}

}
