#include "../core/saved_data.h"
#include "helpers.h"

static Project exampleProject()
{
	Project project;
	AreaSettings dialog;
	dialog.name = "dialog";
	dialog.x = -5, dialog.y = 7, dialog.width = 300, dialog.height = 80;
	dialog.autoSize = AutoSize::Height;
	dialog.shownAtStart = false;
	dialog.text = "漢字\nand [size=2]more";
	dialog.typingSpeed = 150;
	dialog.pageScroll = 12;
	dialog.waitingSymbol = "▼";
	dialog.symbolPosition = SymbolPosition::AfterText;
	dialog.symbolX = -3, dialog.symbolY = 4;
	dialog.endPagesAtSentences = false;
	dialog.font = "Blocks", dialog.rubyFont = "Small blocks";
	dialog.textSize = 250, dialog.textColor = 0x123456;
	dialog.horizontal = Align::Middle, dialog.vertical = Align::End;
	dialog.lineSpacing = -2, dialog.padding = 9;
	dialog.outline = true, dialog.outlineColor = 0xABCDEF;
	dialog.shadowColor = 0x010203, dialog.shadowX = -1, dialog.shadowY = 2;
	project.areas.push_back(dialog);
	project.kit.fonts.add(blocks());
	project.kit.fonts.add(smallBlocks());
	project.kit.icons.add(square("coin", 5, 0xFFD040));
	project.kit.icons.add(blinking("gem", 20));
	project.kit.buttons = twoControllers();
	project.kit.buttons.controller = "keyboard";
	return project;
}

TEST("Everything that is saved can be read back")
{
	const Project project = exampleProject();
	std::string error;
	const auto copy = readProject(saveProject(project), error);
	CHECK(copy != nullptr);
	CHECK(copy->areas == project.areas);
	CHECK_EQUAL(copy->kit.fonts.all().size(), 2u);
	CHECK(copy->kit.fonts.find("blocks") && copy->kit.fonts.find("blocks")->file() == blocks()->file());
}

TEST("The saved format of version 2 stays readable")
{
	// The settings of a text area as version 2 saves them. Never change this text: projects of users look like this.
	const std::string_view saved(
		"PXTX\x02\x00" "\x01\x00\x00\x00" "\x60\x00\x00\x00"
		"\x04\x00\x00\x00main" "\x00\x00\x00\x00" "\x00\x00\x00\x00" "\xC8\x00\x00\x00" "\x3C\x00\x00\x00" "\x00" "\x01"
		"\x01\x00\x00\x00" "A" "\xC8\x00\x00\x00" "\x07\x00\x00\x00"
		"\x00\x00\x00\x00" "\x02" "\x00\x00\x00\x00" "\x00\x00\x00\x00" "\x01"
		"\x00\x00\x00\x00" "\x00\x00\x00\x00" "\x64\x00\x00\x00" "\xFF\xFF\xFF\x00" "\x00" "\x00" "\x00\x00\x00\x00" "\x00\x00\x00\x00"
		"\x01" "\x00\x00\x00\x00" "\x00\x00\x00\x00" "\x00\x00\x00\x00" "\x00\x00\x00\x00"
		"\x00\x00\x00\x00", 114);
	Project expected;
	expected.areas[0].text = "A";
	expected.areas[0].pageScroll = 7;
	const std::string noIconsAndButtons(16, '\0');    // three empty lists, and no controller at the start
	CHECK(saveProject(expected) == std::string(saved) + noIconsAndButtons);
	std::string error;
	for (const std::string& data : { std::string(saved), saveProject(expected) })   // the first versions ended after the fonts
	{
		const auto project = readProject(data, error);
		CHECK(project && project->areas == expected.areas && project->kit.icons.all().empty());
	}
}

