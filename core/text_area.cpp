#include "text_area.h"
#include "effects.h"
#include "painter.h"
#include "unicode.h"
#include <cstdlib>

namespace pixeltext
{

namespace
{

bool needsNewLayout(const AreaSettings& a, const AreaSettings& b)
{
	return a.width != b.width || a.height != b.height || a.fit != b.fit || a.textSize != b.textSize || a.font != b.font
		|| a.rubyFont != b.rubyFont || a.padding != b.padding || a.lineSpacing != b.lineSpacing
		|| a.endPagesAtSentences != b.endPagesAtSentences;
}

// How much of the free space goes before the text. Half a pixel is rounded down.
int spaceBefore(Align align, int free) { return align == Align::Start ? 0 : align == Align::End ? free : floorDivide(free, 2); }

bool hasMovingLetters(const TaggedText& text) { return std::any_of(text.styles.begin(), text.styles.end(), moves); }

}

TextArea::TextArea(AreaSettings settings, const FontList& allFonts, Outbox& box)
	: set(withValidNumbers(std::move(settings))), fonts(allFonts), outbox(box), visible(set.visibleAtStart)
{
	useFonts();
	setText(set.defaultText);
}

// ---- Settings ----

std::shared_ptr<const Font> TextArea::findFont(const std::string& name)
{
	std::shared_ptr<const Font> found = name.empty() ? nullptr : fonts.find(name);
	if (!found && !name.empty())
		warn({ "The font " + name + " was not found" });
	return found;
}

void TextArea::useFonts()
{
	font = findFont(set.font);
	if (!font)
		font = Font::builtIn();
	rubyFont = findFont(set.rubyFont);
	shapes.clear();
	prepareSymbol();
}

void TextArea::prepareSymbol()
{
	symbol = parseTags(set.waitingSymbol);
	warn(symbol.warnings);
	if (!symbol.marks.empty() || !symbol.rubies.empty())
		warn({ "Only the tags color, size, wave and shake work in a waiting symbol" });
	symbol.marks.clear();
	LayoutOptions options;
	options.font = font.get();
	options.size = set.textSize;
	symbolLayout = layOut(symbol, options);
}

void TextArea::change(AreaSettings settings)
{
	settings = withValidNumbers(std::move(settings));
	if (settings == set)
		return;
	const bool fontChanged = settings.font != set.font || settings.rubyFont != set.rubyFont;
	const bool symbolChanged = settings.waitingSymbol != set.waitingSymbol || settings.textSize != set.textSize;
	const bool layoutChanged = needsNewLayout(settings, set);
	set = std::move(settings);
	if (fontChanged)
		useFonts();
	else if (symbolChanged)
		prepareSymbol();
	if (layoutChanged)
		playback.changeLayout(layOutText(playback.text(), playback.isTyped()));
	showTextAtOnce();
	sendEvents();
	drawAgain();
}

void TextArea::moveTo(int x, int y)
{
	AreaSettings moved = set;
	moved.x = x;
	moved.y = y;
	set = withValidNumbers(std::move(moved));
}

void TextArea::drawAgain()
{
	static unsigned last = 0;
	lookNumber = ++last;
}

// ---- Text ----

Layout TextArea::layOutText(const TaggedText& text, bool typed) const
{
	LayoutOptions options;
	options.font = font.get();
	options.rubyFont = rubyFont.get();
	options.size = set.textSize;
	options.lineSpacing = set.lineSpacing;
	if (set.fit != Fit::GrowWider)
		options.width = std::max(1, set.width - 2 * set.padding);
	if (set.fit == Fit::StayInside)
		options.height = std::max(1, set.height - 2 * set.padding);
	options.endPagesAtSentences = set.endPagesAtSentences && typed;
	return layOut(text, options);
}

void TextArea::setText(std::string_view text)
{
	const bool typed = set.letterByLetter && set.typingSpeed > 0 && !text.empty();
	const bool startsAgain = playback.hasEnded() || (typed && !visible);
	const bool isFirstText = lookNumber == 0;
	if (text == written && !startsAgain && !isFirstText)
		return;
	if (typed && !isFirstText)
		visible = true;
	written = text;
	TaggedText tagged = parseTags(written);
	Layout layout = layOutText(tagged, typed);
	warn(tagged.warnings);
	warn(layout.warnings);
	playback.start(std::move(tagged), std::move(layout), typed);
	textIsNew = true;
	showTextAtOnce();
	sendEvents();
	drawAgain();
}

// Text that does not appear letter by letter waits only for its text area to be shown
void TextArea::showTextAtOnce()
{
	if (visible && !playback.isTyped())
		playback.showAtOnce();
}

void TextArea::continueText()
{
	if (!visible || textIsNew)
		return;
	playback.continueText(set.transition);
	sendEvents();
	drawAgain();
}

void TextArea::show()
{
	visible = true;
	showTextAtOnce();
	sendEvents();
	drawAgain();
}

void TextArea::update()
{
	textIsNew = false;
	if (!visible)
		return;
	++frame;
	const int shownBefore = playback.shown();
	const bool waitedBefore = playback.isWaiting(), scrolledBefore = playback.scrollFramesLeft() > 0;
	playback.update(set.typingSpeed);
	sendEvents();
	const bool lettersMove = hasMovingLetters(playback.text()) || (playback.isWaiting() && hasMovingLetters(symbol));
	if (playback.shown() != shownBefore || playback.isWaiting() != waitedBefore || scrolledBefore || lettersMove)
		drawAgain();
}

void TextArea::sendEvents()
{
	for (PlaybackEvent& event : playback.takeEvents())
		outbox.events.push_back({ event.kind, set.name, std::move(event.call) });
}

void TextArea::warn(const std::vector<std::string>& messages)
{
	for (const std::string& message : messages)
		outbox.warnings.push_back("Text area \"" + set.name + "\": " + message);
}

int TextArea::visibleLetters() const
{
	const auto& placed = playback.layout().placed;
	return static_cast<int>(std::count(placed.begin() + playback.page().characters.begin, placed.begin() + playback.shown(), true));
}

std::string TextArea::lastLetter() const
{
	for (int i = playback.shown(); i > playback.page().characters.begin; --i)
		if (playback.layout().placed[i - 1])
			return toUtf8(playback.text().characters[i - 1].code);
	return {};
}

// ---- Place ----

Rect TextArea::area() const
{
	const Page& page = playback.page();
	const int width = set.fit == Fit::StayInside ? set.width : std::max(set.width, page.width + 2 * set.padding);
	const int height = set.fit == Fit::StayInside ? set.height : std::max(set.height, page.height + 2 * set.padding);
	const int left = set.x - spaceBefore(set.horizontal, width - set.width);
	const int top = set.y - spaceBefore(set.vertical, height - set.height);
	return { left, top, left + width, top + height };
}

Rect TextArea::inside() const { return grown(area(), -set.padding); }

int TextArea::pageTop() const { return inside().top + spaceBefore(set.vertical, inside().height() - playback.page().height); }

Rect TextArea::lineArea(const Line& line) const
{
	const Rect space = inside();
	const int left = space.left + spaceBefore(set.horizontal, space.width() - line.width), top = pageTop() + line.top;
	return { left, top, left + line.width, top + line.height };
}

int TextArea::lineTop(int line) const
{
	const Range& lines = playback.page().lines;
	if (lines.begin == lines.end)
		return pageTop();
	return lineArea(playback.layout().lines[lines.begin + std::clamp(line, 0, lines.end - lines.begin - 1)]).top;
}

// The waiting symbol stands in the bottom right corner, or directly after the last line when the line reaches that far
Point TextArea::symbolPlace() const
{
	const Page& own = symbolLayout.pages.front();
	const Rect space = inside();
	Point place{ space.right - own.width, space.bottom - own.height };
	const Range& lines = playback.page().lines;
	if (lines.begin == lines.end)
		return place;
	const Rect last = lineArea(playback.layout().lines[lines.end - 1]);
	if (last.right > place.x && last.bottom > place.y)
		place = { last.right, last.bottom - own.height };
	return place;
}

Rect TextArea::drawnArea() const
{
	Rect result = area();
	const Range& lines = playback.page().lines;
	for (int i = lines.begin; i < lines.end; ++i)
		result = around(result, lineArea(playback.layout().lines[i]));
	if (isWaiting())
	{
		const Point place = symbolPlace();
		const Page& own = symbolLayout.pages.front();
		result = around(result, { place.x, place.y, place.x + own.width, place.y + own.height });
	}
	int largest = set.textSize, moved = 0;
	for (const TaggedText* text : { &playback.text(), &symbol })
		for (const Style& style : text->styles)
		{
			largest = std::max(largest, style.size);
			moved = std::max(moved, style.waveHeight + style.shakeStrength);
		}
	const int sticksOut = std::max(font->overhang, rubyFont ? rubyFont->overhang : 0) + (set.outline ? 1 : 0)
		+ std::max(std::abs(set.shadowX), std::abs(set.shadowY));
	return grown(result, ceilDivide(static_cast<std::int64_t>(sticksOut) * largest, 100) + moved + 1);
}

void TextArea::draw(Image& image, int left, int top)
{
	Painter painter{ image, set, *font, rubyFont.get(), shapes, frame };
	painter.clip = common({ 0, 0, image.width, image.height }, moved(drawnArea(), -left, -top));

	const Layout& layout = playback.layout();
	const Rect box = moved(area(), -left, -top);
	const bool cutOff = set.fit == Fit::StayInside && playback.page().height > inside().height();
	if (cutOff || playback.scrollFramesLeft() > 0)
	{
		painter.clip.top = std::max(painter.clip.top, box.top);
		painter.clip.bottom = std::min(painter.clip.bottom, box.bottom);
	}

	const Rect space = moved(inside(), -left, -top);
	const auto drawPage = [&](int number, int shown, int down)
	{
		const Page& page = layout.pages[number];
		const int pageTop = space.top + spaceBefore(set.vertical, space.height() - page.height) + down;
		for (int i = page.lines.begin; i < page.lines.end; ++i)
		{
			const Line& line = layout.lines[i];
			painter.add(playback.text(), layout, line, space.left + spaceBefore(set.horizontal, space.width() - line.width), pageTop, shown);
		}
	};
	if (const int framesLeft = playback.scrollFramesLeft(); framesLeft > 0)
	{
		const int below = box.height() * framesLeft / Playback::scrollFrames;
		drawPage(playback.pageNumber() - 1, layout.pages[playback.pageNumber() - 1].characters.end, below - box.height());
		drawPage(playback.pageNumber(), playback.shownAfterScroll(), below);
	}
	else
		drawPage(playback.pageNumber(), playback.shown(), 0);
	painter.paint();

	if (isWaiting() && !symbol.characters.empty())
	{
		const Point place = symbolPlace();
		painter.clip = { 0, 0, image.width, image.height };
		for (const Line& line : symbolLayout.lines)
			painter.add(symbol, symbolLayout, line, place.x - left, place.y - top, line.characters.end);
		painter.paint();
	}
}

}
