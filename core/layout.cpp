#include "layout.h"
#include "unicode.h"
#include <algorithm>

namespace pixeltext
{

int Layout::pageWith(int character) const
{
	const auto after = std::upper_bound(pages.begin(), pages.end(), character,
		[](int index, const Page& page) { return index < page.characters.begin; });
	return std::max(0, static_cast<int>(after - pages.begin()) - 1);
}

namespace
{

// Widths are added up in hundredths of a pixel, so that letters of size 1.5 stay evenly spaced
int toPixels(std::int64_t hundredths) { return floorDivide(hundredths + 50, 100); }

class LayoutBuilder
{
public:
	LayoutBuilder(const TaggedText& source, const LayoutOptions& chosen) : text(source), options(chosen) {}

	Layout build()
	{
		layout.placed.assign(text.characters.size(), false);
		findPictures();
		findMissingLetters();
		do
			addPage();
		while (next < count());
		for (const Line& line : layout.lines)
			std::fill(layout.placed.begin() + line.characters.begin, layout.placed.begin() + line.characters.end, true);
		return std::move(layout);
	}

private:
	int count() const { return static_cast<int>(text.characters.size()); }
	char32_t code(int index) const { return text.characters[index].code; }
	bool endsLine(int index) const { return code(index) == U'\n' || code(index) == pageEnd; }
	int sizeOf(int index) const
	{
		const int size = text.styles[text.characters[index].style].size;
		return size > 0 ? size : options.size;
	}

	const Picture* picture(int index) const
	{
		const int number = text.characters[index].picture;
		return number >= 0 ? layout.pictures[number].get() : nullptr;
	}
	Glyph glyph(int index) const { return picture(index) ? asGlyph(*picture(index), *options.font) : options.font->glyph(code(index)); }

	void findPictures()
	{
		for (const PictureTag& tag : text.pictures)
		{
			layout.pictures.push_back(options.kit ? options.kit->picture(tag) : nullptr);
			if (options.kit && !layout.pictures.back())
				warn(options.kit->whyMissing(tag));
		}
	}

	// The letters that will be hollow boxes, because the font does not have them
	void findMissingLetters()
	{
		std::u32string letters, rubyLetters;
		for (int i = 0; i < count(); ++i)
			if (!endsLine(i) && text.characters[i].picture < 0)
				letters += code(i);
		for (const std::u32string& ruby : text.rubies)
			rubyLetters += ruby;
		warnAboutMissing(options.font, letters);
		warnAboutMissing(options.rubyFont, rubyLetters);
	}
	void warnAboutMissing(const Font* font, const std::u32string& letters)
	{
		if (!font)
			return;
		constexpr std::size_t mostListed = 20;
		std::u32string missing;
		for (char32_t letter : letters)
			if (missing.size() < mostListed && missing.find(letter) == missing.npos && font->glyph(letter).missing)
				missing += letter;
		std::string list;
		for (char32_t letter : missing)
			list += " " + toUtf8(letter);
		if (!missing.empty())
			warn((font == Font::builtIn().get() ? "The built-in font" : "The font " + font->name) + " does not have:" + list);
	}

	// ---- Blocks: a single character, or a ruby group, which never splits ----

	int blockEnd(int begin) const
	{
		const int ruby = text.characters[begin].ruby;
		int end = begin + 1;
		while (ruby >= 0 && end < count() && text.characters[end].ruby == ruby)
			++end;
		return end;
	}
	std::int64_t baseWidth(int begin, int end) const
	{
		std::int64_t width = 0;
		for (int i = begin; i < end; ++i)
			width += static_cast<std::int64_t>(glyph(i).advance) * sizeOf(i);
		return width;
	}
	std::int64_t rubyWidth(int begin) const
	{
		const int ruby = text.characters[begin].ruby;
		std::int64_t width = 0;
		if (ruby >= 0 && options.rubyFont)
			for (char32_t letter : text.rubies[ruby])
				width += static_cast<std::int64_t>(options.rubyFont->glyph(letter).advance) * sizeOf(begin);
		return width;
	}
	std::int64_t blockWidth(int begin) const { return std::max(baseWidth(begin, blockEnd(begin)), rubyWidth(begin)); }

	// ---- Lines ----

	struct LineBreak
	{
		int end;     // after the last character of the line
		int next;    // where the next line starts
	};

