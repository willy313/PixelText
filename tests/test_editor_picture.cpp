#include "helpers.h"
#include "../core/editor_picture.h"

static Project twoAreas()
{
	Project project = Stage::project([](AreaSettings& settings) { settings.defaultText = "AB"; settings.visibleAtStart = false; });
	AreaSettings second = project.areas.front();
	second.name = "b";
	second.x = 30, second.y = 50, second.fit = Fit::GrowWider, second.defaultText = "twelve chars";
	project.areas.push_back(second);
	return project;
}

TEST("The object's rectangle encloses all text areas")
{
	CHECK(objectRectangle(Project{}) == (Rect{ 0, 0, 200, 60 }));
	CHECK(objectRectangle(twoAreas()) == (Rect{ 0, 0, 150, 80 }));
}

TEST("The frame editor shows outlines, names and default texts, also of hidden text areas")
{
	EditorPicture picture = drawForEditor(twoAreas());
	const auto at = [&](int x, int y) { return picture.image.at(x - picture.left, y - picture.top); };
	CHECK_EQUAL(at(5, 2), 0xFFFFFFFFu);                    // the letter A
	CHECK_EQUAL(at(30, 5), 0u);                            // nothing in the text area
	CHECK_EQUAL(at(99, 29) >> 24, 255u);                   // the outline
	CHECK_EQUAL(at(98, 5) , 0xFF1F5FBFu);                  // the sign with the name
	CHECK_EQUAL(at(35, 52), 0xFFFFFFFFu);                  // the text of the second one
	CHECK_EQUAL(at(149, 60) >> 24, 255u);
}

TEST("A very long default text does not need a huge picture")
{
	Project project = Stage::project([](AreaSettings& settings) { settings.fit = Fit::GrowWider; settings.defaultText = std::string(100000, 'A'); });
	const EditorPicture picture = drawForEditor(project);
	CHECK(picture.image.width <= 5000 && picture.image.height <= 100);
}
