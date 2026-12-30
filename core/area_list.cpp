#include "area_list.h"
#include "unicode.h"

namespace pixeltext
{

AreaList::AreaList(Project project) : fonts(std::move(project.fonts))
{
	for (AreaSettings& settings : project.areas)
		areas.push_back(std::make_unique<TextArea>(std::move(settings), fonts, outbox));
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
	outbox.warnings.push_back("There is no text area \"" + std::string(name) + "\"");
	return nullptr;
}

TextArea* AreaList::create(std::string_view name, std::string_view nameToCopy, int x, int y)
{
	const TextArea* original = find(nameToCopy);
	if (!original)
		return nullptr;
	if (name.empty())
	{
		outbox.warnings.push_back("A new text area needs a name");
		return nullptr;
	}
	AreaSettings settings = original->settings();
	settings.name = name;
	settings.x = x;
	settings.y = y;
	settings.visibleAtStart = true;
	settings.defaultText.clear();
	if (const auto existing = position(name); existing != areas.end())
	{
		outbox.warnings.push_back("The new text area \"" + std::string(name) + "\" replaces the one with the same name");
		areas.erase(existing);
	}
	return areas.emplace_back(std::make_unique<TextArea>(std::move(settings), fonts, outbox)).get();
}

void AreaList::destroy(std::string_view name)
{
	if (find(name))
		areas.erase(position(name));
}

void AreaList::update()
{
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