	LineBreak findLineBreak(int begin) const
	{
		std::int64_t width = 0;
		int allowed = -1;
		for (int i = begin; i < count(); i = blockEnd(i))
		{
			if (endsLine(i))
				return { i, i + 1 };
			if (i > begin && mayBreakBetween(code(i - 1), code(i)))
				allowed = i;
			width += blockWidth(i);
			const bool tooWide = options.width > 0 && width > static_cast<std::int64_t>(options.width) * 100;
			if (tooWide && i > begin && !isSpace(code(i)))
			{
				const int breakAt = allowed >= 0 ? allowed : i;
				return { withoutSpacesAtEnd(begin, breakAt), breakAt };
			}
		}
		return { count(), count() };
	}

	int withoutSpacesAtEnd(int begin, int end) const
	{
		while (end > begin && isSpace(code(end - 1)) && text.characters[end - 1].ruby < 0)
			--end;
		return end;
	}

	// Places the characters on a new line. The top of the line and the baselines are still measured from the line itself.
	Line placeLine(int begin, int end)
	{
		Line line;
		line.characters = { begin, end };
		line.letters.begin = static_cast<int>(layout.letters.size());
		line.rubyLetters.begin = static_cast<int>(layout.rubyLetters.size());

		std::int64_t pen = 0, above = 0, below = 0;
		const auto makeRoom = [&](int size)
		{
			above = std::max(above, static_cast<std::int64_t>(options.font->ascent) * size);
			below = std::max(below, static_cast<std::int64_t>(options.font->lineHeight - options.font->ascent) * size);
		};
		// Large letters and pictures only take the room that they fill, or the lines would be far apart
		const auto makeRoomForInk = [&](const Glyph& glyph, int size)
		{
			if (glyph.height == 0)
				return;
			above = std::max(above, static_cast<std::int64_t>(options.font->ascent - glyph.offsetY) * size);
			below = std::max(below, static_cast<std::int64_t>(glyph.offsetY + glyph.height - options.font->ascent) * size);
		};
		for (int block = begin; block < end;)
		{
			const int after = std::min(blockEnd(block), end);
			const std::int64_t base = baseWidth(block, after), ruby = rubyWidth(block), width = std::max(base, ruby);
			std::int64_t x = pen + (width - base) / 2;
			for (int i = block; i < after; ++i)
			{
				const Glyph letter = glyph(i);
				const int size = sizeOf(i);
				layout.letters.push_back({ code(i), i, size, toPixels(x), 0, picture(i) });
				x += static_cast<std::int64_t>(letter.advance) * size;
				makeRoom(std::min(size, options.size));
				if (size > options.size || picture(i))
					makeRoomForInk(letter, size);
			}
			if (ruby > 0)
				above = std::max(above, placeRuby(block, pen + (width - ruby) / 2));
			pen += width;
			block = after;
		}
		if (begin == end)   // an empty line is as high as a letter would be there
			makeRoom(begin < count() ? std::min(sizeOf(begin), options.size) : options.size);

		line.letters.end = static_cast<int>(layout.letters.size());
		line.rubyLetters.end = static_cast<int>(layout.rubyLetters.size());
		line.width = ceilDivide(pen, 100);
		const int baseline = ceilDivide(above, 100);
		line.height = std::max(1, baseline + ceilDivide(below, 100));
		moveLetters(line, baseline);
		return line;
	}

	// The small text stands directly on the letters below it. Returns how far it reaches above the baseline.
	std::int64_t placeRuby(int block, std::int64_t x)
	{
		const int size = sizeOf(block);
		const Font& font = *options.rubyFont;
		const std::int64_t letterTop = static_cast<std::int64_t>(options.font->ascent) * size;
		const int baseline = -toPixels(letterTop + static_cast<std::int64_t>(font.lineHeight - font.ascent) * size);
		for (char32_t letter : text.rubies[text.characters[block].ruby])
		{
			layout.rubyLetters.push_back({ letter, block, size, toPixels(x), baseline, nullptr });
			x += static_cast<std::int64_t>(font.glyph(letter).advance) * size;
		}
		return letterTop + static_cast<std::int64_t>(font.lineHeight) * size;
	}

	void moveLetters(const Line& line, int down)
	{
		for (int i = line.letters.begin; i < line.letters.end; ++i)
			layout.letters[i].baseline += down;
		for (int i = line.rubyLetters.begin; i < line.rubyLetters.end; ++i)
			layout.rubyLetters[i].baseline += down;
	}

