#include "AreaFields.hpp"
#include "core/tags.h"
#include "core/unicode.h"
#include <algorithm>

namespace pixeltext
{

namespace
{

using Settings = AreaSettings;
bool always(const Settings&) { return true; }

// A field for a member of AreaSettings
template <auto member>
Field field(Field::Kind kind, const char* label, const char* help, bool (*hasEffect)(const Settings&) = always, std::vector<const char*> choices = {})
{
	using Type = std::decay_t<decltype(std::declval<Settings>().*member)>;
	constexpr bool isText = std::is_same_v<Type, std::string>;
	const auto get = [](const Settings& settings) -> Field::Value
	{
		if constexpr (isText)
			return settings.*member;
		else
			return static_cast<int>(settings.*member);
	};
	const auto set = [](Settings& settings, const Field::Value& value)
	{
		if constexpr (isText)
			settings.*member = std::get<std::string>(value);
		else
			settings.*member = static_cast<Type>(std::get<int>(value));
	};
	return { kind, label, help, get, set, std::move(choices), hasEffect };
}

Field sized(Field field, int width, const char* note = "", int noteWidth = 0)
{
	field.width = width, field.note = note, field.noteWidth = noteWidth;
	return field;
}

bool hasPages(const Settings& s) { return s.autoSize == AutoSize::Off; }
bool isTypedOnPages(const Settings& s) { return s.typingSpeed > 0 && hasPages(s); }
bool hasSymbol(const Settings& s) { return !s.waitingSymbol.empty(); }
bool hasOutline(const Settings& s) { return s.outline; }
bool hasShadow(const Settings& s) { return s.shadowX != 0 || s.shadowY != 0; }

}

const FieldGroup textGroup{ "Text", {
	field<&Settings::shownAtStart>(Field::Check, "Show at start", "Off: the selected text area is hidden until an event shows it or sets its text"),
	field<&Settings::text>(Field::Lines, "",
		"The text at the start of the frame. Good for menus and signs: they need no events. Empty = no text, until an event sets one."),
} };

const FieldGroup typingAndPagesGroup{ "Typing and pages", {
	sized(field<&Settings::typingSpeed>(Field::Hundredths, "Typing speed", "0.5 = two letters per frame. The [speed] tag overrides it."),
		76, "frames per letter (0 = all at once)", 158),
	sized(field<&Settings::pageScroll>(Field::Number, "Page scroll", "How long the text takes to move up to the next page", hasPages),
		76, "frames (0 = the new page appears at once)", 158),
	sized(field<&Settings::waitingSymbol>(Field::Text, "Waiting symbol",
		"Optional. A character such as \xE2\x96\xBC, shown while the text is waiting for Continue. Empty = none.\r\n"
		"Tags work, for example [wave=2,30]\xE2\x96\xBC[/wave]"), 76),
	sized(field<&Settings::symbolPosition>(Field::Choice, "",
		"Where the waiting symbol stands in the text area. Move it with its offset when the text is in its way.",
		hasSymbol, { "Bottom left", "Bottom center", "Bottom right", "After the text" }), 62, "offset X/Y", 37),
	sized(field<&Settings::symbolX>(Field::Number, "",
		"Moves the waiting symbol to the right; negative = to the left. It can leave the text area, for example to stand on the edge of your own dialog box.", hasSymbol), 27),
	sized(field<&Settings::symbolY>(Field::Number, "",
		"Moves the waiting symbol down; negative = up. It can leave the text area, for example to stand on the edge of your own dialog box.", hasSymbol), 27),
	field<&Settings::endPagesAtSentences>(Field::Check, "End pages at sentences",
		"On: when the text needs several pages, a page may end early so that a new sentence starts on the next page.\r\n"
		"Off: pages are filled.", isTypedOnPages),
} };

const FieldGroup positionAndSizeGroup{ "Position and size", {
	field<&Settings::name>(Field::Text, "Name", "The name used in events, for example dialog or menu1. Capital and small letters are the same."),
	field<&Settings::x>(Field::Number, "Position X/Y",
		"The left edge, in frame coordinates, as in the action Set position.\r\nWith the option Follow the frame off, the text keeps this place on the screen while the level scrolls."),
	field<&Settings::y>(Field::Number, "",
		"The top edge, in frame coordinates, as in the action Set position.\r\nWith the option Follow the frame off, the text keeps this place on the screen while the level scrolls."),
	field<&Settings::width>(Field::Number, "Size W/H", "Width in pixels. With auto size, this is the smallest width."),
	field<&Settings::height>(Field::Number, "", "Height in pixels. With auto size, this is the smallest height."),
	field<&Settings::autoSize>(Field::Choice, "Auto size",
		"Off: the size stays, and long text goes on to new pages. For dialog.\r\n"
		"Width: one line, and the text area gets wider. For menu items and scores.\r\n"
		"Height: wraps at the width, and the text area gets taller. For speech bubbles.\r\n"
		"Alignment decides which way it grows.",
		always, { "Off (use pages)", "Width", "Height" }),
} };

const FieldGroup styleGroup{ "Style", {
	field<&Settings::font>(Field::FontName, "Font", "One of the fonts in this object. Add .pixelfont files, made with the font tool, on the left."),
	field<&Settings::rubyFont>(Field::FontName, "Ruby font",
		"Ruby (furigana) is small text above a kanji that shows how to read it. This is the font for that small text.\r\n"
		"None = no ruby text is shown."),
	field<&Settings::textSize>(Field::Hundredths, "Text size",
		"1 = normal, 2 = double. Whole sizes are perfectly sharp; 1.5 gets slightly soft edges. The [size] tag overrides it."),
	field<&Settings::textColor>(Field::Color, "Text color", "The [color] tag overrides it."),
	field<&Settings::horizontal>(Field::Choice, "Alignment", "With auto size, it also decides which way the text area grows sideways.",
		always, { "Left", "Center", "Right" }),
	field<&Settings::vertical>(Field::Choice, "Vertical alignment", "With auto size, it also decides which way the text area grows up or down.",
		always, { "Top", "Middle", "Bottom" }),
	field<&Settings::lineSpacing>(Field::Number, "Line spacing", "Extra pixels between lines. Can be negative"),
	field<&Settings::padding>(Field::Number, "Padding", "Pixels between the edge of the text area and the text, on all four sides"),
	field<&Settings::outline>(Field::Check, "Outline", "Draws an outline of 1 font pixel around the letters"),
	field<&Settings::outlineColor>(Field::Color, "", "Color of the outline", hasOutline),
	field<&Settings::shadowX>(Field::Number, "Shadow offset X/Y",
		"Moves the shadow to the right; negative = to the left. It grows with the text size.\r\nBoth 0 = no shadow."),
	field<&Settings::shadowY>(Field::Number, "", "Moves the shadow down; negative = up. It grows with the text size.\r\nBoth 0 = no shadow."),
	field<&Settings::shadowColor>(Field::Color, "Shadow color", "Color of the shadow", hasShadow),
} };

const std::vector<Tag> tagMenu{
	{ "Color...", "[color=#FFD040]", "[/color]", Tag::AColor },
	{ "Size", "[size=2]", "[/size]" },
	{ "Wave", "[wave=4,25]", "[/wave]" },
	{ "Shake", "[shake=1,4]", "[/shake]" },
	{ "Typing speed", "[speed=6]", "[/speed]" },
	{ "Ruby", "[ruby=small text]", "[/ruby]" },
	{},
	{ "Button", "[button=", "]", Tag::AButton },
	{ "Icon", "[icon=", "]", Tag::AnIcon },
	{},
	{ "Line break", "[br]" },
	{ "Space without line break", "[space]" },
	{ "Wait for Continue", "[wait]" },
	{ "Wait 30 frames", "[wait=30]" },
	{ "New page", "[page]" },
	{ "Raise an event", "[call=name]" },
};

// ---- What the user reads and types ----

std::string Field::text(const AreaSettings& settings) const
{
	const Value value = get(settings);
	if (const auto* text = std::get_if<std::string>(&value))
		return *text;
	const int number = std::get<int>(value);
	if (kind != Hundredths)
		return std::to_string(number);
	const int tenths = number / 10 % 10, rest = number % 10;
	return std::to_string(number / 100) + (tenths || rest ? "." + std::to_string(tenths) : "") + (rest ? std::to_string(rest) : "");
}

bool Field::setText(AreaSettings& settings, const std::string& text) const
{
	if (kind == Text || kind == Lines || kind == FontName)
	{
		set(settings, text);
		return true;
	}
	std::string digits = text;
	digits.erase(std::remove(digits.begin(), digits.end(), ' '), digits.end());
	std::replace(digits.begin(), digits.end(), ',', '.');
	const bool negative = !digits.empty() && digits[0] == '-';
	int value = 0;
	if (!readHundredths(std::string_view(digits).substr(negative), value))
		return false;
	if (kind != Hundredths)
		value /= 100;
	set(settings, negative ? -value : value);
	return true;
}

// ---- The list of text areas ----

std::string freeName(std::string name, const std::function<bool(const std::string& name)>& isTaken)
{
	constexpr std::size_t mostDigits = 6;
	const std::size_t length = name.find_last_not_of("0123456789") + 1;
	const std::string number = name.size() - length <= mostDigits ? name.substr(length) : "";
	const std::string start = name.substr(0, name.size() - number.size());
	for (int next = number.empty() ? 2 : std::stoi(number) + 1; isTaken(name); ++next)
		name = start + std::to_string(next);
	return name;
}

// Whether one of the first `count` text areas has this name
static bool isTaken(const std::vector<AreaSettings>& areas, std::size_t count, const std::string& name)
{
	return std::any_of(areas.begin(), areas.begin() + static_cast<std::ptrdiff_t>(count), [&](const AreaSettings& area) { return sameName(area.name, name); });
}

static std::string freeName(const std::vector<AreaSettings>& areas, const std::string& name)
{
	return freeName(name, [&](const std::string& tried) { return isTaken(areas, areas.size(), tried); });
}

AreaSettings newArea(const std::vector<AreaSettings>& areas)
{
	AreaSettings added;
	added.name = freeName(areas, added.name);
	added.x = areas.back().x;
	added.y = areas.back().y + areas.back().height;
	return withValidNumbers(added);
}

AreaSettings copyBelow(const AreaSettings& original, const std::vector<AreaSettings>& areas)
{
	AreaSettings copy = original;
	copy.name = freeName(areas, original.name);
	copy.y += original.height;
	return withValidNumbers(copy);
}

std::string findProblem(const std::vector<AreaSettings>& areas, std::size_t& index)
{
	for (index = 0; index < areas.size(); ++index)
	{
		const std::string& name = areas[index].name;
		if (name.find_first_not_of(' ') == std::string::npos)
			return "This text area needs a name.";
		if (isTaken(areas, index, name))
			return "There are two text areas with the name \"" + name + "\".";
	}
	return {};
}

}
