// Turns a text with [tags] into characters, their styles, and the marks between them (docs/spec.md, 3.1).
#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace pixeltext
{

constexpr int smallestSize = 50, largestSize = 3200;   // text sizes are stored in hundredths: 150 is size 1.5
constexpr char32_t pageEnd = U'\f';                    // stands for a [page] tag among the characters
constexpr char32_t pictureCode = 0xFFFF;               // stands for a picture. No font has it, so a missing one is a hollow box

// What the tags around a character say. The first values mean: as the text area is set.
struct Style
{
	int size = 0;                           // hundredths
	int color = -1;                         // 0xRRGGBB
	int speed = -1;                         // hundredths of a frame per letter
	int waveHeight = 0, wavePeriod = 1;     // pixels, frames
	int shakeStrength = 0, shakeInterval = 1;
};

struct Character
{
	char32_t code;                          // a letter, a space, '\n' pageEnd or pictureCode
	int style;                              // index in TaggedText::styles
	int ruby;                               // index in TaggedText::rubies, or -1
	int picture;                            // index in TaggedText::pictures, or -1
};

// A tag that shows a picture: [icon=coin] or [button=jump]
struct PictureTag
{
	enum Kind { Icon, Button } kind;
	std::string name;
};

// A tag that does something when the text gets to it.
struct Mark
{
	enum Kind { Wait, Pause, Call } kind;   // [wait], [wait=30], [call=name]
	int position;                           // it stands before the character with this index
	int frames = 0;                         // for Pause
	std::string name;                       // for Call
};

struct TaggedText
{
	std::vector<Character> characters;
	std::vector<Style> styles{ Style{} };
	std::vector<std::u32string> rubies;     // the small text of each ruby group
	std::vector<PictureTag> pictures;       // in the order they stand in the text
	std::vector<Mark> marks;                // in the order they stand in the text
	std::vector<std::string> warnings;      // tags that were not understood
};

TaggedText parseTags(std::string_view utf8);

// The text with its tags turned off, so that a name typed by the player shows as typed.
std::string withoutTags(std::string_view utf8);

// "1.5" becomes 150. False when it is not a number from 0 to 1,000,000.
bool readHundredths(std::string_view text, int& value);

}
