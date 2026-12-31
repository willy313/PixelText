// Icons and buttons in a text (docs/spec.md, 3.7)
#include "helpers.h"

// A text area with the block font (letters of 9 x 8 in a line of 10) and pictures
struct PictureStage : Stage
{
	explicit PictureStage(const std::function<void(AreaSettings&)>& setUp = {}) : Stage(kit(), setUp) {}
	static Kit kit()
	{
		Kit kit;
		kit.icons.add(square("coin", 6, 0xFF0000));
		kit.icons.add(square("tall", 14, 0x0000FF));
		kit.icons.add(blinking("blink", 10));
		kit.buttons = twoControllers();
		return kit;
	}

	// Where the pixels of a color are: "left,top width x height"
	std::string placeOf(std::uint32_t color) const
	{
		const Image image = draw();
		const Rect r = area.drawnArea();
		Rect place{ image.width, image.height, 0, 0 };
		for (int y = 0; y < image.height; ++y)
			for (int x = 0; x < image.width; ++x)
				if (image.at(x, y) == (0xFF000000u | color))
					place = around(place, { x, y, x + 1, y + 1 });
		if (place.empty())
			return "nowhere";
		place = moved(place, r.left, r.top);
		return std::to_string(place.left) + "," + std::to_string(place.top) + " " + std::to_string(place.width()) + "x" + std::to_string(place.height());
	}
};

static const auto atOnce = [](AreaSettings& settings) { settings.typingSpeed = 0; };

TEST("A picture stands in the text like a letter, at the middle of the capital letters")
{
	PictureStage stage(atOnce);
	stage.area.setText("a[icon=COIN]b");
	CHECK_EQUAL(stage.placeOf(0xFF0000), "10,1 6x6");                  // capitals are 8 high
	CHECK_EQUAL(stage.placeOf(0xFFFFFF), "0,0 26x8");                  // b is one pixel behind the picture
	CHECK_EQUAL(stage.area.state().layout().lines[0].height, 10);
	CHECK_EQUAL(stage.area.visibleLetters(), 3);
	CHECK_EQUAL(stage.warnings(), "");
}

TEST("A picture larger than the letters makes only the room that it needs")
{
	PictureStage stage(atOnce);
	stage.area.setText("a[icon=tall]");
	CHECK_EQUAL(stage.area.state().layout().lines[0].height, 14);      // 3 above the letters and 3 below, where 2 were free
	CHECK_EQUAL(stage.placeOf(0x0000FF), "10,0 14x14");
	CHECK_EQUAL(stage.placeOf(0xFFFFFF), "0,3 9x8");
}

TEST("Pictures grow with the text, and keep their own colors")
{
	PictureStage stage([](AreaSettings& settings) { settings.typingSpeed = 0; settings.outline = true; settings.shadowX = 3; settings.shadowColor = 0xFF00FF; });
	stage.area.setText("[color=#00FF00][icon=coin]");
	CHECK_EQUAL(stage.placeOf(0xFF0000), "0,1 6x6");
	CHECK_EQUAL(stage.placeOf(0x000000) + stage.placeOf(0xFF00FF) + stage.placeOf(0x00FF00), "nowherenowherenowhere");
	stage.change([](AreaSettings& settings) { settings.textSize = 300; });
	CHECK_EQUAL(stage.placeOf(0xFF0000), "0,3 18x18");
	stage.change([](AreaSettings& settings) { settings.textSize = 150; });
	CHECK_EQUAL(stage.placeOf(0xFF0000), "0,2 9x8");                   // from 1.5 to 10.5: half pixels above and below
}

TEST("A picture between two sizes mixes the colors of its pixels")
{
	Image image(2, 1);
	image.at(0, 0) = 0xFFFF0000u;                                       // red beside see-through
	CHECK_EQUAL(pictureColor(image, 0, 100, 0, 0), 0xFFFF0000u);
	CHECK_EQUAL(pictureColor(image, 0, 150, 1, 0), 0x80800000u);
	CHECK_EQUAL(pictureColor(image, 0, 50, 0, 0), 0x40400000u);         // two of its pixels, in half of the height
	CHECK_EQUAL(pictureColor(image, -50, 100, 0, -1), 0x80800000u);
}

