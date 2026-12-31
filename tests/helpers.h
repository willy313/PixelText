// What several tests need: a simple font, and texts that show a layout, events or an image in a readable way.
#pragma once
#include "../core/area_list.h"
#include "../core/unicode.h"
#include "check.h"
#include <set>

using namespace pixeltext;

// Every letter is 10 pixels wide and 10 high, on a baseline at 8, and drawn as a block of 9 x 8
inline std::shared_ptr<const Font> blockFont(std::string_view name = "Blocks", int size = 10)
{
	std::vector<DrawnGlyph> glyphs;
	const std::vector<std::string> block(static_cast<std::size_t>(size * 8 / 10), std::string(static_cast<std::size_t>(size - 1), '#'));
	for (char32_t c = U' '; c < 0x7F; ++c)
		glyphs.push_back({ c, c == U' ' ? std::vector<std::string>{} : block, 0, size });
	for (char32_t c = 0x2010; c < 0x2030; ++c)
		glyphs.push_back({ c, block, 0, size });
	for (char32_t c = 0x3000; c < 0x9FFF; ++c)
		glyphs.push_back({ c, c == 0x3000 ? std::vector<std::string>{} : block, 0, size });
	for (char32_t c = 0xFF00; c < 0xFFF0; ++c)
		glyphs.push_back({ c, block, 0, size });
	std::string error;
	return Font::read(makeFontFile(name, size, size, size * 8 / 10, std::move(glyphs)), error);
}

inline const std::shared_ptr<const Font>& blocks()
{
	static const auto font = blockFont();
	return font;
}
inline const std::shared_ptr<const Font>& smallBlocks()
{
	static const auto font = blockFont("Small blocks", 5);
	return font;
}

// A square picture in one color, and an animated one that is red, then green
inline std::shared_ptr<const Picture> square(std::string_view name, int size, std::uint32_t color)
{
	Image image(size, size);
	std::fill(image.pixels.begin(), image.pixels.end(), 0xFF000000u | color);
	return std::make_shared<Picture>(Picture{ std::string(name), { { image, 0 } } });
}
inline std::shared_ptr<const Picture> blinking(std::string_view name, int hundredthsOfASecond)
{
	Picture picture = *square(name, 6, 0xFF0000);
	picture.frames.push_back(square("", 6, 0x00FF00)->frames.front());
	for (Picture::Frame& frame : picture.frames)
		frame.duration = hundredthsOfASecond;
	return std::make_shared<Picture>(std::move(picture));
}

// "jump" is a on xbox and space on the keyboard, "map" has a picture only on xbox. The pictures have different sizes.
inline ButtonTable twoControllers()
{
	ButtonTable table;
	Controller& xbox = table.addController("xbox");
	xbox.pictures.add(square("a", 8, 0x00FF00));
	xbox.pictures.add(square("b", 12, 0xFF0000));
	Controller& keyboard = table.addController("keyboard");
	keyboard.pictures.add(square("space", 20, 0xFFFFFF));
	keyboard.pictures.add(square("x", 10, 0xFFFFFF));
	table.addButton("jump").pictures = { { "xbox", "a" }, { "keyboard", "space" } };
	table.addButton("map").pictures = { { "xbox", "b" } };
	return table;
}

// The lines of a layout: "first line/second line|next page"
inline std::string describe(const TaggedText& text, const Layout& layout)
{
	std::string result;
	for (const Page& page : layout.pages)
	{
		if (&page != &layout.pages.front())
			result += "|";
		for (int i = page.lines.begin; i < page.lines.end; ++i)
		{
			result += i > page.lines.begin ? "/" : "";
			for (int c = layout.lines[i].characters.begin; c < layout.lines[i].characters.end; ++c)
				result += text.characters[c].picture >= 0 ? "*" : toUtf8(text.characters[c].code);
		}
	}
	return result;
}

// A text area with the block font: 10 letters wide and 3 lines high, typing one letter per frame
struct Stage
{
	explicit Stage(std::function<void(AreaSettings&)> setUp = {}) : Stage(Kit{}, setUp) {}
	Stage(const Kit& kit, const std::function<void(AreaSettings&)>& setUp) : list(project(setUp, kit)), area(*list.all().front()) {}

	static Project project(const std::function<void(AreaSettings&)>& setUp, const Kit& kit = {})
	{
		Project result;
		result.kit = kit;
		AreaSettings& settings = result.areas.front();
		settings.width = 100;
		settings.height = 30;
		settings.text.clear();
		settings.typingSpeed = 100;
		settings.outline = false;
		settings.font = "Blocks";
		if (setUp)
			setUp(settings);
		result.kit.fonts.add(blocks());
		result.kit.fonts.add(smallBlocks());
		return result;
	}

	void change(const std::function<void(AreaSettings&)>& setting)
	{
		AreaSettings changed = area.settings();
		setting(changed);
		area.change(changed);
	}
	void frames(int count)
	{
		for (int i = 0; i < count; ++i)
			list.update();
	}

	// The events since the last call: "started letter call:name waiting ended"
	std::string events()
	{
		static const char* const names[] = { "started", "letter", "call:", "waiting", "ended" };
		std::string result;
		for (const Event& event : list.takeEvents())
			result += (result.empty() ? "" : " ") + (names[static_cast<int>(event.kind)] + event.call);
		return result;
	}
	std::string warnings()
	{
		std::string result;
		for (const std::string& warning : list.takeWarnings())
			result += (result.empty() ? "" : "; ") + warning;
		return result;
	}
	// The letters that can be seen on the page
	std::string shown() const
	{
		std::string result;
		const Playback& state = area.state();
		for (int i = state.page().characters.begin; i < state.shown(); ++i)
			if (state.layout().placed[i])
				result += toUtf8(state.text().characters[i].code);
		return result;
	}
	std::string lines() const { return describe(area.state().text(), area.state().layout()); }
	std::string box() const
	{
		const Rect r = area.area();
		return std::to_string(r.left) + "," + std::to_string(r.top) + " " + std::to_string(r.width()) + "x" + std::to_string(r.height());
	}
	Image draw() const
	{
		const Rect r = area.drawnArea();
		Image image(r.width(), r.height());
		area.draw(image, r.left, r.top);
		return image;
	}

	AreaList list;
	TextArea& area;
};
