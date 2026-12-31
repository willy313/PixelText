// Places the characters of a text on lines and pages (docs/spec.md, 3.2 and 3.3).
#pragma once
#include "kit.h"

namespace pixeltext
{

struct LayoutOptions
{
	const Font* font = nullptr;
	const Font* rubyFont = nullptr;     // null: ruby text is not shown
	const Kit* kit = nullptr;           // for the pictures; null: there are none
	int size = 100;                     // hundredths
	int width = 0;                      // lines wrap at this width; 0 = never by themselves
	int height = 0;                     // pages are this high; 0 = everything on one page
	int lineSpacing = 0;
	bool endPagesAtSentences = false;
};

struct PlacedLetter
{
	char32_t code;
	int character;                      // index in the text; a ruby letter has that of the first letter below it
	int size;                           // hundredths
	int x;                              // from the left end of its line
	int baseline;                       // from the top of its page
	const Picture* picture = nullptr;   // shown instead of the letter; it belongs to Layout::pictures
};

// A range of characters or letters: the first one, and the one after the last
struct Range
{
	int begin = 0, end = 0;
};

struct Line
{
	Range characters;                   // without the spaces and the line break at its end
	Range letters, rubyLetters;         // in Layout
	int top = 0;                        // from the top of its page
	int width = 0, height = 0;
};

struct Page
{
	Range characters;                   // everything up to where the next page starts, or up to a [page] tag
	Range lines;                        // in Layout
	int width = 0, height = 0;
};

struct Layout
{
	std::vector<PlacedLetter> letters, rubyLetters;
	std::vector<Line> lines;
	std::vector<Page> pages;            // at least one
	std::vector<bool> placed;           // for each character: false for line breaks and spaces dropped at a break
	std::vector<std::shared_ptr<const Picture>> pictures;   // for each picture of the text; null: it was not found
	std::vector<std::string> warnings;

	int pageWith(int character) const;
};

Layout layOut(const TaggedText& text, const LayoutOptions& options);

}
