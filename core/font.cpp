#include "font.h"
#include "bytes.h"
#include "unicode.h"
#include <algorithm>
#include <cstdlib>

namespace pixeltext
{

namespace
{

constexpr std::string_view magic = "PXF1";
constexpr std::size_t glyphRecordSize = 18;
constexpr int largestLetter = 256;   // pixels; far more than any pixel font needs

struct GlyphRecord
{
	std::uint32_t character, bitmapOffset;
	Glyph glyph;
};

GlyphRecord readRecord(std::string_view table, std::size_t index)
{
	ByteReader reader(table.substr(index * glyphRecordSize, glyphRecordSize));
	GlyphRecord record;
	record.character = reader.number<std::uint32_t>();
	record.bitmapOffset = reader.number<std::uint32_t>();
	record.glyph.width = reader.number<std::uint16_t>();
	record.glyph.height = reader.number<std::uint16_t>();
	record.glyph.offsetX = reader.number<std::int16_t>();
	record.glyph.offsetY = reader.number<std::int16_t>();
	record.glyph.advance = reader.number<std::uint16_t>();
	return record;
}

// Only the first field of the record, because letters are looked up very often
char32_t characterOf(std::string_view table, std::size_t index)
{
	const auto* bytes = reinterpret_cast<const unsigned char*>(table.data()) + index * glyphRecordSize;
	return static_cast<char32_t>(bytes[0] | bytes[1] << 8 | bytes[2] << 16 | static_cast<std::uint32_t>(bytes[3]) << 24);
}

bool hasSaneSize(const Glyph& g)
{
	return std::max({ g.width, g.height, g.advance, std::abs(g.offsetX), std::abs(g.offsetY) }) <= largestLetter;
}

std::size_t bitmapSize(const Glyph& glyph) { return static_cast<std::size_t>((glyph.width + 7) / 8) * glyph.height; }

}

std::shared_ptr<const Font> Font::read(std::string file, std::string& error)
{
	auto font = std::make_shared<Font>();
	font->bytes = std::move(file);
	ByteReader reader(font->bytes);

	if (reader.bytes(magic.size()) != magic)
	{
		error = "This is not a .pixelfont file. Make one with the font tool.";
		return nullptr;
	}
	font->size = reader.number<std::uint16_t>();
	font->lineHeight = reader.number<std::int16_t>();
	font->ascent = reader.number<std::int16_t>();
	const std::size_t count = reader.number<std::uint32_t>();
	const std::size_t bitmapBytes = reader.number<std::uint32_t>();
	for (std::string* text : { &font->name, &font->copyright, &font->license })
		*text = std::string(reader.bytes(reader.number<std::uint16_t>()));

	font->glyphTable = reader.at();
	font->bitmaps = font->glyphTable + count * glyphRecordSize;
	const bool complete = reader.ok() && count <= reader.left() / glyphRecordSize && reader.left() == count * glyphRecordSize + bitmapBytes;
	bool valid = complete && font->size > 0 && font->size <= largestLetter && font->lineHeight > 0 && font->lineHeight <= largestLetter
		&& std::abs(font->ascent) <= largestLetter;
	const std::string_view table = std::string_view(font->bytes).substr(std::min(font->glyphTable, font->bytes.size()));
	for (std::size_t i = 0; valid && i < count; ++i)
	{
		const GlyphRecord record = readRecord(table, i);
		const Glyph& glyph = record.glyph;
		valid = hasSaneSize(glyph) && record.bitmapOffset <= bitmapBytes && bitmapSize(glyph) <= bitmapBytes - record.bitmapOffset
			&& (i == 0 || characterOf(table, i - 1) < record.character);
		const int right = glyph.offsetX + glyph.width, bottom = glyph.offsetY + glyph.height;
		if (glyph.width > 0)
		{
			font->overhang = std::max({ font->overhang, -glyph.offsetX, -glyph.offsetY, right - glyph.advance, bottom - font->lineHeight });
			font->reach = std::max({ font->reach, -glyph.offsetX, right });
		}
	}
	if (!valid)
	{
		error = "This .pixelfont file is damaged. Export it again with the font tool.";
		return nullptr;
	}
	font->reach = std::max(font->reach, font->size);   // for the box that stands for a missing letter
	font->glyphCount = static_cast<int>(count);
	return font;
}

Glyph Font::glyph(char32_t character) const
{
	if (character == noBreakSpace)
		character = U' ';
	const std::string_view table = std::string_view(bytes).substr(glyphTable);
	std::size_t first = 0, last = static_cast<std::size_t>(glyphCount);
	while (first < last)
	{
		const std::size_t middle = (first + last) / 2;
		if (characterOf(table, middle) < character)
			first = middle + 1;
		else
			last = middle;
	}
	if (first < static_cast<std::size_t>(glyphCount) && characterOf(table, first) == character)
	{
		GlyphRecord record = readRecord(table, first);
		record.glyph.bitmap = bitmaps + record.bitmapOffset;
		return record.glyph;
	}
	Glyph box;
	box.width = std::max(3, size / 2);
	box.height = std::max(3, size * 2 / 3);
	box.offsetY = std::max(0, ascent - box.height);
	box.advance = box.width + 1;
	box.missing = true;
	return box;
}

bool Font::pixel(const Glyph& glyph, int x, int y) const
{
	if (x < 0 || y < 0 || x >= glyph.width || y >= glyph.height)
		return false;
	if (glyph.missing)
		return x == 0 || y == 0 || x == glyph.width - 1 || y == glyph.height - 1;
	const auto byte = static_cast<unsigned char>(bytes[glyph.bitmap + static_cast<std::size_t>(y) * ((glyph.width + 7) / 8) + x / 8]);
	return (byte >> (7 - x % 8)) & 1;
}

std::string makeFontFile(std::string_view name, int size, int lineHeight, int ascent, std::vector<DrawnGlyph> glyphs)
{
	std::sort(glyphs.begin(), glyphs.end(), [](const DrawnGlyph& a, const DrawnGlyph& b) { return a.character < b.character; });
	ByteWriter table, bitmaps;
	for (const DrawnGlyph& glyph : glyphs)
	{
		const std::size_t width = glyph.rows.empty() ? 0 : glyph.rows.front().size();
		table.number(static_cast<std::uint32_t>(glyph.character));
		table.number(static_cast<std::uint32_t>(bitmaps.data.size()));
		table.number(static_cast<std::uint16_t>(width));
		table.number(static_cast<std::uint16_t>(glyph.rows.size()));
		table.number(static_cast<std::int16_t>(0));
		table.number(static_cast<std::int16_t>(glyph.top));
		table.number(static_cast<std::uint16_t>(glyph.advance));
		for (const std::string& row : glyph.rows)
			for (std::size_t x = 0; x < width; x += 8)
			{
				unsigned char byte = 0;
				for (std::size_t bit = 0; bit < 8 && x + bit < width; ++bit)
					if (row[x + bit] == '#')
						byte |= static_cast<unsigned char>(0x80 >> bit);
				bitmaps.number(byte);
			}
	}
	ByteWriter file;
	file.bytes(magic);
	file.number(static_cast<std::uint16_t>(size));
	file.number(static_cast<std::int16_t>(lineHeight));
	file.number(static_cast<std::int16_t>(ascent));
	file.number(static_cast<std::uint32_t>(glyphs.size()));
	file.number(static_cast<std::uint32_t>(bitmaps.data.size()));
	file.number(static_cast<std::uint16_t>(name.size()));
	file.bytes(name);
	file.number(static_cast<std::uint16_t>(0));   // no copyright
	file.number(static_cast<std::uint16_t>(0));   // no license
	file.bytes(table.data);
	file.bytes(bitmaps.data);
	return file.data;
}

}