TEST("Pictures are typed, wave, and work in the waiting symbol")
{
	PictureStage stage([](AreaSettings& settings) { settings.waitingSymbol = "[button=jump]"; });
	stage.area.setText("a[icon=coin]");
	stage.frames(1);
	CHECK_EQUAL(stage.placeOf(0xFF0000), "nowhere");
	stage.frames(1);
	CHECK_EQUAL(stage.placeOf(0xFF0000), "10,1 6x6");
	CHECK_EQUAL(stage.area.lastLetter(), "");
	CHECK_EQUAL(stage.placeOf(0x00FF00), "91,20 8x8");                  // the button in the bottom right corner
	stage.change([](AreaSettings& settings) { settings.waitingSymbol = "[ruby=a]b[/ruby]"; });
	CHECK_EQUAL(stage.warnings(), "Text area \"main\": The tags wait, call and ruby do nothing in a waiting symbol");
	stage.area.setText("[wave=4,20][icon=coin]");
	stage.frames(5);
	CHECK(stage.placeOf(0xFF0000) != "0,1 6x6");
}

TEST("A picture that is not there is a hollow box, and is reported once")
{
	PictureStage stage(atOnce);
	stage.area.setText("[icon=gem][button=run]");
	CHECK_EQUAL(stage.placeOf(0xFFFFFF), "0,2 11x6");
	stage.frames(2);
	CHECK_EQUAL(stage.warnings(), "Text area \"main\": There is no icon \"gem\"; Text area \"main\": There is no button \"run\"");
	stage.list.setController("keyboard");
	stage.area.setText("[button=map]");
	CHECK_EQUAL(stage.warnings(), "Text area \"main\": The button \"map\" has no picture for the controller \"keyboard\"");
}

TEST("Another controller changes the text on the screen, and nothing starts again")
{
	PictureStage stage;
	stage.area.setText("[call=x]a[button=jump]cdefghijk");             // xbox: 9 pixels wide, keyboard: 21
	stage.frames(4);
	CHECK_EQUAL(stage.events(), "started letter call:x letter letter letter");
	CHECK_EQUAL(stage.lines(), "a*cdefghij/k");
	stage.list.setController("Keyboard");
	CHECK_EQUAL(stage.lines(), "a*cdefgh/ijk");
	CHECK_EQUAL(stage.area.visibleLetters(), 4);
	CHECK_EQUAL(stage.events(), "");
	const unsigned looks = stage.area.looks();
	stage.list.setController("keyboard");                               // the same one, for example in every frame
	CHECK_EQUAL(stage.area.looks(), looks);
	stage.frames(1);
	CHECK_EQUAL(stage.events(), "letter");
}

TEST("An animated picture shows the same frame in every text area")
{
	PictureStage stage(atOnce);
	stage.area.setText("[icon=blink]");
	TextArea& other = *stage.list.create("other", "", 0, 0);
	stage.frames(3);                                                    // 5 hundredths of a second
	CHECK_EQUAL(stage.placeOf(0xFF0000), "0,1 6x6");
	const unsigned looks = stage.area.looks();
	stage.frames(2);
	CHECK_EQUAL(stage.area.looks(), looks);                             // 8: it is not drawn again
	stage.frames(1);
	CHECK(stage.area.looks() != looks);                                 // 10: the second frame
	other.setText("[icon=blink]");
	CHECK_EQUAL(stage.placeOf(0x00FF00), "0,1 6x6");
	Image image(10, 10);
	other.draw(image, 0, 0);
	CHECK_EQUAL(image.at(0, 1), 0xFF00FF00u);
	stage.frames(6);
	CHECK_EQUAL(stage.placeOf(0xFF0000), "0,1 6x6");                    // from the start again
}

