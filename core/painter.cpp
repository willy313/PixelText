#include "painter.h"
#include "effects.h"

namespace pixeltext
{

namespace
{

// Letters this far outside of the image cannot be seen in it, whatever their size and effects
int farthestInk(const Font& font, const Layout& layout)
{
	return 200 + std::max(font.reach, layout.pictures.empty() ? 0 : largestPicture) * largestSize / 100;
}

}

void Painter::add(const TaggedText& text, const Layout& layout, const Line& line, int x, int y, int shown)
{
	const int farthest = farthestInk(font, layout);
	if (y + line.top > clip.bottom + farthest || y + line.top + line.height < clip.top - farthest)
		return;
	add(text, font, layout.letters, line.letters, farthest, x, y, shown);
	if (rubyFont)
		add(text, *rubyFont, layout.rubyLetters, line.rubyLetters, farthestInk(*rubyFont, layout), x, y, shown);
}

void Painter::add(const TaggedText& text, const Font& letterFont, const std::vector<PlacedLetter>& letters, Range range, int farthest, int x, int y, int shown)
{
	// Letters stand from left to right, so in a very long line the ones before the image are skipped quickly
	const auto end = letters.begin() + range.end;
	auto letter = std::partition_point(letters.begin() + range.begin, end, [&](const PlacedLetter& l) { return x + l.x < clip.left - farthest; });
	for (; letter != end && letter->character < shown && x + letter->x < clip.right + farthest; ++letter)
	{
		const Style& style = text.styles[text.characters[letter->character].style];
		const Point offset = effectOffset(style, frame, static_cast<std::uint32_t>(letter->character));
		const int color = style.color >= 0 ? style.color : settings.textColor;
		added.push_back({ &letterFont, letter->code, letter->picture, letter->size, x + letter->x + offset.x, y + letter->baseline + offset.y, static_cast<std::uint32_t>(color) });
	}
}

void Painter::paint()
{
	const auto scaled = [](int fontPixels, int size) { return floorDivide(fontPixels * size + 50, 100); };
	const auto outlineColor = static_cast<std::uint32_t>(settings.outlineColor), shadowColor = static_cast<std::uint32_t>(settings.shadowColor);
	if (settings.shadowX != 0 || settings.shadowY != 0)
		for (const Letter& l : added)
			if (!l.picture)
				draw(shapes.get(*l.font, l.code, l.size, settings.outline), l.x + scaled(settings.shadowX, l.size), l.y + scaled(settings.shadowY, l.size), shadowColor);
	if (settings.outline)
		for (const Letter& l : added)
			if (!l.picture)
				draw(shapes.get(*l.font, l.code, l.size, true), l.x, l.y, outlineColor);
	for (const Letter& l : added)
		if (l.picture)
			drawPicture(l);
		else
			draw(shapes.get(*l.font, l.code, l.size, false), l.x, l.y, l.color);
	added.clear();
}

void Painter::draw(const Shape& shape, int penX, int penY, std::uint32_t color)
{
	const int left = penX + shape.left, top = penY + shape.top;
	const Rect visible = common(clip, { left, top, left + shape.width, top + shape.height });
	for (int y = visible.top; y < visible.bottom; ++y)
	{
		const std::uint8_t* cover = shape.cover.data() + static_cast<std::size_t>(y - top) * shape.width - left;
		for (int x = visible.left; x < visible.right; ++x)
			if (cover[x] > 0)
				image.blend(x, y, color, cover[x]);
	}
}

// Pictures keep their own colors, without an outline and a shadow
void Painter::drawPicture(const Letter& letter)
{
	const Image& picture = letter.picture->frames[letter.picture->frameAt(time)].image;
	const Glyph glyph = asGlyph(*letter.picture, *letter.font);
	const int top = (glyph.offsetY - letter.font->ascent) * letter.size;
	const Rect visible = common(clip, moved({ 0, floorDivide(top, 100), ceilDivide(picture.width * letter.size, 100),
		ceilDivide(top + picture.height * letter.size, 100) }, letter.x, letter.y));
	for (int y = visible.top; y < visible.bottom; ++y)
		for (int x = visible.left; x < visible.right; ++x)
			image.at(x, y) = over(image.at(x, y), pictureColor(picture, top, letter.size, x - letter.x, y - letter.y));
}

}
