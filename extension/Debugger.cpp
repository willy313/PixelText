// What Fusion's debugger shows about the object: a line for each text area, and everything that went wrong.
#include "Common.hpp"
#include "core/unicode.h"
#include <algorithm>

using namespace pixeltext;

#if EditorBuild

static std::string shorten(const std::string& text, std::size_t most)
{
	std::u32string characters = fromUtf8(text);
	std::string result;
	for (std::size_t i = 0; i < characters.size() && i < most; ++i)
		result += toUtf8(characters[i]);
	return characters.size() > most ? result + "..." : result;
}

static std::string describe(const TextArea& area)
{
	const std::string state = !area.isVisible() ? "hidden" : area.isTyping() ? "typing" : area.isWaiting() ? "waiting for Continue" : "shown";
	const Rect place = area.area();
	const AreaSettings& settings = area.settings();
	return state + ", page " + std::to_string(area.state().pageNumber() + 1) + " of " + std::to_string(area.state().layout().pages.size())
		+ ", at " + std::to_string(place.left) + ", " + std::to_string(place.top)
		+ ", font " + (settings.font.empty() ? "built-in" : settings.font) + ": " + shorten(area.text(), 100);
}

void Extension::updateDebugger()
{
	if (listedInDebugger.empty())
		FusionDebugger.AddItemToDebugger(_T("Last problem: "), _T("none"), nullptr, nullptr, 0, listedInDebugger.emplace_back("problem").c_str());
	for (const std::string& warning : areas.takeWarnings())
	{
		const std::tstring line = DarkEdif::UTF8ToTString(shorten(warning, 400));
		FusionDebugger.UpdateItemInDebugger("problem", line);
		FusionDebugger.CF25PlusLog(_T("Pixel Text: %s"), line.c_str());
	}

	if (--framesUntilListed > 0)
		return;
	framesUntilListed = 15;
	for (const std::string& id : listedInDebugger)
		if (id != "problem")
			FusionDebugger.UpdateItemInDebugger(id.c_str(), _T("destroyed"));
	for (const auto& area : areas.all())
	{
		const std::string id = "area " + lowerCase(area->settings().name);
		auto listed = std::find(listedInDebugger.begin(), listedInDebugger.end(), id);
		if (listed == listedInDebugger.end())
		{
			constexpr std::size_t mostListed = 100;   // the debugger refuses more than 127
			if (listedInDebugger.size() == mostListed)
				continue;
			listed = listedInDebugger.insert(listed, id);
			const std::tstring title = DarkEdif::UTF8ToTString(shorten(area->settings().name, 15) + ": ");
			FusionDebugger.AddItemToDebugger(title, _T("-"), nullptr, nullptr, 0, listed->c_str());
		}
		FusionDebugger.UpdateItemInDebugger(listed->c_str(), DarkEdif::UTF8ToTString(describe(*area)));
	}
}

#else

void Extension::updateDebugger() { areas.takeWarnings(); }

#endif
