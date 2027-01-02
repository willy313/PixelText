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
	return a.width != b.width || a.height != b.height || a.autoSize != b.autoSize || a.textSize != b.textSize || a.font != b.font
		|| a.rubyFont != b.rubyFont || a.padding != b.padding || a.lineSpacing != b.lineSpacing
		|| a.endPagesAtSentences != b.endPagesAtSentences;
}

// How much of the free space goes before the text. Half a pixel is rounded down.
int spaceBefore(Align align, int free) { return align == Align::Start ? 0 : align == Align::End ? free : floorDivide(free, 2); }

bool hasButtons(const TaggedText& text)
{
	return std::any_of(text.pictures.begin(), text.pictures.end(), [](const PictureTag& tag) { return tag.kind == PictureTag::Button; });
}

bool hasMovingLetters(const TaggedText& text) { return std::any_of(text.styles.begin(), text.styles.end(), moves); }

}

TextArea::TextArea(AreaSettings settings, const Kit& sharedKit, Outbox& box)
	: set(withValidNumbers(std::move(settings))), kit(sharedKit), outbox(box), visible(set.shownAtStart)
{
	useFonts();
	setText(set.text);
}

// ---- Settings ----

std::shared_ptr<const Font> TextArea::findFont(const std::string& name)
{
	std::shared_ptr<const Font> found = name.empty() ? nullptr : kit.fonts.find(name);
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
		warn({ "The tags wait, call and ruby do nothing in a waiting symbol" });
	symbol.marks.clear();
	LayoutOptions options;
	options.font = font.get();
	options.kit = &kit;
	options.size = set.textSize;
	symbolLayout = layOut(symbol, options);
	warn(symbolLayout.warnings);
}

void TextArea::change(AreaSettings settings)
{
	std::vector<std::string> corrected;
	settings = withValidNumbers(std::move(settings), &corrected);
	warn(corrected);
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
		layOutAgain();
	showTextAtOnce();
	sendEvents();
	drawAgain();
}

void TextArea::useNewButtons()
{
	if (!hasButtons(symbol) && !hasButtons(playback.text()))
		return;
	prepareSymbol();
	layOutAgain();
	showTextAtOnce();
	sendEvents();
	drawAgain();
}

void TextArea::moveTo(int x, int y)
{
	AreaSettings moved = set;
	moved.x = x;
	moved.y = y;
	std::vector<std::string> corrected;
	set = withValidNumbers(std::move(moved), &corrected);
	warn(corrected);
}

void TextArea::drawAgain()
{
	static unsigned last = 0;
	lookNumber = ++last;
}

// ---- Text ----

Layout TextArea::layOutText(const TaggedText& text, bool typed)
{
	LayoutOptions options;
	options.font = font.get();
	options.rubyFont = rubyFont.get();
	options.kit = &kit;
	options.size = set.textSize;
	options.lineSpacing = set.lineSpacing;
	if (set.autoSize != AutoSize::Width)
		options.width = std::max(1, set.width - 2 * set.padding);
	if (set.autoSize == AutoSize::Off)
		options.height = std::max(1, set.height - 2 * set.padding);
	options.endPagesAtSentences = set.endPagesAtSentences && typed;
	Layout layout = layOut(text, options);
	warn(layout.warnings);
	return layout;
}

void TextArea::layOutAgain() { playback.changeLayout(layOutText(playback.text(), playback.isTyped())); }

void TextArea::setText(std::string_view text)
{
	const bool typed = set.typingSpeed > 0 && !text.empty();
	const bool startsAgain = playback.hasEnded() || (typed && !visible);
	const bool isFirstText = lookNumber == 0;
	if (text == written && !startsAgain && !isFirstText)
		return;
	if (typed && !isFirstText)
		visible = true;
	noticeRestart();
	written = text;
	TaggedText tagged = parseTags(written);
	warn(tagged.warnings);
	Layout layout = layOutText(tagged, typed);
	playback.start(std::move(tagged), std::move(layout), typed);
	textIsNew = true;
	showTextAtOnce();
	sendEvents();
	drawAgain();
}

// A game that sets another text in every frame never gets past the first letters, which looks like a fault of the extension
void TextArea::noticeRestart()
{
	constexpr int soon = 10, often = 10;
	if (framesWithText == 0)
		return;                             // several texts in one frame: only the last one counts
	restarts = playback.isTyping() && framesWithText <= soon ? restarts + 1 : 0;
	framesWithText = 0;
	if (restarts == often)
		warn({ "Its text is replaced again and again before it is typed out. For text that changes all the time, set the typing speed to 0" });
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
	playback.continueText(set.pageScroll);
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
	++framesWithText;
	if (!visible)
		return;
	++frame;
	const int shownBefore = playback.shown();
	const bool waitedBefore = playback.isWaiting(), scrolledBefore = playback.isScrolling();
	playback.update(set.typingSpeed);
	sendEvents();
	const bool lettersMove = hasMovingLetters(playback.text()) || (playback.isWaiting() && hasMovingLetters(symbol));
	if (playback.shown() != shownBefore || playback.isWaiting() != waitedBefore || scrolledBefore || lettersMove || picturesMove())
		drawAgain();
}

