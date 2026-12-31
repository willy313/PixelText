// What the Buttons window and the Import/Export window do, without their controls
#include "../../extension/KitEditing.hpp"
#include "../helpers.h"

static Kit exampleKit()
{
	Kit kit;
	kit.fonts.add(blocks());
	kit.icons.add(square("coin", 6, 0xFF0000));
	kit.icons.add(square("heart", 6, 0xFF0000));
	kit.buttons = twoControllers();
	return kit;
}

TEST("Buttons need a name that works in a tag")
{
	const ButtonTable table = twoControllers();
	const Button& jump = table.buttons[0];
	CHECK_EQUAL(findProblem(table, "dash", jump), "");
	CHECK_EQUAL(findProblem(table, "JUMP", jump), "");
	CHECK_EQUAL(findProblem(table, "Map", jump), "There is already a button with the name \"Map\".");
	CHECK_EQUAL(findProblem(table, " ", jump), "A button needs a name.");
	CHECK(!findProblem(table, "a]b", jump).empty());
}

TEST("The window tells which pictures are missing")
{
	ButtonTable table = twoControllers();
	CHECK_EQUAL(missingPictures(table), "No picture yet: map (keyboard)");
	table.addButton("map").pictures["keyboard"] = "x";
	CHECK_EQUAL(missingPictures(table), "");
	table.addButton("dash");
	CHECK_EQUAL(missingPictures(table), "No picture yet: dash (xbox), dash (keyboard)");
}

TEST("Small pictures are enlarged by whole numbers, and large ones made smaller")
{
	const auto widthIn = [](int size, int width, int height)
	{
		const Image image = thumbnail(*square("a", size, 0), width, height);
		const auto middle = image.pixels.begin() + static_cast<std::ptrdiff_t>(height / 2) * width;
		return std::count_if(middle, middle + width, [](std::uint32_t pixel) { return pixel >> 24 == 255; });
	};
	CHECK_EQUAL(widthIn(8, 60, 30), 24);
	CHECK_EQUAL(widthIn(16, 60, 30), 16);
	CHECK_EQUAL(widthIn(200, 60, 30), 30);
	CHECK_EQUAL(sampleText(twoControllers()), "[button=jump] jump   [button=map] map");
}

TEST("The sample shows a line for each controller, as large as they fit")
{
	const Kit kit = exampleKit();
	const auto widthOfGreen = [&](int width, int height)
	{
		const Sample sample = drawSample(kit, "[button=jump]", "Blocks", width, height, 0x506878);
		CHECK_EQUAL(sample.lines.size(), 2u);
		CHECK(sample.lines[0] < sample.lines[1]);
		int count = 0;
		for (int x = 0; x < width; ++x)
			count += sample.image.at(x, sample.lines[0]) == 0xFF00FF00u;      // "a" on xbox, 8 x 8
		return count;
	};
	CHECK_EQUAL(widthOfGreen(400, 400), 32);
	CHECK_EQUAL(widthOfGreen(400, 80), 16);
	CHECK_EQUAL(widthOfGreen(30, 400), 8);
}

TEST("What is in a kit, and what an import changes")
{
	const Kit kit = exampleKit();
	KitSummary summary = contents(kit);
	CHECK_EQUAL(summary.fonts + "|" + summary.icons + "|" + summary.buttons, "Blocks|coin, heart|2 buttons on xbox, keyboard");
	Kit onlyPictures;
	onlyPictures.buttons.addController("xbox");
	CHECK_EQUAL(contents(onlyPictures).buttons, "xbox");
	summary = contents({});
	CHECK_EQUAL(summary.fonts + "|" + summary.icons + "|" + summary.buttons, "none|none|none");
	CHECK(isEmpty({}) && !isEmpty(kit));

	Kit file;
	file.icons.add(square("Coin", 6, 0));
	file.icons.add(square("gem", 6, 0));
	file.buttons.addController("xbox");
	file.buttons.addController("pad");
	file.buttons.addButton("jump");
	file.buttons.addButton("dash");
	summary = changesFrom(file, kit);
	CHECK_EQUAL(summary.fonts, "none");
	CHECK_EQUAL(summary.icons, "New: gem. Replaced: Coin.");
	CHECK_EQUAL(summary.buttons, "New: pad, dash. Replaced: xbox.");
}
