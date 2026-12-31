#include "saved_data.h"
#include "bytes.h"

namespace pixeltext
{

namespace
{

constexpr std::string_view projectStart = "PXTX", kitStart = "PXTK";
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

// ---- Lists: the number of items, then the length and the data of each ----

template <class Items, class Save>
void writeList(ByteWriter& writer, const Items& items, Save&& save)
{
	writer.number(static_cast<std::uint32_t>(items.size()));
	for (const auto& item : items)
		write(writer, save(item));
}

// `use` gets the data of each item, and is false when it is damaged
template <class Use>
bool readList(ByteReader& reader, Use&& use)
{
	std::string item;
	for (auto left = reader.number<std::uint32_t>(); left > 0 && reader.ok(); --left)
	{
		read(reader, item);
		if (reader.ok() && !use(std::move(item)))
			return false;
	}
	return reader.ok();
}

// ---- Pictures and buttons ----

std::string savePicture(const std::shared_ptr<const Picture>& picture)
{
	ByteWriter writer;
	write(writer, picture->name);
	write(writer, picture->width());
	write(writer, picture->height());
	for (const Picture::Frame& frame : picture->frames)
	{
		write(writer, frame.duration);
		for (std::uint32_t pixel : frame.image.pixels)
			writer.number(pixel);
	}
	return writer.data;
}

bool readPicture(std::string_view data, PictureList& pictures)
{
	Picture picture;
	int width = 0, height = 0;
	ByteReader reader(data);
	read(reader, picture.name);
	read(reader, width);
	read(reader, height);
	constexpr int pixelSize = 4;
	if (width <= 0 || height <= 0 || width > static_cast<std::int64_t>(reader.left()) / height / pixelSize)
		return false;
	while (reader.left() > 0)
	{
		Picture::Frame& frame = picture.frames.emplace_back();
		read(reader, frame.duration);
		if (reader.left() / pixelSize < static_cast<std::size_t>(width) * height || frame.duration < 0)
			return false;
		frame.image = Image(width, height);
		for (std::uint32_t& pixel : frame.image.pixels)
			pixel = reader.number<std::uint32_t>();
	}
	if (!reader.ok() || !findProblem(width, height, picture.frames.size()).empty())
		return false;
	pictures.add(std::make_shared<Picture>(std::move(picture)));
	return true;
}

std::string saveController(const Controller& controller)
{
	ByteWriter writer;
	write(writer, controller.name);
	writeList(writer, controller.pictures.all(), savePicture);
	return writer.data;
}

bool readController(std::string_view data, ButtonTable& table)
{
	std::string name;
	ByteReader reader(data);
	read(reader, name);
	Controller& controller = table.addController(name);
	return readList(reader, [&](std::string item) { return readPicture(item, controller.pictures); });
}

std::string saveButton(const Button& button)
{
	ByteWriter writer;
	write(writer, button.name);
	for (const auto& [controller, picture] : button.pictures)
	{
		write(writer, controller);
		write(writer, picture);
	}
	return writer.data;
}

bool readButton(std::string_view data, ButtonTable& table)
{
	std::string name, controller, picture;
	ByteReader reader(data);
	read(reader, name);
	Button& button = table.addButton(name);
	while (reader.left() > 0)
	{
		read(reader, controller);
		read(reader, picture);
		button.pictures[controller] = picture;
	}
	return reader.ok();
}

// ---- Fonts, icons and buttons ----

void writeKit(ByteWriter& writer, const Kit& kit)
{
	writeList(writer, kit.fonts.all(), [](const auto& font) { return font->file(); });
	writeList(writer, kit.icons.all(), savePicture);
	writeList(writer, kit.buttons.controllers, saveController);
	writeList(writer, kit.buttons.buttons, saveButton);
	write(writer, kit.buttons.controller);
}

bool readKit(ByteReader& reader, Kit& kit, std::string& error)
{
	const bool fontsAreRead = readList(reader, [&](std::string item)
	{
		const std::shared_ptr<const Font> font = Font::read(std::move(item), error);
		if (font)
			kit.fonts.add(font);
		return font != nullptr;
	});
	if (!fontsAreRead)
		return false;
	if (reader.left() == 0)
		return true;            // from a version that had no icons and buttons yet
	const bool listsAreRead = readList(reader, [&](std::string item) { return readPicture(item, kit.icons); })
		&& readList(reader, [&](std::string item) { return readController(item, kit.buttons); })
		&& readList(reader, [&](std::string item) { return readButton(item, kit.buttons); });
	read(reader, kit.buttons.controller);
	return listsAreRead && reader.ok();
}

}

bool operator==(const AreaSettings& a, const AreaSettings& b) { return saveArea(a) == saveArea(b); }

std::string saveProject(const Project& project)
{
	ByteWriter writer;
	writer.bytes(projectStart);
	writer.number(formatVersion);
	writeList(writer, project.areas, saveArea);
	writeKit(writer, project.kit);
	return writer.data;
}

std::unique_ptr<Project> readProject(std::string_view data, std::string& error)
{
	error = "The settings of this Pixel Text object are damaged";
	ByteReader reader(data);
	if (reader.bytes(projectStart.size()) != projectStart)
		return nullptr;
	const auto version = reader.number<std::uint16_t>();
	if (version > formatVersion)
	{
		error = "This Pixel Text object was saved by a newer version of the extension";
		return nullptr;
	}
	auto project = std::make_unique<Project>();
	project->areas.clear();
	const auto addArea = [&](const std::string& item) { return project->areas.push_back(readArea(item, version)), true; };
	if (!readList(reader, addArea) || !readKit(reader, project->kit, error) || project->areas.empty())
		return nullptr;
	error.clear();
	return project;
}

std::string saveKit(const Kit& kit)
{
	ByteWriter writer;
	writer.bytes(kitStart);
	writer.number(formatVersion);
	writeKit(writer, kit);
	return writer.data;
}

std::unique_ptr<Kit> readKit(std::string_view data, std::string& error)
{
	ByteReader reader(data);
	if (reader.bytes(kitStart.size()) != kitStart)
	{
		error = "This is not a .pixelkit file. Make one with Export.";
		return nullptr;
	}
	if (reader.number<std::uint16_t>() > formatVersion)
	{
		error = "This file was made by a newer version of Pixel Text.";
		return nullptr;
	}
	error = "This .pixelkit file is damaged. Export it again.";
	auto kit = std::make_unique<Kit>();
	if (!readKit(reader, *kit, error))
		return nullptr;
	error.clear();
	return kit;
}

}
