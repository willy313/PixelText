#include "tags.h"
#include "unicode.h"
#include <algorithm>
#include <optional>

namespace pixeltext
{

namespace
{

constexpr std::size_t mostWarnings = 20;
constexpr int strongestEffect = 1000;   // pixels

bool readWhole(std::string_view text, int& value)
{
	return text.find('.') == std::string_view::npos && readHundredths(text, value) && (value /= 100, true);
}

bool readPair(std::string_view text, int& first, int& second)
{
	const std::size_t comma = text.find(',');
	return comma != std::string_view::npos && readWhole(text.substr(0, comma), first) && readWhole(text.substr(comma + 1), second);
}

bool readColor(std::string_view text, int& color)
{
	if (text.size() != 7 || text[0] != '#')
		return false;
	color = 0;
	for (char c : lowerCase(text.substr(1)))
	{
		const std::size_t digit = std::string_view("0123456789abcdef").find(c);
		if (digit == std::string_view::npos)
			return false;
		color = color * 16 + static_cast<int>(digit);
	}
	return true;
}

class Parser
{
public:
	explicit Parser(std::string_view utf8) : source(fromUtf8(utf8)) {}

	TaggedText parse()
	{
		while (at < source.size())
			if (!readEscape() && !readLineBreak() && !readTag())
				addLetter(source[at++]);
		return std::move(text);
	}

private:
	// A tag that surrounds text, and the style before it
	struct OpenTag
	{
		std::string name;
		Style before;
	};

	bool startsWith(std::u32string_view start) const { return std::u32string_view(source).substr(at, start.size()) == start; }

	// [[ is a literal [ , \\n a literal \n , and \n a line break
	bool readEscape()
	{
		if (startsWith(U"[["))
			addLetter(U'['), at += 2;
		else if (startsWith(U"\\\\n"))
			addLetter(U'\\'), addLetter(U'n'), at += 3;
		else if (startsWith(U"\\n"))
			addBreak(U'\n'), at += 2;
		else
			return false;
		return true;
	}

	bool readLineBreak()
	{
		if (source[at] != U'\r' && source[at] != U'\n')
			return false;
		at += startsWith(U"\r\n") ? 2 : 1;
		addBreak(U'\n');
		return true;
	}

	bool readTag()
	{
		if (source[at] != U'[')
			return false;
		if (closingBracket <= at)
			closingBracket = std::min(source.find(U']', at), source.size());
		const bool closed = closingBracket < source.size();
		const std::u32string_view inside = std::u32string_view(source).substr(at + 1, closingBracket - at - 1);
		if (closed && applyTag(inside))
		{
			at = closingBracket + 1;
			return true;
		}
		constexpr std::size_t shownLength = 40;
		warn("The tag [" + toUtf8(inside.substr(0, shownLength)) + (closed && inside.size() <= shownLength ? "]" : "...") + " is unknown or incomplete, so it is shown as written");
		return false;
	}

	bool applyTag(std::u32string_view inside)
	{
		constexpr std::size_t longestName = 6;
		const std::size_t equals = inside.find(U'=');
		const std::u32string_view written = inside.substr(0, equals);
		if (written.size() > longestName)
			return false;
		const std::string name = lowerCase(toUtf8(written));
		if (equals == std::u32string_view::npos)
			return !name.empty() && name[0] == '/' ? closeTag(name.substr(1)) : applyPlainTag(name);
		const std::u32string_view value = inside.substr(equals + 1);
		return name == "ruby" ? openRuby(value) : applyTagWithValue(name, toUtf8(value));
	}

	bool applyPlainTag(const std::string& name)
	{
		if (name == "br" || name == "break")
			addBreak(U'\n');
		else if (name == "page")
			addBreak(pageEnd);
		else if (name == "wait")
			addMark(Mark::Wait);
		else if (name == "space")
			addLetter(noBreakSpace);
		else
			return false;
		return true;
	}

	bool applyTagWithValue(const std::string& name, const std::string& value)
	{
		int number = 0;
		if (name == "call" && !value.empty())
		{
			addMark(Mark::Call).name = value;
			return true;
		}
		if ((name == "icon" || name == "button") && !value.empty())
		{
			addPicture({ name == "icon" ? PictureTag::Icon : PictureTag::Button, value });
			return true;
		}
		if (name == "wait" && readWhole(value, number))
		{
			addMark(Mark::Pause).frames = number;
			return true;
		}
		Style changed = style;
		const bool understood =
			name == "color" ? readColor(value, changed.color) :
			name == "size" ? readHundredths(value, changed.size) && changed.size >= smallestSize && changed.size <= largestSize :
			name == "speed" ? readHundredths(value, changed.speed) :
			name == "wave" ? readPair(value, changed.waveHeight, changed.wavePeriod) && changed.waveHeight <= strongestEffect && changed.wavePeriod > 0 :
			name == "shake" ? readPair(value, changed.shakeStrength, changed.shakeInterval) && changed.shakeStrength <= strongestEffect && changed.shakeInterval > 0 :
			false;
		if (understood)
		{
			openTags.push_back({ name, style });
			setStyle(changed);
		}
		return understood;
	}

