// What the Buttons window and the Import/Export window do and show. The windows themselves are in windows/.
#pragma once
#include "core/kit.h"
#include <functional>

namespace pixeltext
{

// The first frame of a picture in the middle of an image of this size: enlarged two, three or more times if there is room for
// it, or made smaller if it is too large.
Image thumbnail(const Picture& picture, int width, int height);

// ---- Buttons ----

// Why a button cannot have this name; empty if it can. `renamed` is the button that gets it.
std::string findProblem(const ButtonTable& table, const std::string& name, const Button& renamed);

std::string missingPictures(const ButtonTable& table);     // "No picture yet: map (keyboard)", or empty

std::string sampleText(const ButtonTable& table);          // the first buttons with what they are used for

// A text as each controller shows it, one below the other, as large as they fit. The font is one of the kit, or empty for the
// built-in one.
struct Sample
{
	Image image;
	std::vector<int> lines;             // the middle of each line, for the name of its controller
};
Sample drawSample(const Kit& kit, const std::string& text, const std::string& font, int width, int height, int background);

// ---- Import and export ----

struct KitSummary
{
	std::string fonts, icons, buttons;
};
KitSummary contents(const Kit& kit);                       // "Silver", "coin, heart", "5 buttons on xbox, keyboard"
KitSummary changesFrom(const Kit& file, const Kit& kit);   // what an import does: "New: gem. Replaced: coin, star."
bool isEmpty(const Kit& kit);

}
