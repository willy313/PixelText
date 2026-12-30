// The actions, in the order of the menu. An action on a text area that does not exist does nothing, and is reported in
// the debugger (AreaList::find).
#include "Common.hpp"
#include "core/unicode.h"
#include <cmath>
#include <map>

using namespace pixeltext;

static std::string utf8(const TCHAR* text) { return DarkEdif::TStringToUTF8(text); }

// ---- Text ----

void Extension::SetText(const TCHAR* area, const TCHAR* text)
{
	if (TextArea* const found = find(area))
		found->setText(utf8(text));
}

void Extension::ContinueText(const TCHAR* area)
{
	if (TextArea* const found = find(area))
		found->continueText();
}

void Extension::PauseTyping(const TCHAR* area)
{
	if (TextArea* const found = find(area))
		found->setPaused(true);
}

void Extension::ResumeTyping(const TCHAR* area)
{
	if (TextArea* const found = find(area))
		found->setPaused(false);
}

// ---- Text area ----

void Extension::CreateTextArea(const TCHAR* newArea, const TCHAR* areaToCopy, int x, int y)
{
	if (areas.create(utf8(newArea), utf8(areaToCopy), 0, 0))
		SetAreaPosition(newArea, x, y);
}

void Extension::DestroyTextArea(const TCHAR* area) { areas.destroy(utf8(area)); }

void Extension::SetAreaPosition(const TCHAR* area, int x, int y)
{
	if (TextArea* const found = find(area))
	{
		found->followed = 0;
		const Point place = placeInEvents(*found);
		found->moveTo(x - place.x, y - place.y);
	}
}

void Extension::AttachToObject(const TCHAR* area, RunObject* object, int offsetX, int offsetY)
{
	Runtime.CancelRepeatingObjectAction();   // only the first object that the event picked, not all of them in turn
	TextArea* const found = find(area);
	if (!found || !object)
		return;
	found->followed = Runtime.FixedFromRunObjPtr(object);
	found->moveTo(offsetX, offsetY);
}

void Extension::DetachFromObject(const TCHAR* area)
{
	if (TextArea* const found = find(area))
		detach(*found);
}

void Extension::ShowTextArea(const TCHAR* area)
{
	if (TextArea* const found = find(area))
		found->show();
}

void Extension::HideTextArea(const TCHAR* area)
{
	if (TextArea* const found = find(area))
		found->hide();
}

// ---- Settings ----
// The core brings values that make no sense back into their range (withValidNumbers).

template <class Change> void Extension::change(const TCHAR* area, Change change)
{
	if (TextArea* const found = find(area))
	{
		AreaSettings settings = found->settings();
		change(settings);
		found->change(std::move(settings));
	}
}

// Decimals are kept as whole hundredths
static int hundredths(float number)
{
	constexpr float most = 1000000;
	return std::isfinite(number) ? static_cast<int>(std::lround(std::clamp(number, -most, most) * 100)) : 0;
}

// Fusion stores a color as 0xBBGGRR
static int fromFusionColor(int color) { return (color & 0xFF) << 16 | (color & 0xFF00) | (color >> 16 & 0xFF); }

void Extension::SetAreaSize(const TCHAR* area, int width, int height)
{
	change(area, [&](AreaSettings& settings) { settings.width = width; settings.height = height; });
}
void Extension::SetFit(const TCHAR* area, int fit)
{
	change(area, [&](AreaSettings& settings) { settings.fit = static_cast<Fit>(fit); });
}