	void removeLastLine()
	{
		layout.letters.resize(layout.lines.back().letters.begin);
		layout.rubyLetters.resize(layout.lines.back().rubyLetters.begin);
		layout.lines.pop_back();
	}

	// ---- Pages ----

	bool hasPages() const { return options.height > 0; }

	void addPage()
	{
		page = Page{};
		page.characters.begin = next;
		page.lines.begin = static_cast<int>(layout.lines.size());
		while (next < count())
		{
			const LineBreak found = findLineBreak(next);
			if (!addLine(found.end))
			{
				endFullPage();
				return;
			}
			next = found.next;
			if (found.end < count() && code(found.end) == pageEnd)
			{
				if (hasPages())
				{
					finishPage(found.end);
					return;
				}
				warn("[page] works as a line break in a text area with auto size");
			}
		}
		finishPage(next);
	}

	// False when the line does not fit on the page any more. The first line of a page is always added.
	bool addLine(int end)
	{
		Line line = placeLine(next, end);
		const bool first = pageIsEmpty();
		line.top = first ? 0 : layout.lines.back().top + layout.lines.back().height + options.lineSpacing;
		moveLetters(line, line.top);
		layout.lines.push_back(line);
		const bool fits = !hasPages() || line.top + line.height <= options.height;
		if (!fits && first)
			warn("A line is higher than its text area, so it is cut off");
		if (!fits && !first)
			removeLastLine();
		return fits || first;
	}

	bool pageIsEmpty() const { return page.lines.begin == static_cast<int>(layout.lines.size()); }

	void finishPage(int end)
	{
		page.characters.end = end;
		page.lines.end = static_cast<int>(layout.lines.size());
		for (int i = page.lines.begin; i < page.lines.end; ++i)
		{
			page.width = std::max(page.width, layout.lines[i].width);
			page.height = std::max(page.height, layout.lines[i].top + layout.lines[i].height);
		}
		layout.pages.push_back(page);
	}

	void endFullPage()
	{
		if (options.endPagesAtSentences)
			endAtSentence();
		skipBreaks();
		const bool written = next < count() && code(next) == pageEnd;
		finishPage(next);
		if (written)
			++next;
	}

	// Ends the page after the last sentence that ends in the last third of its lines, so that the next one is not cut in half
	void endAtSentence()
	{
		const int lineCount = static_cast<int>(layout.lines.size()) - page.lines.begin;
		const int lastThird = (lineCount + 2) / 3;
		const int first = layout.lines[layout.lines.size() - lastThird].characters.begin;
		int end = layout.lines.back().characters.end;
		while (end > first && !sentenceEndsBefore(end))
			--end;
		if (end == first)
			return;
		while (layout.lines.back().characters.begin >= end)
			removeLastLine();
		next = layout.lines.back().characters.begin;
		removeLastLine();
		addLine(end);
		next = end;
	}

	bool sentenceEndsBefore(int index) const
	{
		if (index < count() && (isClosingMark(code(index)) || endsSentence(code(index)) || endsSentenceAlone(code(index)) || code(index) == noBreakSpace))
			return false;   // these still belong to the sentence
		int last = index - 1;
		while (last > 0 && isClosingMark(code(last)))
			--last;
		const bool breakFollows = index == count() || isSpace(code(index)) || endsLine(index);
		return endsSentenceAlone(code(last)) || (endsSentence(code(last)) && breakFollows);
	}

	// A page that starts by itself does not start with empty lines, nor with the space after the last sentence
	void skipBreaks()
	{
		int i = next, afterBreak = next;
		while (i < count() && (isSpace(code(i)) || code(i) == U'\n'))
			if (code(i++) == U'\n')
				afterBreak = i;
		next = afterBreak > next ? afterBreak : i;
	}

	void warn(const std::string& message)
	{
		if (std::find(layout.warnings.begin(), layout.warnings.end(), message) == layout.warnings.end())
			layout.warnings.push_back(message);
	}

	const TaggedText& text;
	const LayoutOptions& options;
	Layout layout;
	Page page;      // the page that is being filled
	int next = 0;   // the first character that is not on a page yet
};

}

Layout layOut(const TaggedText& text, const LayoutOptions& options) { return LayoutBuilder(text, options).build(); }

}
