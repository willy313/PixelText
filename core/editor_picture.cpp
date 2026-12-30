#include "editor_picture.h"
#include "area_list.h"
#include "tags.h"

namespace pixeltext
{

namespace
{

// The text areas as they look after their default text was typed
AreaList withShownTexts(Project project)
{
	for (AreaSettings& settings : project.areas)
		settings.visibleAtStart = true;
	return AreaList(std::move(project));
}
void finishTyping(AreaList& areas)
{
	areas.update();
	for (const auto& area : areas.all())
		if (area->isTyping())
			area->continueText();
}

// A small sign with the name of the text area in its top right corner
AreaSettings nameSign(const TextArea& area)
{
	AreaSettings sign;
	sign.name = area.settings().name;
	sign.defaultText = withoutTags(sign.name);
	sign.letterByLetter = false;
	sign.fit = Fit::GrowWider;
	sign.width = sign.height = 1;
	sign.padding = 1;
	sign.horizontal = Align::End;
	sign.x = area.area().right - 1;
	sign.y = area.area().top;
	return sign;
}

constexpr int outlineColor = 0x1F5FBF, dashColor = 0xFFFFFF;

void fill(Image& image, const Rect& area, int color)
{
	const Rect inside = common(area, { 0, 0, image.width, image.height });
	for (int y = inside.top; y < inside.bottom; ++y)
		for (int x = inside.left; x < inside.right; ++x)
			image.blend(x, y, color, 255);
}

// Dashes in two colors can be seen on every background
void drawOutline(Image& image, const Rect& area)
{
	constexpr int dash = 4;
	const auto dashes = [&](int from, int to, auto pieceAt)
	{
		for (int i = from; i < to; i += dash)
			fill(image, pieceAt(i, std::min(i + dash, to)), (i - from) / dash % 2 ? dashColor : outlineColor);
	};
	for (const int y : { area.top, area.bottom - 1 })
		dashes(area.left, area.right, [&](int from, int to) { return Rect{ from, y, to, y + 1 }; });
	for (const int x : { area.left, area.right - 1 })
		dashes(area.top, area.bottom, [&](int from, int to) { return Rect{ x, from, x + 1, to }; });
}

}

Rect objectRectangle(const Project& project)
{
	const AreaList areas = withShownTexts(project);
	Rect result{ 0, 0, 1, 1 };
	for (const auto& area : areas.all())
		result = around(result, area->area());
	return { 0, 0, result.right, result.bottom };
}

EditorPicture drawForEditor(const Project& project)
{
	AreaList areas = withShownTexts(project);
	finishTyping(areas);
	Project names;
	names.areas.clear();
	for (const auto& area : areas.all())
		names.areas.push_back(nameSign(*area));
	const AreaList signs(std::move(names));

	Rect all{ 0, 0, 1, 1 };
	for (const AreaList* list : std::initializer_list<const AreaList*>{ &areas, &signs })
		for (const auto& area : list->all())
			all = around(all, area->drawnArea());
	constexpr Rect largest{ -1000, -1000, 4000, 3000 };   // a very long text must not need a huge picture
	all = common(all, largest);

	EditorPicture result{ Image(all.width(), all.height()), all.left, all.top };
	for (std::size_t i = 0; i < areas.all().size(); ++i)
	{
		TextArea &area = *areas.all()[i], &sign = *signs.all()[i];
		drawOutline(result.image, moved(area.area(), -all.left, -all.top));
		fill(result.image, moved(sign.area(), -all.left, -all.top), outlineColor);
		sign.draw(result.image, all.left, all.top);
		area.draw(result.image, all.left, all.top);      // last, so that the name never hides the text
	}
	return result;
}

}