TEST("Objects from the first test builds can still be read")
{
	std::string saved(
		"PXTX\x01\x00" "\x01\x00\x00\x00" "\x54\x00\x00\x00"
		"\x04\x00\x00\x00main" "\x00\x00\x00\x00" "\x00\x00\x00\x00" "\xC8\x00\x00\x00" "\x3C\x00\x00\x00" "\x00" "\x01"
		"\x00\x00\x00\x00" "\x01" "\xC8\x00\x00\x00" "\x01" "\x00" "\x00\x00\x00\x00"
		"\x00\x00\x00\x00" "\x00\x00\x00\x00" "\x64\x00\x00\x00" "\xFF\xFF\xFF\x00" "\x00" "\x00" "\x00\x00\x00\x00" "\x00\x00\x00\x00"
		"\x00" "\x00\x00\x00\x00" "\x00\x00\x00\x00" "\x00\x00\x00\x00" "\x00\x00\x00\x00"
		"\x00\x00\x00\x00", 102);
	std::string error;
	auto project = readProject(saved, error);
	AreaSettings expected;
	expected.text.clear(), expected.outline = false;  // the standard then
	CHECK(project && project->areas.front() == expected);

	saved[44] = 0, saved[50] = 1;                     // all at once, and pages scroll
	project = readProject(saved, error);
	expected.typingSpeed = 0, expected.pageScroll = 12;
	CHECK(project && project->areas.front() == expected);
}

TEST("Data from a version with fewer or more settings can be read")
{
	std::string data = saveProject(Project{});
	std::string shorter = data;                       // without the shadow offsets, the last two settings
	shorter.erase(shorter.size() - 28, 8);
	shorter[10] = static_cast<char>(shorter[10] - 8);
	std::string longer = data;                        // with one setting that this version does not know
	longer.insert(longer.size() - 20, "\x07\x00\x00\x00", 4);
	longer[10] = static_cast<char>(longer[10] + 4);
	std::string error;
	for (const std::string& other : { shorter, longer })
	{
		const auto project = readProject(other, error);
		CHECK(project && project->areas == Project{}.areas);
	}
}

TEST("Icons and buttons are saved, in the object and in a file")
{
	const Kit kit = exampleProject().kit;
	std::string error;
	const auto project = readProject(saveProject(exampleProject()), error);
	const auto file = readKit(saveKit(kit), error);
	CHECK(project && file);
	for (const Kit& copy : { project->kit, *file })
	{
		CHECK(copy.fonts.find("Blocks") && copy.icons.find("coin")->frames[0].image.pixels == kit.icons.find("coin")->frames[0].image.pixels);
		CHECK_EQUAL(copy.icons.find("gem")->frames.size(), 2u);
		CHECK_EQUAL(copy.icons.find("gem")->frames[1].duration, 20);
		CHECK_EQUAL(copy.buttons.controller, "keyboard");
		CHECK_EQUAL(copy.picture({ PictureTag::Button, "jump" })->name, "space");
		CHECK(!copy.picture({ PictureTag::Button, "map" }));
	}
	CHECK(!readKit(saveProject(Project{}), error));
	CHECK_EQUAL(error, "This is not a .pixelkit file. Make one with Export.");
	const std::string data = saveKit(kit);
	for (std::size_t size = data.size() - 200; size < data.size(); ++size)
		CHECK(!readKit(std::string_view(data).substr(0, size), error));
	CHECK_EQUAL(error, "This .pixelkit file is damaged. Export it again.");
	for (std::size_t i = data.size() - 400; i < data.size(); ++i)      // must not crash, whatever it reads
	{
		std::string damaged = data;
		damaged[i] = static_cast<char>(damaged[i] ^ 0x81);
		(void)readKit(damaged, error);
	}
}

