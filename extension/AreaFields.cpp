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

bool isTyped(const Settings& s) { return s.letterByLetter; }
bool hasPages(const Settings& s) { return s.fit == Fit::StayInside; }
bool isTypedOnPages(const Settings& s) { return isTyped(s) && hasPages(s); }
bool hasOutline(const Settings& s) { return s.outline; }
bool hasShadow(const Settings& s) { return s.shadowX != 0 || s.shadowY != 0; }

}

const FieldGroup placeAndSize{ "Place and size", {
	field<&Settings::name>(Field::Text, "Name", "The name used in events, for example dialog or menu1. Capital and small letters are the same."),
	field<&Settings::x>(Field::Number, "X, Y", "Pixels to the right of the object's top left corner"),
	field<&Settings::y>(Field::Number, "", "Pixels below the object's top left corner"),
	field<&Settings::width>(Field::Number, "Width, Height", "Width in pixels. If the text area can grow, this is its smallest width."),
	field<&Settings::height>(Field::Number, "", "Height in pixels. If the text area can grow, this is its smallest height."),
	field<&Settings::fit>(Field::Choice, "If text doesn't fit",
		"Stay inside: wraps and goes on to new pages.\r\nGrow wider: one line, and the area gets wider.\r\n"
		"Grow taller: wraps, and the area gets taller.\r\nAlignment decides which way it grows.",
		always, { "Stay inside", "Grow wider", "Grow taller" }),
	field<&Settings::visibleAtStart>(Field::Check, "Visible at start", "Off: hidden until an event shows it or sets its text"),
} };

const FieldGroup typingAndPages{ "Typing and pages", {
	field<&Settings::letterByLetter>(Field::Choice, "Text appears", "Letter by letter, or all at once", always, { "All at once", "Letter by letter" }),
	field<&Settings::typingSpeed>(Field::Hundredths, "Typing speed", "Frames per letter. 0.5 = two letters per frame", isTyped),
	field<&Settings::endPagesAtSentences>(Field::Check, "End pages at sentences",
		"On: when the text needs several pages, a page may end early so that a new sentence starts on the next page.\r\n"
		"Off: pages are filled.", isTypedOnPages),
	field<&Settings::transition>(Field::Choice, "Page transition", "Clear: the new page replaces the old one.\r\nScroll: the text moves up.",
		hasPages, { "Clear", "Scroll" }),
	field<&Settings::waitingSymbol>(Field::Text, "Waiting symbol",
		"Optional. A character such as \xE2\x96\xBC, shown in the bottom right corner while the text is waiting for Continue.\r\n"
		"Empty = none. Tags work, for example [wave=2,30]\xE2\x96\xBC[/wave]"),
} };

const FieldGroup defaultText{ "Default text", {
	field<&Settings::defaultText>(Field::Lines, "",
		"The text at the start of the frame, also used in the preview. Good for fixed menus and signs. Tags are allowed."),
} };

const FieldGroup style{ "Style", {
	field<&Settings::font>(Field::FontName, "Font", "One of the fonts in this object. Add .pixelfont files, made with the font tool, on the left."),
	field<&Settings::rubyFont>(Field::FontName, "Ruby font",
		"Ruby (furigana) is small text above a kanji that shows how to read it. This is the font for that small text.\r\n"
		"None = no ruby text is shown."),
	field<&Settings::textSize>(Field::Hundredths, "Text size",
		"1 = normal, 2 = double. Whole sizes are perfectly sharp; 1.5 gets slightly soft edges. The [size] tag overrides it."),
	field<&Settings::textColor>(Field::Color, "Text color", "The [color] tag overrides it."),
	field<&Settings::horizontal>(Field::Choice, "Alignment", "Also decides which way the area grows sideways", always, { "Left", "Center", "Right" }),
	field<&Settings::vertical>(Field::Choice, "Vertical alignment", "Also decides which way the area grows up or down", always, { "Top", "Middle", "Bottom" }),
	field<&Settings::lineSpacing>(Field::Number, "Line spacing", "Extra pixels between lines. Can be negative"),
	field<&Settings::padding>(Field::Number, "Padding", "Pixels between the edge of the text area and the text, on all four sides"),
	field<&Settings::outline>(Field::Check, "Outline", "Draws an outline of 1 font pixel around the letters"),
	field<&Settings::outlineColor>(Field::Color, "", "Color of the outline", hasOutline),
	field<&Settings::shadowX>(Field::Number, "Shadow X, Y",
		"Moves the shadow to the right; negative = to the left. It grows with the text size.\r\nBoth 0 = no shadow."),
	field<&Settings::shadowY>(Field::Number, "", "Moves the shadow down; negative = up. It grows with the text size.\r\nBoth 0 = no shadow."),
	field<&Settings::shadowColor>(Field::Color, "Shadow color", "Color of the shadow", hasShadow),
} };

const char* const tagHelp =
	"Tags for texts\r\n"
	"[color=#FFD040]...[/color]\r\n"
	"[size=2]...[/size]\r\n"
	"[wave=4,25]...[/wave]   [shake=1,4]...[/shake]\r\n"
	"[speed=6]...[/speed]\r\n"
	"[wait]   [wait=30]   [page]   [br]   [call=name]\r\n"
	"[ruby=small text]...[/ruby]   [[ is a single [";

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

static bool isTaken(const std::vector<AreaSettings>& areas, const std::string& name)
{
	return std::any_of(areas.begin(), areas.end(), [&](const AreaSettings& area) { return sameName(area.name, name); });
}

std::string freeName(const std::vector<AreaSettings>& areas, std::string name)
{
	constexpr std::size_t mostDigits = 6;
	const std::size_t length = name.find_last_not_of("0123456789") + 1;
	const std::string number = name.size() - length <= mostDigits ? name.substr(length) : "";
	const std::string start = name.substr(0, name.size() - number.size());
	for (int next = number.empty() ? 2 : std::stoi(number) + 1; isTaken(areas, name); ++next)
		name = start + std::to_string(next);
	return name;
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
		if (isTaken({ areas.begin(), areas.begin() + static_cast<std::ptrdiff_t>(index) }, name))
			return "There are two text areas with the name \"" + name + "\".";
	}
	return {};
}

}
