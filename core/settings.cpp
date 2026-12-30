#include "settings.h"
#include "bytes.h"
#include "tags.h"
#include "unicode.h"
#include <algorithm>
#include <memory>

namespace pixeltext
{

namespace
{

constexpr std::string_view magic = "PXTX";
constexpr std::uint16_t formatVersion = 2;   // raise it only when older versions of the extension can no longer read the data

// How each type of setting is written and read
void write(ByteWriter& writer, int value) { writer.number(static_cast<std::int32_t>(value)); }
void write(ByteWriter& writer, bool value) { writer.number(static_cast<std::uint8_t>(value)); }
void write(ByteWriter& writer, const std::string& value) { writer.number(static_cast<std::uint32_t>(value.size())), writer.bytes(value); }
template <class Choice, class = std::enable_if_t<std::is_enum_v<Choice>>>
void write(ByteWriter& writer, Choice value) { writer.number(static_cast<std::uint8_t>(value)); }

void read(ByteReader& reader, int& value) { value = reader.number<std::int32_t>(); }
void read(ByteReader& reader, bool& value) { value = reader.number<std::uint8_t>() != 0; }
void read(ByteReader& reader, std::string& value) { value = std::string(reader.bytes(reader.number<std::uint32_t>())); }
template <class Choice, class = std::enable_if_t<std::is_enum_v<Choice>>>
void read(ByteReader& reader, Choice& value) { value = static_cast<Choice>(reader.number<std::uint8_t>()); }

template <class Function, class... Settings>
void forEach(Function&& function, Settings&... settings) { (function(settings), ...); }

// The settings in the order they are saved. Add new ones at the end: older data then ends before them, and they keep their
// standard values. Never remove or move one.
template <class Settings, class Function>
void forEachSetting(Settings& s, Function&& function)
{
	forEach(function, s.name, s.x, s.y, s.width, s.height, s.autoSize, s.shownAtStart, s.text,
		s.typingSpeed, s.pageScroll, s.waitingSymbol, s.symbolPosition, s.symbolX, s.symbolY, s.endPagesAtSentences,
		s.font, s.rubyFont, s.textSize, s.textColor, s.horizontal, s.vertical, s.lineSpacing, s.padding,
		s.outline, s.outlineColor, s.shadowColor, s.shadowX, s.shadowY);
}

// Version 1, from the first test builds, had two settings that are numbers now: whether the text is typed, and whether pages
// scroll, which took 12 frames.
template <class Function>
void forEachSettingOfVersion1(AreaSettings& s, Function&& function)
{
	bool typed = true, scrolls = false;
	forEach(function, s.name, s.x, s.y, s.width, s.height, s.autoSize, s.shownAtStart, s.text,
		typed, s.typingSpeed, s.endPagesAtSentences, scrolls, s.waitingSymbol,
		s.font, s.rubyFont, s.textSize, s.textColor, s.horizontal, s.vertical, s.lineSpacing, s.padding,
		s.outline, s.outlineColor, s.shadowColor, s.shadowX, s.shadowY);
	if (!typed)
		s.typingSpeed = 0;
	s.pageScroll = scrolls ? 12 : 0;
}

std::string saveArea(const AreaSettings& area)
{
	ByteWriter writer;
	forEachSetting(area, [&](const auto& setting) { write(writer, setting); });
	return writer.data;
}

AreaSettings readArea(std::string_view data, std::uint16_t version)
{
	AreaSettings area;
	ByteReader reader(data);
	const auto readNext = [&](auto& setting)
	{
		if (reader.left() > 0)
			read(reader, setting);
	};
	if (version == 1)
		forEachSettingOfVersion1(area, readNext);
	else
		forEachSetting(area, readNext);
	return withValidNumbers(std::move(area));
}

}

bool operator==(const AreaSettings& a, const AreaSettings& b) { return saveArea(a) == saveArea(b); }

AreaSettings withValidNumbers(AreaSettings s)
{
	constexpr int farthest = 1'000'000, largestArea = 30'000, longestScroll = 10'000, farthestShadow = 100, lightest = 0xFFFFFF;
	const auto keepBetween = [](int smallest, int& value, int largest) { value = std::clamp(value, smallest, largest); };
	const auto keepChoice = [](auto& choice, auto last) { choice = std::clamp(choice, decltype(last){}, last); };
	keepBetween(-farthest, s.x, farthest);
	keepBetween(-farthest, s.y, farthest);
	keepBetween(1, s.width, largestArea);
	keepBetween(1, s.height, largestArea);
	keepBetween(0, s.typingSpeed, farthest);
	keepBetween(0, s.pageScroll, longestScroll);
	keepBetween(-largestArea, s.symbolX, largestArea);
	keepBetween(-largestArea, s.symbolY, largestArea);
	keepBetween(smallestSize, s.textSize, largestSize);
	keepBetween(-largestArea, s.lineSpacing, largestArea);
	keepBetween(0, s.padding, largestArea);
	keepBetween(-farthestShadow, s.shadowX, farthestShadow);
	keepBetween(-farthestShadow, s.shadowY, farthestShadow);
	for (int* color : { &s.textColor, &s.outlineColor, &s.shadowColor })
		*color &= lightest;
	keepChoice(s.autoSize, AutoSize::Height);
	keepChoice(s.symbolPosition, SymbolPosition::AfterText);
	keepChoice(s.horizontal, Align::End);
	keepChoice(s.vertical, Align::End);
	return s;
}

void FontList::add(std::shared_ptr<const Font> font)
{
	for (auto& existing : fonts)
		if (sameName(existing->name, font->name))
		{
			existing = std::move(font);
			return;
		}
	fonts.push_back(std::move(font));
}

void FontList::remove(std::string_view name)
{
	fonts.erase(std::remove_if(fonts.begin(), fonts.end(), [&](const auto& font) { return sameName(font->name, name); }), fonts.end());
}

std::shared_ptr<const Font> FontList::find(std::string_view name) const
{
	const auto found = std::find_if(fonts.begin(), fonts.end(), [&](const auto& font) { return sameName(font->name, name); });
	return found == fonts.end() ? nullptr : *found;
}

std::string saveProject(const Project& project)
{
	ByteWriter writer;
	writer.bytes(magic);
	writer.number(formatVersion);
	writer.number(static_cast<std::uint32_t>(project.areas.size()));
	for (const AreaSettings& area : project.areas)
		write(writer, saveArea(area));
	writer.number(static_cast<std::uint32_t>(project.fonts.all().size()));
	for (const auto& font : project.fonts.all())
		write(writer, font->file());
	return writer.data;
}

std::unique_ptr<Project> readProject(std::string_view data, std::string& error)
{
	ByteReader reader(data);
	if (reader.bytes(magic.size()) != magic)
	{
		error = "The settings of this Pixel Text object are damaged";
		return nullptr;
	}
	const auto version = reader.number<std::uint16_t>();
	if (version > formatVersion)
	{
		error = "This Pixel Text object was saved by a newer version of the extension";
		return nullptr;
	}
	auto project = std::make_unique<Project>();
	project->areas.clear();
	std::string item;
	for (auto left = reader.number<std::uint32_t>(); left > 0 && reader.ok(); --left)
	{
		read(reader, item);
		if (reader.ok())
			project->areas.push_back(readArea(item, version));
	}
	for (auto left = reader.number<std::uint32_t>(); left > 0 && reader.ok(); --left)
	{
		read(reader, item);
		if (!reader.ok())
			break;
		const std::shared_ptr<const Font> font = Font::read(std::move(item), error);
		if (!font)
			return nullptr;
		project->fonts.add(font);
	}
	if (!reader.ok() || project->areas.empty())
	{
		error = "The settings of this Pixel Text object are damaged";
		return nullptr;
	}
	return project;
}

}
