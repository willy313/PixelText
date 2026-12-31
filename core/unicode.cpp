#include "unicode.h"
#include <algorithm>

namespace pixeltext
{

namespace
{

constexpr std::u32string_view mayNotStartLine =
	U"\u3001\u3002\uFF0C\uFF0E\u30FB\uFF1A\uFF1B\uFF1F\uFF01\u30FC\u2026\u2025"              // 、。，．・：；？！ー…‥
	U"\u300D\u300F\u3011\uFF09\u3015\uFF3D\uFF5D\u3009\u300B"                                // 」』】）〕］｝〉》
	U"\u3005\u309D\u309E\u30FD\u30FE"                                                        // 々ゝゞヽヾ
	U"\u3041\u3043\u3045\u3047\u3049\u3063\u3083\u3085\u3087\u308E\u3095\u3096"              // small hiragana
	U"\u30A1\u30A3\u30A5\u30A7\u30A9\u30C3\u30E3\u30E5\u30E7\u30EE\u30F5\u30F6"              // small katakana
	U"\uFF61\uFF63\uFF64\uFF65\uFF67\uFF68\uFF69\uFF6A\uFF6B\uFF6C\uFF6D\uFF6E\uFF6F\uFF70"  // half-width forms
	U",.:;?!)]}";

constexpr std::u32string_view mayNotEndLine =
	U"\u300C\u300E\u3010\uFF08\u3014\uFF3B\uFF5B\u3008\u300A"                                // 「『【（〔［｛〈《
	U"\uFF62"                                                                                // half-width form
	U"([{";

constexpr std::u32string_view closingMarks =
	U"\"')]}\u2019\u201D\u00BB\u300D\u300F\u3011\uFF09\u3015\uFF3D\uFF5D\u3009\u300B\uFF63";

bool contains(std::u32string_view characters, char32_t c) { return characters.find(c) != std::u32string_view::npos; }

// Chinese characters, kana and full-width forms: written without spaces, so a line may break next to them
bool isEastAsian(char32_t c)
{
	return (c >= 0x2E80 && c <= 0x312F) || (c >= 0x3190 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF)
		|| (c >= 0xFF00 && c <= 0xFFEF) || (c >= 0x20000 && c <= 0x3FFFF);
}

}

std::u32string fromUtf8(std::string_view text)
{
	std::u32string result;
	result.reserve(text.size());
	for (std::size_t i = 0; i < text.size();)
	{
		const auto first = static_cast<unsigned char>(text[i++]);
		int more = first < 0x80 ? 0 : first >= 0xC2 && first < 0xE0 ? 1 : first >= 0xE0 && first < 0xF0 ? 2 : first >= 0xF0 && first < 0xF5 ? 3 : -1;
		char32_t c = more <= 0 ? first : first & (0x3F >> more);
		bool valid = more >= 0;
		for (; valid && more > 0; --more)
		{
			valid = i < text.size() && (static_cast<unsigned char>(text[i]) & 0xC0) == 0x80;
			if (valid)
				c = (c << 6) | (static_cast<unsigned char>(text[i++]) & 0x3F);
		}
		result.push_back(valid ? c : U'\uFFFD');
	}
	return result;
}

std::string toUtf8(char32_t c)
{
	if (c < 0x80)
		return { static_cast<char>(c) };
	if (c < 0x800)
		return { static_cast<char>(0xC0 | (c >> 6)), static_cast<char>(0x80 | (c & 0x3F)) };
	if (c < 0x10000)
		return { static_cast<char>(0xE0 | (c >> 12)), static_cast<char>(0x80 | ((c >> 6) & 0x3F)), static_cast<char>(0x80 | (c & 0x3F)) };
	return { static_cast<char>(0xF0 | (c >> 18)), static_cast<char>(0x80 | ((c >> 12) & 0x3F)),
		static_cast<char>(0x80 | ((c >> 6) & 0x3F)), static_cast<char>(0x80 | (c & 0x3F)) };
}

std::string toUtf8(std::u32string_view text)
{
	std::string result;
	for (char32_t c : text)
		result += toUtf8(c);
	return result;
}

std::string lowerCase(std::string_view text)
{
	std::string result(text);
	for (char& c : result)
		if (c >= 'A' && c <= 'Z')
			c = static_cast<char>(c - 'A' + 'a');
	return result;
}

bool sameName(std::string_view a, std::string_view b) { return a.size() == b.size() && lowerCase(a) == lowerCase(b); }

bool isSpace(char32_t c) { return c == U' ' || c == U'\t' || c == U'\u3000'; }
bool isLineBreak(char32_t c) { return c == U'\n'; }

bool mayBreakBetween(char32_t left, char32_t right)
{
	if (isSpace(right) || isLineBreak(right))
		return false;   // spaces stay at the end of the line, where they are not seen
	if (isSpace(left))
		return true;
	if (left == noBreakSpace || right == noBreakSpace)
		return false;
	return (isEastAsian(left) || isEastAsian(right)) && !contains(mayNotStartLine, right) && !contains(mayNotEndLine, left);
}

bool isClosingMark(char32_t c) { return contains(closingMarks, c); }
bool endsSentence(char32_t c) { return contains(U".!?\u2026", c); }
bool endsSentenceAlone(char32_t c) { return contains(U"\u3002\uFF01\uFF1F", c); }

}
