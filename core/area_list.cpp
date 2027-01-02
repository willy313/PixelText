#include "area_list.h"
#include "unicode.h"

namespace pixeltext
{

AreaList::AreaList(Project project) : kit(std::move(project.kit)), buttonsAtStart(kit.buttons.buttons)
{
	for (AreaSettings& settings : project.areas)
		areas.push_back(std::make_unique<TextArea>(std::move(settings), kit, outbox));
}

std::vector<std::unique_ptr<TextArea>>::iterator AreaList::position(std::string_view name)
{
	if (name.empty())
		return areas.begin();
	return std::find_if(areas.begin(), areas.end(), [&](const auto& area) { return sameName(area->settings().name, name); });
}

TextArea* AreaList::find(std::string_view name)
{
	const auto found = position(name);
	if (found != areas.end())
		return found->get();
	warn("There is no text area \"" + std::string(name) + "\"");
	return nullptr;
}

TextArea* AreaList::create(std::string_view name, std::string_view nameToCopy, int x, int y)
{
	const TextArea* original = find(nameToCopy);
	if (!original)
		return nullptr;
	if (name.empty())
	{
		warn("A new text area needs a name");
		return nullptr;
	}
	AreaSettings settings = original->settings();
	settings.name = name;
	settings.x = x;
	settings.y = y;
	settings.shownAtStart = true;
	settings.text.clear();
	if (const auto existing = position(name); existing != areas.end())
	{
		warn("The new text area \"" + std::string(name) + "\" replaces the one with the same name");
		areas.erase(existing);
	}
	return areas.emplace_back(std::make_unique<TextArea>(std::move(settings), kit, outbox)).get();
}

void AreaList::remove(std::string_view name)
{
	if (find(name))
		areas.erase(position(name));
}

// ---- Buttons ----

void AreaList::showNewButtons()
{
	for (const auto& area : areas)
		area->useNewButtons();
}

void AreaList::setController(std::string_view name)
{
	const Controller* const found = kit.buttons.findController(name);
	if (!found)
		warn("There is no controller \"" + std::string(name) + "\"");
	else if (found->name != kit.buttons.controller)
	{
		kit.buttons.controller = found->name;
		showNewButtons();
	}
}

void AreaList::setButton(std::string_view name, std::string_view controllerName, std::string_view picture)
{
	const Button* const button = kit.buttons.findButton(name);
	const Controller* const controller = kit.buttons.findController(controllerName.empty() ? kit.buttons.controller : controllerName);
	if (!button)
		warn("There is no button \"" + std::string(name) + "\"");
	else if (!controller)
		warn("There is no controller \"" + std::string(controllerName) + "\"");
	else if (!controller->pictures.find(picture))
		warn("The controller \"" + controller->name + "\" has no picture \"" + std::string(picture) + "\"");
	else
	{
		std::string& chosen = kit.buttons.addButton(name).pictures[controller->name];
		if (sameName(chosen, picture))
			return;
		chosen = picture;
		showNewButtons();
	}
}

void AreaList::resetButtons()
{
	kit.buttons.buttons = buttonsAtStart;
	showNewButtons();
}

void AreaList::noteMissingPictures()
{
	for (const Controller& controller : kit.buttons.controllers)
	{
		std::string missing;
		for (const Button& button : kit.buttons.buttons)
			if (!kit.buttons.picture(button, controller))
				missing += (missing.empty() ? "" : ", ") + button.name;
		if (!missing.empty())
			note("The controller \"" + controller.name + "\" has no picture for these buttons: " + missing);
	}
}

// ---- Every frame ----

void AreaList::update()
{
	kit.time = static_cast<int>(++frames * 100 / std::max(1, framesPerSecond));
	for (const auto& area : areas)
		area->update();
}

std::vector<Event> AreaList::takeEvents()
{
	std::vector<Event> taken;
	taken.swap(outbox.events);
	return taken;
}

std::vector<std::string> AreaList::takeWarnings()
{
	constexpr std::size_t mostReported = 200;
	std::vector<std::string> taken;
	for (std::string& warning : outbox.warnings)
		if (reported.size() < mostReported && std::find(reported.begin(), reported.end(), warning) == reported.end())
		{
			reported.push_back(warning);
			taken.push_back(std::move(warning));
		}
	outbox.warnings.clear();
	return taken;
}

}
