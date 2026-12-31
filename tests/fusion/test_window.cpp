// What the Text areas window does, without its controls: the settings, the list of text areas, and the preview.
#include "../../extension/AreaFields.hpp"
#include "../../extension/Preview.hpp"
#include "../helpers.h"

static const FieldGroup* const allGroups[] = { &textGroup, &typingAndPagesGroup, &positionAndSizeGroup, &styleGroup };

static const Field& fieldNamed(std::string_view label)
{
	for (const FieldGroup* group : allGroups)
		for (const Field& field : group->fields)
			if (field.label == label)
				return field;
	throw std::runtime_error("no such field");
}

TEST("Every setting is in the window, and can be read and changed there")
{
	AreaSettings changed;
	int number = 1;
	for (const FieldGroup* group : allGroups)
		for (const Field& field : group->fields)
		{
			CHECK(*field.help);
			const AreaSettings before = changed;
			const bool isText = std::holds_alternative<std::string>(field.get(changed));
			field.set(changed, isText ? Field::Value("text " + std::to_string(number)) : Field::Value(std::get<int>(field.get(changed)) == 0 ? 1 : 0));
			CHECK(!(changed == before));
			++number;
		}
	CHECK_EQUAL(number - 1, 28);                          // the members of AreaSettings
}

TEST("Numbers can be typed with a decimal point or comma")
{
	AreaSettings settings;
	const Field& speed = fieldNamed("Typing speed");
	const Field& x = fieldNamed("Position X/Y");
	const auto typed = [&](const Field& field, const char* text) { return field.setText(settings, text) ? field.text(settings) : "no"; };
	CHECK_EQUAL(typed(speed, "0.5"), "0.5");
	CHECK_EQUAL(typed(speed, " 1,25 "), "1.25");
	CHECK_EQUAL(typed(speed, "3.05"), "3.05");
	CHECK_EQUAL(typed(speed, "12"), "12");
	CHECK_EQUAL(typed(x, "-7"), "-7");
	CHECK_EQUAL(typed(x, "-"), "no");
	CHECK_EQUAL(typed(x, ""), "no");
	CHECK_EQUAL(typed(x, "4a"), "no");
	CHECK_EQUAL(settings.x, -7);
}

TEST("Settings without an effect are grayed out")
{
	AreaSettings settings;
	const auto isOn = [&](const char* label) { return fieldNamed(label).hasEffect(settings); };
	const Field& symbolPosition = typingAndPagesGroup.fields[3];
	CHECK(isOn("End pages at sentences") && isOn("Page scroll") && !isOn("Shadow color") && !symbolPosition.hasEffect(settings));
	settings.autoSize = AutoSize::Width;
	settings.shadowY = -1;
	settings.waitingSymbol = "v";
	CHECK(!isOn("End pages at sentences") && !isOn("Page scroll") && isOn("Shadow color") && symbolPosition.hasEffect(settings));
	settings.autoSize = AutoSize::Off;
	settings.typingSpeed = 0;
	CHECK(!isOn("End pages at sentences") && isOn("Page scroll"));
}

TEST("Every tag in the Insert tag menu is one that the text understands")
{
	for (const Tag& tag : tagMenu)
		CHECK(parseTags(std::string(tag.start) + "a" + tag.end).warnings.empty());
}

TEST("New text areas stand below the last one")
{
	std::vector<AreaSettings> areas(1);
	areas[0].x = 7, areas[0].y = 5, areas[0].height = 20;
	areas.push_back(newArea(areas));
	CHECK_EQUAL(areas[1].name + " " + std::to_string(areas[1].x) + " " + std::to_string(areas[1].y), "main2 7 25");
	CHECK(!areas[1].text.empty());
}

TEST("Copies get the next free name and stand below the original")
{
	std::vector<AreaSettings> areas(1);
	areas[0].name = "menu1", areas[0].y = 5, areas[0].height = 20;
	areas.push_back(copyBelow(areas[0], areas));
	areas.push_back(copyBelow(areas[0], areas));
	CHECK_EQUAL(areas[1].name + " " + areas[2].name + " " + std::to_string(areas[1].y), "menu2 menu3 25");
	const auto isTaken = [](const std::string& name) { return name == "MAIN" || name == "MAIN2"; };
	CHECK_EQUAL(freeName("main", isTaken), "main");
	CHECK_EQUAL(freeName("MAIN", isTaken), "MAIN3");
	CHECK_EQUAL(freeName("123456789", isTaken), "123456789");
}

TEST("Names must not be empty or used twice")
{
	std::vector<AreaSettings> areas(2);
	areas[1].name = "sign";
	std::size_t index = 0;
	CHECK_EQUAL(findProblem(areas, index), "");
	areas[1].name = "Main";
	CHECK_EQUAL(findProblem(areas, index), "There are two text areas with the name \"Main\".");
	CHECK_EQUAL(index, 1u);
	areas[0].name = " ";
	CHECK_EQUAL(findProblem(areas, index), "This text area needs a name.");
	CHECK_EQUAL(index, 0u);
}

// The left end of the first row with something white in it, and how many white pixels are there
static std::string whitePixels(const Image& image)
{
	for (int y = 0; y < image.height; ++y)
		for (int x = 0; x < image.width; ++x)
		{
			int count = 0;
			while (x + count < image.width && image.pixels[static_cast<std::size_t>(y) * image.width + x + count] == 0xFFFFFFFFu)
				++count;
			if (count > 5)                                    // not a dash of the frame
				return std::to_string(x) + "," + std::to_string(y) + ": " + std::to_string(count);
		}
	return "none";
}

TEST("The preview enlarges, shrinks and moves the text area")
{
	// 100 by 30 pixels, with letters of 18 pixels and a gap of 2
	Project project = Stage::project([](AreaSettings& settings) { settings.x = 500; settings.textSize = 200; settings.text = "AAA"; });
	Preview preview;
	preview.show(project.areas[0], project.kit);
	CHECK_EQUAL(whitePixels(preview.draw(320, 100)), "10,5: 54");      // fits three times
	CHECK_EQUAL(whitePixels(preview.draw(120, 40)), "10,5: 18");
	CHECK_EQUAL(whitePixels(preview.draw(60, 20)), "5,2: 9");          // half as large
	preview.zoom = 400;
	CHECK_EQUAL(whitePixels(preview.draw(200, 200)), "0,40: 52");
	preview.drag(1000, 1000);                                           // not farther than its edge
	CHECK_EQUAL(whitePixels(preview.draw(200, 200)), "8,40: 72");
}

TEST("The preview plays the text until it ends, and is empty when there is no text")
{
	Project project = Stage::project([](AreaSettings& settings) { settings.text = "A[page][size=2]B"; settings.typingSpeed = 0; });
	Preview preview;
	preview.show(project.areas[0], project.kit);
	CHECK(!preview.isPlaying());
	preview.play();
	for (int i = 0; i < 100; ++i)
		preview.update();
	CHECK_EQUAL(whitePixels(preview.draw(100, 30)), "0,0: 9");
	CHECK(preview.isPlaying());
	preview.continueText();
	preview.update();
	CHECK_EQUAL(whitePixels(preview.draw(100, 30)), "0,0: 18");
	preview.continueText();
	preview.update();
	CHECK(!preview.isPlaying());
	CHECK_EQUAL(whitePixels(preview.draw(100, 30)), "0,0: 9");

	project.areas[0].text.clear();
	preview.show(project.areas[0], project.kit);
	CHECK_EQUAL(whitePixels(preview.draw(100, 30)), "none");
}