TEST("Damaged data is refused, wherever it is damaged")
{
	const std::string data = saveProject(exampleProject());
	std::string error;
	CHECK(!readProject("", error));
	CHECK(!readProject(std::string_view("PXTX\xFF\x00", 6), error));
	CHECK(error.find("newer version") != std::string::npos);
	for (std::size_t size = 0; size < data.size(); size = size < 600 ? size + 1 : size + 997)
		CHECK(!readProject(std::string_view(data).substr(0, size), error));
	for (std::size_t i = 0; i < 600; ++i)             // must not crash, whatever it reads
	{
		std::string damaged = data;
		damaged[i] = static_cast<char>(damaged[i] ^ 0x81);
		(void)readProject(damaged, error);
	}
}

TEST("A damaged font file is refused")
{
	const std::string& file = Font::builtIn()->file();
	std::string error;
	CHECK(!Font::read("GIF89a", error));
	CHECK_EQUAL(error, "This is not a .pixelfont file. Make one with the font tool.");
	for (std::size_t size = 4; size < file.size(); ++size)
		CHECK(!Font::read(file.substr(0, size), error));
	CHECK_EQUAL(error, "This .pixelfont file is damaged. Export it again with the font tool.");
	for (std::size_t i = 0; i < file.size(); ++i)     // must not crash, whatever it reads
	{
		std::string damaged = file;
		damaged[i] = static_cast<char>(damaged[i] ^ 0x81);
		if (const auto font = Font::read(damaged, error))
			for (char32_t c = 0; c < 128; ++c)
			{
				const Glyph glyph = font->glyph(c);
				(void)font->pixel(glyph, glyph.width - 1, glyph.height - 1);
			}
	}
}

TEST("The built-in font has all basic letters")
{
	const Font& font = *Font::builtIn();
	for (char32_t c = U' '; c < 0x7F; ++c)
		CHECK(!font.glyph(c).missing);
	CHECK(!font.glyph(U'▼').missing);
	CHECK(font.glyph(U'漢').missing);
	CHECK_EQUAL(font.glyph(U'i').advance, 2);
}

TEST("Numbers that make no sense are brought back into range")
{
	AreaSettings settings;
	settings.width = -5;
	settings.textSize = 0;
	settings.typingSpeed = -1;
	settings.pageScroll = -1;
	settings.autoSize = static_cast<AutoSize>(9);
	settings.symbolPosition = static_cast<SymbolPosition>(9);
	settings = withValidNumbers(settings);
	CHECK_EQUAL(settings.width, 1);
	CHECK_EQUAL(settings.textSize, 50);
	CHECK_EQUAL(settings.typingSpeed, 0);
	CHECK_EQUAL(settings.pageScroll, 0);
	CHECK(settings.autoSize == AutoSize::Height && settings.symbolPosition == SymbolPosition::AfterText);
}

TEST("Letters that a font does not have are listed")
{
	Stage stage;
	stage.area.setText("a\xC5\x82" "b \xC5\x9F\xC5\x82\n[icon=coin]");
	CHECK(stage.warnings().find(" does not have: \xC5\x82 \xC5\x9F") != std::string::npos);
	stage.change([](AreaSettings& settings) { settings.font.clear(); });
	CHECK(stage.warnings().find("The built-in font does not have: \xC5\x82 \xC5\x9F") != std::string::npos);
	stage.area.setText("All of these are there.");
	CHECK_EQUAL(stage.warnings(), "");
}

TEST("Text that is replaced again and again before it is typed out is reported")
{
	Stage stage;
	const auto count = [&](int texts, int framesBetween, const std::string& text)
	{
		for (int i = 0; i < texts; ++i)
		{
			stage.area.setText(text + std::to_string(i % 10));
			stage.frames(framesBetween);
		}
		return stage.warnings();
	};
	CHECK_EQUAL(count(30, 30, "A dialog that the player skips "), "");
	CHECK_EQUAL(count(30, 0, "Many in one frame "), "");
	CHECK_EQUAL(count(30, 2, ""), "");                          // short enough to be typed out
	CHECK(count(30, 1, "Score: ").find("again and again") != std::string::npos);
	CHECK_EQUAL(count(30, 1, "Score: "), "");                   // only once
}