	// Gives back the value from before the tag, and leaves the other tags as they are
	bool closeTag(const std::string& name)
	{
		if (name == "ruby" && inRuby)
		{
			inRuby = false;
			return true;
		}
		const auto open = std::find_if(openTags.rbegin(), openTags.rend(), [&](const OpenTag& tag) { return tag.name == name; });
		if (open == openTags.rend())
			return false;
		Style changed = style;
		const Style& before = open->before;
		if (name == "color")
			changed.color = before.color;
		else if (name == "size")
			changed.size = before.size;
		else if (name == "speed")
			changed.speed = before.speed;
		else if (name == "wave")
			changed.waveHeight = before.waveHeight, changed.wavePeriod = before.wavePeriod;
		else if (name == "shake")
			changed.shakeStrength = before.shakeStrength, changed.shakeInterval = before.shakeInterval;
		openTags.erase(std::next(open).base());
		setStyle(changed);
		return true;
	}

	bool openRuby(std::u32string_view reading)
	{
		if (inRuby || reading.empty())
			return false;
		inRuby = true;
		text.rubies.emplace_back(reading);
		return true;
	}

	void setStyle(const Style& changed)
	{
		style = changed;
		text.styles.push_back(style);
	}

	void addLetter(char32_t code)
	{
		if (code == U'\t')
			code = U' ';
		constexpr char32_t byteOrderMark = U'\uFEFF';
		if (code >= U' ' && code != byteOrderMark)
			add(code);
	}

	// A line never breaks inside a ruby group, so a written break ends the group
	void addBreak(char32_t code)
	{
		if (inRuby)
			warn("A line or page ends inside [ruby], so the ruby ends there too");
		inRuby = false;
		add(code);
	}

	void add(char32_t code)
	{
		const int ruby = inRuby ? static_cast<int>(text.rubies.size()) - 1 : -1;
		text.characters.push_back({ code, static_cast<int>(text.styles.size()) - 1, ruby, -1 });
	}

	void addPicture(PictureTag tag)
	{
		add(pictureCode);
		text.characters.back().picture = static_cast<int>(text.pictures.size());
		text.pictures.push_back(std::move(tag));
	}

	Mark& addMark(Mark::Kind kind)
	{
		text.marks.push_back({ kind, static_cast<int>(text.characters.size()), 0, {} });
		return text.marks.back();
	}

	void warn(std::string message)
	{
		if (text.warnings.size() < mostWarnings)
			text.warnings.push_back(std::move(message));
	}

	const std::u32string source;
	std::size_t at = 0;
	std::size_t closingBracket = 0;   // the next ] in the source, so that it is searched for only once
	TaggedText text;
	Style style;
	std::vector<OpenTag> openTags;
	bool inRuby = false;
};

}

TaggedText parseTags(std::string_view utf8) { return Parser(utf8).parse(); }

std::string withoutTags(std::string_view utf8)
{
	std::string result;
	for (std::size_t i = 0; i < utf8.size(); ++i)
	{
		if (utf8[i] == '[')
			result += "[[";
		else if (utf8[i] == '\\' && i + 1 < utf8.size() && utf8[i + 1] == 'n')
			result += "\\\\n", ++i;
		else
			result += utf8[i];
	}
	return result;
}

bool readHundredths(std::string_view text, int& value)
{
	constexpr int largest = 1'000'000;
	int whole = 0, digits = 0;
	std::size_t i = 0;
	for (; i < text.size() && text[i] >= '0' && text[i] <= '9'; ++i, ++digits)
		if ((whole = whole * 10 + (text[i] - '0')) > largest)
			return false;
	int hundredths = 0;
	if (i < text.size() && text[i] == '.')
	{
		int worth = 10;
		for (++i; i < text.size() && text[i] >= '0' && text[i] <= '9'; ++i, ++digits, worth /= 10)
			hundredths += (text[i] - '0') * worth;
	}
	value = whole * 100 + hundredths;
	return digits > 0 && i == text.size();
}

}
