// Everything that can be set up in the Text area window: one table for the window's controls, and what its list of text
// areas does. The window itself is in windows/AreaWindow.cpp.
#pragma once
#include "core/settings.h"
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

	// The same, as the user reads and types it. setText is false when the text is not a number and the field needs one.
	std::string text(const AreaSettings& settings) const;
	bool setText(AreaSettings& settings, const std::string& text) const;
};

struct FieldGroup
{
	const char* title;
	std::vector<Field> fields;
};
extern const FieldGroup placeAndSize, typingAndPages, defaultText, style;

extern const char* const tagHelp;

// ---- The list of text areas ----

// The name, or when it is taken the next one that is free: menu1, menu2, menu3
std::string freeName(const std::vector<AreaSettings>& areas, std::string name);
AreaSettings copyBelow(const AreaSettings& original, const std::vector<AreaSettings>& areas);

// Why the text areas cannot be saved like this; empty if they can. `index` is the one that the user has to change.
std::string findProblem(const std::vector<AreaSettings>& areas, std::size_t& index);

}
