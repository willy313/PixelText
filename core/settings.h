// The settings of a text area (docs/spec.md, 4.3).
#pragma once
#include "kit.h"

namespace pixeltext
{

// The numbers of these choices are used in actions and in saved projects, so they must stay as they are.
enum class AutoSize { Off = 0, Width = 1, Height = 2 };
enum class SymbolPosition { BottomLeft = 0, BottomCenter = 1, BottomRight = 2, AfterText = 3 };
enum class Align { Start = 0, Middle = 1, End = 2 };   // left, center, right, or top, middle, bottom

struct AreaSettings
{
	std::string name = "main";
	int x = 0, y = 0;                       // on the screen, or in the frame with "Follow the frame" on
	int width = 200, height = 60;           // with auto size: the smallest size
	AutoSize autoSize = AutoSize::Off;      // off: text that does not fit goes on to new pages
	bool shownAtStart = true;

	std::string text = "Pixel Text can show [color=#FFD040]colored[/color] and [wave=4,25]waving[/wave] text.";

	int typingSpeed = 200;                  // hundredths of a frame per letter; 0: the text appears all at once
	int pageScroll = 0;                     // frames; 0: a new page appears at once
	std::string waitingSymbol;              // empty: none
	SymbolPosition symbolPosition = SymbolPosition::BottomRight;
	int symbolX = 0, symbolY = 0;           // pixels to the right and down from that position
	bool endPagesAtSentences = true;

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
bool operator==(const AreaSettings& a, const AreaSettings& b);   // in saved_data.cpp, which has the list of all settings

// Brings numbers that make no sense back into their range. `corrected` gets a message for each of them.
AreaSettings withValidNumbers(AreaSettings settings, std::vector<std::string>* corrected = nullptr);

// Everything the user sets up in the windows of the editor
struct Project
{
	std::vector<AreaSettings> areas{ AreaSettings{} };
	Kit kit;
};

}