void Extension::SetHowTextAppears(const TCHAR* area, int letterByLetter)
{
	change(area, [&](AreaSettings& settings) { settings.letterByLetter = letterByLetter != 0; });
}
void Extension::SetTypingSpeed(const TCHAR* area, float framesPerLetter)
{
	change(area, [&](AreaSettings& settings) { settings.typingSpeed = hundredths(framesPerLetter); });
}
void Extension::SetEndPagesAtSentences(const TCHAR* area, int on)
{
	change(area, [&](AreaSettings& settings) { settings.endPagesAtSentences = on != 0; });
}
void Extension::SetPageTransition(const TCHAR* area, int transition)
{
	change(area, [&](AreaSettings& settings) { settings.transition = static_cast<Transition>(transition); });
}
void Extension::SetWaitingSymbol(const TCHAR* area, const TCHAR* symbol)
{
	change(area, [&](AreaSettings& settings) { settings.waitingSymbol = utf8(symbol); });
}

void Extension::SetFont(const TCHAR* area, const TCHAR* font)
{
	change(area, [&](AreaSettings& settings) { settings.font = useFont(font); });
}
void Extension::SetRubyFont(const TCHAR* area, const TCHAR* font)
{
	change(area, [&](AreaSettings& settings) { settings.rubyFont = useFont(font); });
}
void Extension::SetTextSize(const TCHAR* area, float size)
{
	change(area, [&](AreaSettings& settings) { settings.textSize = hundredths(size); });
}
void Extension::SetTextColor(const TCHAR* area, int color)
{
	change(area, [&](AreaSettings& settings) { settings.textColor = fromFusionColor(color); });
}
void Extension::SetAlignment(const TCHAR* area, int alignment)
{
	change(area, [&](AreaSettings& settings) { settings.horizontal = static_cast<Align>(alignment); });
}
void Extension::SetVerticalAlignment(const TCHAR* area, int alignment)
{
	change(area, [&](AreaSettings& settings) { settings.vertical = static_cast<Align>(alignment); });
}
void Extension::SetLineSpacing(const TCHAR* area, int pixels)
{
	change(area, [&](AreaSettings& settings) { settings.lineSpacing = pixels; });
}
void Extension::SetPadding(const TCHAR* area, int pixels)
{
	change(area, [&](AreaSettings& settings) { settings.padding = pixels; });
}
void Extension::SetOutline(const TCHAR* area, int on, int color)
{
	change(area, [&](AreaSettings& settings)
	{
		settings.outline = on != 0;
		settings.outlineColor = fromFusionColor(color);
	});
}
void Extension::SetShadow(const TCHAR* area, int color, int offsetX, int offsetY)
{
	change(area, [&](AreaSettings& settings)
	{
		settings.shadowColor = fromFusionColor(color);
		settings.shadowX = offsetX;
		settings.shadowY = offsetY;
	});
}

// ---- Fonts ----

// "C:\Game\Silver.pixelfont" gives "Silver"
static std::string nameInPath(const std::string& path)
{
	const std::size_t folder = path.find_last_of("/\\"), start = folder == std::string::npos ? 0 : folder + 1;
	const std::size_t dot = path.rfind('.');
	return path.substr(start, dot != std::string::npos && dot > start ? dot - start : std::string::npos);
}

// Finds a font by its name, or by the path of a file with that name. A font that is not in the object is read from the file.
// Every Pixel Text object shares the fonts from files, and they stay in memory until the application ends.
std::string Extension::useFont(const TCHAR* fontOrFile)
{
	const std::string wanted = utf8(fontOrFile);
	for (const std::string& name : { wanted, nameInPath(wanted) })
		if (name.empty() || areas.fonts.find(name))
			return name;

	static std::map<std::string, std::shared_ptr<const Font>> fontsFromFiles;   // null: the file could not be read
	const auto [entry, isNew] = fontsFromFiles.try_emplace(wanted);
	if (isNew)
	{
		std::string contents, error = "the file was not found";
		if (platform::readFile(rhPtr, wanted, contents))
			entry->second = Font::read(std::move(contents), error);
		if (!entry->second)
			areas.warn("The font " + wanted + " could not be loaded: " + error);
	}
	if (!entry->second)
		return wanted;
	areas.fonts.add(entry->second);
	return entry->second->name;
}
