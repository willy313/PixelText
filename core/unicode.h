// Text as Unicode characters, and what the layout needs to know about them.
#pragma once
#include <string>
#include <string_view>

namespace pixeltext
{

std::u32string fromUtf8(std::string_view text);   // damaged bytes become U+FFFD
std::string toUtf8(std::u32string_view text);
std::string toUtf8(char32_t character);

std::string lowerCase(std::string_view text);     // a-z only; other letters keep their case
bool sameName(std::string_view a, std::string_view b);

constexpr char32_t noBreakSpace = U'\u00A0';      // looks like a space, but the text does not break there

bool isSpace(char32_t c);                         // a space where a line may break
bool isLineBreak(char32_t c);

// Whether a line may end after `left` and go on with `right`.
bool mayBreakBetween(char32_t left, char32_t right);

bool isClosingMark(char32_t c);                   // quotes and brackets that belong to the sentence before them
bool endsSentence(char32_t c);                    // . ! ? and ... , when a space or line break follows
bool endsSentenceAlone(char32_t c);               // the full-width ones, which need no space after them

}