// Whether an animated picture has got to another frame since the last time
bool TextArea::picturesMove()
{
	const auto movesIn = [&](const Layout& layout)
	{
		return std::any_of(layout.pictures.begin(), layout.pictures.end(),
			[&](const auto& picture) { return picture && picture->frameAt(pictureTime) != picture->frameAt(kit.time); });
	};
	const bool result = movesIn(playback.layout()) || (playback.isWaiting() && movesIn(symbolLayout));
	pictureTime = kit.time;
	return result;
}

void TextArea::sendEvents()
{
	for (PlaybackEvent& event : playback.takeEvents())
		outbox.events.push_back({ event.kind, set.name, std::move(event.call) });
}

void TextArea::warn(const std::vector<std::string>& messages)
{
	for (const std::string& message : messages)
		outbox.warn("Text area \"" + set.name + "\": " + message);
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
		{
			const Character& last = playback.text().characters[i - 1];
			return last.picture >= 0 ? std::string() : toUtf8(last.code == noBreakSpace ? U' ' : last.code);
		}
	return {};
}

// ---- Place ----

Rect TextArea::area() const
{
	const Page& page = playback.page();
	const bool grows = set.autoSize != AutoSize::Off;
	const int width = grows ? std::max(set.width, page.width + 2 * set.padding) : set.width;
	const int height = grows ? std::max(set.height, page.height + 2 * set.padding) : set.height;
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

// The last line of the page with visible letters, up to the last one of them
Rect TextArea::lastShownLine() const
{
	const Layout& layout = playback.layout();
	const Range& lines = playback.page().lines;
	if (lines.begin == lines.end)
		return lineArea(Line{});
	int last = lines.end - 1;
	while (last > lines.begin && layout.lines[last].characters.begin >= playback.shown())
		--last;
	const Line& line = layout.lines[last];
	Rect result = lineArea(line);
	for (int i = line.letters.begin; i < line.letters.end; ++i)
		if (layout.letters[i].character >= playback.shown())
		{
			result.right = result.left + layout.letters[i].x;
			break;
		}
	return result;
}

Rect TextArea::symbolArea() const
{
	const int width = symbolLayout.pages.front().width, height = symbolLayout.pages.front().height;
	const auto at = [&](int x, int y) { return Rect{ x, y, x + width, y + height }; };
	const Rect space = inside(), text = lastShownLine();
	if (set.symbolPosition == SymbolPosition::AfterText)
		return at(text.right + set.symbolX, text.bottom - height + set.symbolY);

	const Align align = set.symbolPosition == SymbolPosition::BottomLeft ? Align::Start
		: set.symbolPosition == SymbolPosition::BottomCenter ? Align::Middle : Align::End;
	return at(space.left + spaceBefore(align, space.width() - width) + set.symbolX, space.bottom - height + set.symbolY);
}

Rect TextArea::drawnArea() const
{
	Rect result = area();
	const Range& lines = playback.page().lines;
	for (int i = lines.begin; i < lines.end; ++i)
		result = around(result, lineArea(playback.layout().lines[i]));
	if (isWaiting())
		result = around(result, symbolArea());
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
	Painter painter{ image, set, *font, rubyFont.get(), shapes, frame, kit.time };
	painter.clip = common({ 0, 0, image.width, image.height }, moved(drawnArea(), -left, -top));

	const Layout& layout = playback.layout();
	const Rect box = moved(area(), -left, -top);
	const bool cutOff = set.autoSize == AutoSize::Off && playback.page().height > inside().height();
	if (cutOff || playback.isScrolling())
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
	if (playback.isScrolling())
	{
		const int below = playback.leftToScroll(box.height());
		drawPage(playback.pageNumber() - 1, layout.pages[playback.pageNumber() - 1].characters.end, below - box.height());
		drawPage(playback.pageNumber(), playback.shownAfterScroll(), below);
	}
	else
		drawPage(playback.pageNumber(), playback.shown(), 0);
	painter.paint();

	if (isWaiting() && !symbol.characters.empty())
	{
		const Rect place = symbolArea();
		painter.clip = { 0, 0, image.width, image.height };
		for (const Line& line : symbolLayout.lines)
			painter.add(symbol, symbolLayout, line, place.left - left, place.top - top, line.characters.end);
		painter.paint();
	}
}

}
