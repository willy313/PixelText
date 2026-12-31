// Everything that can be set up in the Text areas window: one table for the window's controls, the tags of its Insert tag
// menu, and what its list of text areas does. The window itself is in windows/AreaWindow.cpp.
#pragma once
#include "core/settings.h"
#include <functional>
#include <variant>

namespace pixeltext
{

struct Field
{
	enum Kind { Text, Lines, Number, Hundredths, Check, Choice, Color, FontName };
	using Value = std::variant<int, std::string>;   // a text for Text, Lines and FontName

	Kind kind;
	const char* label;                      // empty: the field stands beside the one before it
	const char* help;
	Value (*get)(const AreaSettings&);
	void (*set)(AreaSettings&, const Value&);
	std::vector<const char*> choices;
	bool (*hasEffect)(const AreaSettings&); // if not, the field is grayed out
	int width = 0;                          // in units of the window; 0: the fields of a row share its width
	const char* note = "";                  // stands to the right of the field
	int noteWidth = 0;

	// The same, as the user reads and types it. setText is false when the text is not a number and the field needs one.
	std::string text(const AreaSettings& settings) const;
	bool setText(AreaSettings& settings, const std::string& text) const;
};

struct FieldGroup
{
	const char* title;
	std::vector<Field> fields;
};
extern const FieldGroup textGroup, typingAndPagesGroup, positionAndSizeGroup, styleGroup;

// An entry of the Insert tag menu
struct Tag
{
	const char* name = "";                  // empty: a line between entries
	const char* start = "";                 // goes before the selected words
	const char* end = "";                   // goes after them
	enum Choice { None, AColor, AButton, AnIcon } choice = None;   // what the user chooses first
};
extern const std::vector<Tag> tagMenu;

// ---- The list of text areas ----

// The name, or when it is taken the next one that is free: menu1, menu2, menu3
std::string freeName(std::string name, const std::function<bool(const std::string& name)>& isTaken);
AreaSettings newArea(const std::vector<AreaSettings>& areas);       // stands below the last one
AreaSettings copyBelow(const AreaSettings& original, const std::vector<AreaSettings>& areas);

// Why the text areas cannot be saved like this; empty if they can. `index` is the one that the user has to change.
std::string findProblem(const std::vector<AreaSettings>& areas, std::size_t& index);

}
