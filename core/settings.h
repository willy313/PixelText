// The settings of a text area, and how they are saved in the Fusion object (docs/spec.md, 4.3).
#pragma once
#include "font.h"
#include <string>
#include <string_view>
#include <vector>

namespace pixeltext
{

// The numbers of these choices are used in actions and in saved projects, so they must stay as they are.
enum class Fit { StayInside = 0, GrowWider = 1, GrowTaller = 2 };
enum class Transition { Clear = 0, Scroll = 1 };
enum class Align { Start = 0, Middle = 1, End = 2 };   // left, center, right, or top, middle, bottom

struct AreaSettings
{
	std::string name = "main";
	int x = 0, y = 0;                       // from the top left corner of the object
	int width = 200, height = 60;           // the smallest size when the area can grow
	Fit fit = Fit::StayInside;
	bool visibleAtStart = true;

	std::string defaultText;

	bool letterByLetter = true;
	int typingSpeed = 200;                  // hundredths of a frame per letter
	bool endPagesAtSentences = true;
	Transition transition = Transition::Clear;
	std::string waitingSymbol;              // empty: none

	std::string font, rubyFont;             // names; empty: the built-in font, and no ruby
	int textSize = 100;                     // hundredths
	int textColor = 0xFFFFFF;               // white with a black outline can be seen on every background
	Align horizontal = Align::Start, vertical = Align::Start;
	int lineSpacing = 0, padding = 0;
	bool outline = true;
	int outlineColor = 0x000000;
	int shadowColor = 0x000000;
	int shadowX = 0, shadowY = 0;           // font pixels; 0, 0: no shadow
};
bool operator==(const AreaSettings& a, const AreaSettings& b);

// Brings numbers that make no sense back into their range.
AreaSettings withValidNumbers(AreaSettings settings);

// The fonts of a Pixel Text object, found by name.
class FontList
{
public:
	void add(std::shared_ptr<const Font> font);   // replaces the font with the same name
	void remove(std::string_view name);
	std::shared_ptr<const Font> find(std::string_view name) const;   // null when there is none
	const std::vector<std::shared_ptr<const Font>>& all() const { return fonts; }

private:
	std::vector<std::shared_ptr<const Font>> fonts;
};

// Everything the user sets up in the Text area window.
struct Project
{
	std::vector<AreaSettings> areas{ AreaSettings{} };
	FontList fonts;
};

std::string saveProject(const Project& project);

// Null when the data is damaged or was saved by a newer version that this one cannot read; `error` then says why.
std::unique_ptr<Project> readProject(std::string_view data, std::string& error);

}
