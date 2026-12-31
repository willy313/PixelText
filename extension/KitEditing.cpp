#include "KitEditing.hpp"
#include "core/area_list.h"

namespace pixeltext
{

namespace
{

using Names = std::vector<std::string>;

std::string joined(const Names& names)
{
	std::string result;
	for (const std::string& name : names)
		result += (result.empty() ? "" : ", ") + name;
	return result;
}

template <class Item>
Names namesOf(const NamedList<Item>& list)
{
	Names names;
	for (const auto& item : list.all())
		names.push_back(item->name);
	return names;
}
template <class Item>
Names namesOf(const std::vector<Item>& items)
{
	Names names;
	for (const Item& item : items)
		names.push_back(item.name);
	return names;
}

std::string orNone(const std::string& text) { return text.empty() ? "none" : text; }

std::string describeChanges(const Names& added, const Names& replaced)
{
	return orNone((added.empty() ? "" : "New: " + joined(added) + ". ") + (replaced.empty() ? "" : "Replaced: " + joined(replaced) + "."));
}

template <class Item>
std::string changesFrom(const NamedList<Item>& file, const NamedList<Item>& list)
{
	Names added, replaced;
	for (const std::string& name : namesOf(file))
		(list.find(name) ? replaced : added).push_back(name);
	return describeChanges(added, replaced);
}

}

Image thumbnail(const Picture& picture, int width, int height)
{
	const int largest = std::min(width * 100 / picture.width(), height * 100 / picture.height());
	const int size = largest >= 100 ? largest / 100 * 100 : std::max(1, largest);
	const int left = (width - picture.width() * size / 100) / 2, top = (height - picture.height() * size / 100) / 2;
	Image result(width, height);
	for (int y = top; y < height; ++y)
		for (int x = left; x < width; ++x)
			result.at(x, y) = pictureColor(picture.frames.front().image, 0, size, x - left, y - top);
	return result;
}

// ---- Buttons ----

std::string findProblem(const ButtonTable& table, const std::string& name, const Button& renamed)
{
	if (name.find_first_not_of(' ') == std::string::npos)
		return "A button needs a name.";
	if (name.find(']') != std::string::npos)
		return "The name of a button cannot have a ] in it, because it stands in a tag.";
	const Button* const existing = table.findButton(name);
	return existing && existing != &renamed ? "There is already a button with the name \"" + name + "\"." : "";
}

std::string missingPictures(const ButtonTable& table)
{
	Names missing;
	for (const Button& button : table.buttons)
		for (const Controller& controller : table.controllers)
			if (!table.picture(button, controller))
				missing.push_back(button.name + " (" + controller.name + ")");
	return missing.empty() ? "" : "No picture yet: " + joined(missing);
}

std::string sampleText(const ButtonTable& table)
{
	constexpr std::size_t mostShown = 4;
	std::string text;
	for (std::size_t i = 0; i < table.buttons.size() && i < mostShown; ++i)
		text += (text.empty() ? "" : "   ") + ("[button=" + table.buttons[i].name + "] " + withoutTags(table.buttons[i].name));
	return text;
}

Sample drawSample(const Kit& kit, const std::string& text, const std::string& font, int width, int height, int background)
{
	constexpr int space = 2, largest = 4;
	Sample sample{ Image(width, height), {} };
	std::fill(sample.image.pixels.begin(), sample.image.pixels.end(), 0xFF000000u | static_cast<std::uint32_t>(background));

	if (text.empty())
		return sample;

	// One text area for each controller. All have the same text size: the largest one with which they fit.
	std::vector<std::unique_ptr<AreaList>> lists;
	for (int size = largest; size > 0; --size)
	{
		lists.clear();
		int widest = 0, below = space;
		for (const Controller& controller : kit.buttons.controllers)
		{
			Project project{ { AreaSettings{} }, kit };
			AreaSettings& area = project.areas.front();
			project.kit.buttons.controller = controller.name;
			area.y = below;
			area.width = area.height = 1;
			area.autoSize = AutoSize::Width;
			area.typingSpeed = 0;
			area.text = text;
			area.font = font;
			area.textSize = size * 100;
			lists.push_back(std::make_unique<AreaList>(std::move(project)));
			const Rect place = lists.back()->find("")->area();
			widest = std::max(widest, place.right);
			below = place.bottom + space;
		}
		if (widest <= width && below <= height)
			break;
	}
	for (const auto& list : lists)
	{
		TextArea& area = *list->find("");
		area.draw(sample.image, 0, 0);
		sample.lines.push_back((area.area().top + area.area().bottom) / 2);
	}
	return sample;
}

// ---- Import and export ----

KitSummary contents(const Kit& kit)
{
	const std::size_t count = kit.buttons.buttons.size();
	const std::string buttons = std::to_string(count) + (count == 1 ? " button" : " buttons"), controllers = joined(namesOf(kit.buttons.controllers));
	return { orNone(joined(namesOf(kit.fonts))), orNone(joined(namesOf(kit.icons))),
		count == 0 ? orNone(controllers) : controllers.empty() ? buttons : buttons + " on " + controllers };
}

KitSummary changesFrom(const Kit& file, const Kit& kit)
{
	Names added, replaced;
	for (const Controller& controller : file.buttons.controllers)
		(kit.buttons.findController(controller.name) ? replaced : added).push_back(controller.name);
	for (const Button& button : file.buttons.buttons)
		if (!kit.buttons.findButton(button.name))
			added.push_back(button.name);
	return { changesFrom(file.fonts, kit.fonts), changesFrom(file.icons, kit.icons), describeChanges(added, replaced) };
}

bool isEmpty(const Kit& kit)
{
	return kit.fonts.all().empty() && kit.icons.all().empty() && kit.buttons.controllers.empty() && kit.buttons.buttons.empty();
}

}