TEST("The frames of a GIF file are put on top of each other")
{
	const auto dot = [](std::uint32_t color) { Image image(1, 1); image.at(0, 0) = color; return image; };
	const auto shown = [](const Picture::Frame& frame)
	{
		std::string result;
		for (std::uint32_t pixel : frame.image.pixels)
			result += pixel == 0 ? '.' : pixel == 0xFFFF0000u ? 'r' : 'g';
		return result;
	};
	const auto frames = completeFrames(3, 1, { { dot(0xFFFF0000u), 0, 0, 5, GifFrame::Stay }, { dot(0xFF00FF00u), 1, 0, 6, GifFrame::Clear },
		{ dot(0xFF00FF00u), 2, 0, 7, GifFrame::GoBack }, { dot(0), 0, 0, 8, GifFrame::Stay }, { dot(0xFF00FF00u), 5, 9, 9, GifFrame::Stay } });
	std::string all;
	for (const Picture::Frame& frame : frames)
		all += shown(frame) + std::to_string(frame.duration) + " ";
	CHECK_EQUAL(all, "r..5 rg.6 r.g7 r..8 r..9 ");
}

TEST("Pictures that are far too large are refused")
{
	CHECK_EQUAL(findProblem(256, 256, 1), "");
	CHECK_EQUAL(findProblem(10, 257, 1), "It is too large. A picture can have up to 256 x 256 pixels.");
	CHECK_EQUAL(findProblem(0, 5, 1), "It has no pixels.");
	CHECK_EQUAL(findProblem(200, 200, 25), "");
	CHECK_EQUAL(findProblem(200, 200, 26), "The animation is too long for its size.");
}

TEST("Adding a kit replaces what has the same name, and leaves the rest")
{
	Kit kit = PictureStage::kit(), file;
	file.icons.add(square("COIN", 3, 0));
	file.icons.add(square("gem", 4, 0));
	file.buttons.addController("XBOX").pictures.add(square("y", 5, 0));
	file.buttons.addController("pad").pictures.add(square("cross", 6, 0));
	file.buttons.addButton("Jump").pictures = { { "XBOX", "y" }, { "pad", "cross" } };
	file.buttons.addButton("dash").pictures = { { "pad", "cross" } };
	file.buttons.controller = "pad";
	kit.add(file);
	CHECK_EQUAL(kit.icons.all().size(), 4u);
	CHECK_EQUAL(kit.icons.find("coin")->width(), 3);
	CHECK_EQUAL(kit.buttons.controller, "xbox");                        // the controller at the start stays
	const auto width = [&](const char* controller, const char* button)
	{
		kit.buttons.controller = controller;
		const auto picture = kit.picture({ PictureTag::Button, button });
		return picture ? picture->width() : 0;
	};
	CHECK_EQUAL(width("xbox", "jump"), 5);
	CHECK_EQUAL(width("xbox", "map"), 12);
	CHECK_EQUAL(width("keyboard", "jump"), 20);
	CHECK_EQUAL(width("pad", "jump"), 6);
	CHECK_EQUAL(width("xbox", "dash"), 0);

	Kit empty;
	empty.add(file);
	CHECK_EQUAL(empty.buttons.controller, "pad");
}

TEST("Removing a controller takes its pictures out of the table")
{
	ButtonTable table = twoControllers();
	table.removeController("XBOX");
	CHECK_EQUAL(table.controller, "keyboard");
	CHECK_EQUAL(table.findButton("jump")->pictures.size(), 1u);
	table.addController("xbox").pictures.add(square("a", 8, 0));
	CHECK(!table.picture(*table.findButton("jump"), *table.findController("xbox")));
	table.removeController("keyboard");
	table.removeController("xbox");
	table.removeButton("JUMP");
	CHECK(table.controller.empty() && table.buttons.size() == 1);
}
