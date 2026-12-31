#include "../core/effects.h"
#include "helpers.h"

// The image as text: '.' is see-through, 'T' the text color, 'O' the outline, 'S' the shadow and '?' anything else
static std::string picture(const Image& image, Rect part)
{
	std::string result;
	for (int y = part.top; y < part.bottom; ++y)
	{
		for (int x = part.left; x < part.right; ++x)
		{
			const std::uint32_t pixel = image.pixels[static_cast<std::size_t>(y) * image.width + x];
			result += pixel == 0 ? '.' : pixel == 0xFFFFFFFF ? 'T' : pixel == 0xFF0000FF ? 'O' : pixel == 0xFF00FF00 ? 'S' : '?';
		}
		result += '\n';
	}
	return result;
}

// The smallest part of the image that is not see-through
static Rect ink(const Image& image)
{
	Rect result{ image.width, image.height, 0, 0 };
	for (int y = 0; y < image.height; ++y)
		for (int x = 0; x < image.width; ++x)
			if (image.pixels[static_cast<std::size_t>(y) * image.width + x])
				result = around(result, { x, y, x + 1, y + 1 });
	return result;
}

static const std::shared_ptr<const Font>& dotFont()
{
	static std::string error;
	static const auto font = Font::read(makeFontFile("Dot", 4, 4, 3, { { U'.', { "#" }, 2, 2 }, { U'c', { "##", "#." }, 1, 3 } }), error);
	return font;
}

static AreaList& listWithDot()
{
	static AreaList list([]
	{
		Project project;
		project.kit.fonts.add(dotFont());
		AreaSettings& s = project.areas.front();
		s.font = "Dot";
		s.typingSpeed = 0;
		return project;
	}());
	return list;
}

static std::string drawDot(std::string_view text, const std::function<void(AreaSettings&)>& setUp)
{
	TextArea& area = *listWithDot().all().front();
	AreaSettings settings;
	settings.font = "Dot";
	settings.typingSpeed = 0;
	settings.outline = false;
	setUp(settings);
	area.change(settings);
	area.setText(text);
	const Rect r = area.drawnArea();
	Image image(r.width(), r.height());
	area.draw(image, r.left, r.top);
	return picture(image, ink(image));
}

TEST("A whole text size gives sharp blocks")
{
	CHECK_EQUAL(drawDot("c", [](AreaSettings&) {}), "TT\nT.\n");
	CHECK_EQUAL(drawDot("c", [](AreaSettings& s) { s.textSize = 200; }), "TTTT\nTTTT\nTT..\nTT..\n");
}

TEST("Sizes in between cover pixels in part")
{
	const Font& font = *dotFont();
	ShapeCache shapes;
	const Shape& shape = shapes.get(font, U'c', 150, false);
	CHECK_EQUAL(shape.width, 3);
	CHECK_EQUAL(shape.height, 3);
	const std::vector<int> expected = { 255, 255, 255, 255, 191, 128, 255, 128, 0 };
	CHECK(std::equal(shape.cover.begin(), shape.cover.end(), expected.begin(), expected.end()));
	CHECK_EQUAL(static_cast<int>(shapes.get(font, U'.', 75, false).cover[0]), 143);
}

TEST("The outline goes around the letter and its corners, the shadow lies below both")
{
	CHECK_EQUAL(drawDot(".", [](AreaSettings& s) { s.outline = true; s.outlineColor = 0x0000FF; }), "OOO\nOTO\nOOO\n");
	CHECK_EQUAL(drawDot(".", [](AreaSettings& s) { s.shadowX = 1; s.shadowY = 1; s.shadowColor = 0x00FF00; }), "T.\n.S\n");
	CHECK_EQUAL(drawDot(".", [](AreaSettings& s) { s.outline = true; s.outlineColor = 0x0000FF; s.shadowX = 1; s.shadowColor = 0x00FF00; }), "OOOS\nOTOS\nOOOS\n");
	CHECK_EQUAL(drawDot("..", [](AreaSettings& s) { s.outline = true; s.outlineColor = 0x0000FF; }), "OOOOO\nOTOTO\nOOOOO\n");
}

TEST("A missing letter is a hollow box")
{
	const std::string box = drawDot("x", [](AreaSettings& s) { s.textSize = 100; });
	CHECK_EQUAL(box, "TTT\nT.T\nTTT\n");
}

TEST("Color tags and half see-through pixels")
{
	Image image(1, 1);
	image.blend(0, 0, 0xFF0000, 128);
	CHECK_EQUAL(image.pixels[0], 0x80800000u);
	CHECK_EQUAL(straightAlpha(image.pixels[0]), 0x80FF0000u);
	image.blend(0, 0, 0x0000FF, 128);
	CHECK_EQUAL(image.pixels[0], 0xC0400080u);
}

TEST("With auto size, the area grows in the direction of its alignment")
{
	Stage stage([](AreaSettings& s) { s.x = 100; s.y = 50; s.width = 40; s.height = 10; s.autoSize = AutoSize::Width; s.typingSpeed = 0; });
	stage.area.setText("abc");
	CHECK_EQUAL(stage.box(), "100,50 40x10");
	stage.area.setText("abcdefg\nhi");
	CHECK_EQUAL(stage.box(), "100,50 70x20");
	stage.change([](AreaSettings& s) { s.horizontal = Align::Middle; s.vertical = Align::Middle; });
	CHECK_EQUAL(stage.box(), "85,45 70x20");
	stage.change([](AreaSettings& s) { s.horizontal = Align::End; s.vertical = Align::End; });
	CHECK_EQUAL(stage.box(), "70,40 70x20");
	stage.change([](AreaSettings& s) { s.padding = 5; });
	CHECK_EQUAL(stage.box(), "60,30 80x30");
	stage.area.setText("");
	CHECK_EQUAL(stage.box(), "100,50 40x10");
}

TEST("Auto size for the height wraps at the width")
{
	Stage stage([](AreaSettings& s) { s.width = 40; s.height = 10; s.autoSize = AutoSize::Height; });
	stage.area.setText("ab cd ef[page]g");
	CHECK_EQUAL(stage.lines(), "ab/cd/ef/g");
	CHECK_EQUAL(stage.box(), "0,0 40x40");         // the final size, before the first letter appears
	stage.area.setText("[size=6]a[/size]");
	CHECK_EQUAL(stage.box(), "0,0 60x50");         // 6 x 8 above the baseline, and the normal 2 below it
}

TEST("Lines are aligned inside the padding")
{
	Stage stage([](AreaSettings& s) { s.typingSpeed = 0; s.padding = 5; s.horizontal = Align::End; s.vertical = Align::End; s.height = 40; });
	stage.area.setText("abc\nd");
	CHECK_EQUAL(stage.area.lineTop(0), 15);
	CHECK_EQUAL(stage.area.lineTop(1), 25);
	CHECK_EQUAL(stage.area.lineTop(9), 25);
	const Rect r = stage.area.drawnArea();
	const Rect drawn = moved(ink(stage.draw()), r.left, r.top);
	CHECK_EQUAL(drawn.left, 65);
	CHECK_EQUAL(drawn.right, 94);
	CHECK_EQUAL(drawn.top, 15);
	CHECK_EQUAL(drawn.bottom, 33);
}

TEST("The waiting symbol is only there while the text waits, and changes nothing else")
{
	const auto symbol = [](AreaSettings& s) { s.waitingSymbol = "v"; };
	Stage with(symbol), without;
	for (Stage* stage : { &with, &without })
	{
		stage->area.setText("ab");
		stage->frames(1);
	}
	CHECK(with.draw().pixels == without.draw().pixels);
	with.frames(1), without.frames(1);
	CHECK_EQUAL(with.events(), without.events());
	CHECK_EQUAL(with.box(), without.box());
	Rect r = with.area.drawnArea();
	CHECK_EQUAL(moved(ink(with.draw()), r.left, r.top).right, 99);      // in the bottom right corner
	CHECK_EQUAL(moved(ink(with.draw()), r.left, r.top).bottom, 28);
	r = without.area.drawnArea();
	CHECK_EQUAL(moved(ink(without.draw()), r.left, r.top).right, 19);
	with.area.continueText(), without.area.continueText();
	CHECK(with.draw().pixels == without.draw().pixels);
}

TEST("The waiting symbol stays in its place, also when the text is there")
{
	Stage stage([](AreaSettings& s) { s.waitingSymbol = "v"; s.height = 10; });
	stage.area.setText("abcdefghij");
	stage.frames(20);
	const Rect r = stage.area.drawnArea();
	CHECK_EQUAL(moved(ink(stage.draw()), r.left, r.top).right, 99);
}

TEST("The waiting symbol stands where the user wants it")
{
	Stage stage([](AreaSettings& s) { s.waitingSymbol = "[color=#FF0000]v"; });
	stage.area.setText("abc[wait]defghij klm");
	stage.frames(3);
	const auto symbolAt = [&](SymbolPosition position, int x, int y)
	{
		stage.change([&](AreaSettings& s) { s.symbolPosition = position; s.symbolX = x; s.symbolY = y; });
		Image image = stage.draw();
		for (std::uint32_t& pixel : image.pixels)
			pixel = pixel == 0xFFFF0000u ? pixel : 0;
		const Rect r = stage.area.drawnArea(), symbol = moved(ink(image), r.left, r.top);
		return std::to_string(symbol.left) + "," + std::to_string(symbol.top);
	};
	CHECK_EQUAL(symbolAt(SymbolPosition::BottomLeft, 0, 0), "0,20");
	CHECK_EQUAL(symbolAt(SymbolPosition::BottomCenter, 0, 0), "45,20");
	CHECK_EQUAL(symbolAt(SymbolPosition::BottomRight, 0, 0), "90,20");
	CHECK_EQUAL(symbolAt(SymbolPosition::BottomRight, 25, 12), "115,32");  // outside the text area
	CHECK_EQUAL(symbolAt(SymbolPosition::AfterText, 0, 0), "30,0");        // of the letters that can be seen
	CHECK_EQUAL(symbolAt(SymbolPosition::AfterText, 2, -1), "32,-1");
	CHECK_EQUAL(symbolAt(SymbolPosition::BottomLeft, 5, -20), "5,0");      // on the text
	stage.area.continueText();
	stage.frames(20);
	CHECK_EQUAL(symbolAt(SymbolPosition::AfterText, 0, 0), "30,10");
}

TEST("Moving letters: the numbers every platform must get")
{
	Style style;
	style.waveHeight = 4, style.wavePeriod = 25;
	CHECK_EQUAL(waveOffset(style, 0, 0), 0);
	CHECK_EQUAL(waveOffset(style, 6, 0), 4);
	CHECK_EQUAL(waveOffset(style, 19, 0), -4);
	CHECK_EQUAL(waveOffset(style, 0, 6), 4);
	style.shakeStrength = 2, style.shakeInterval = 4;
	bool everywhere[5][5] = {};
	for (std::uint32_t frame = 0; frame < 4000; ++frame)
	{
		const Point p = shakeOffset(style, frame, 7);
		CHECK(p.x >= -2 && p.x <= 2 && p.y >= -2 && p.y <= 2);
		everywhere[p.x + 2][p.y + 2] = true;
	}
	CHECK(std::all_of(&everywhere[0][0], &everywhere[0][0] + 25, [](bool reached) { return reached; }));
	const Point still = shakeOffset(style, 4, 7), same = shakeOffset(style, 7, 7);
	CHECK(still.x == same.x && still.y == same.y);
}

TEST("Letters that move, shadows and outlines are never cut off")
{
	Stage stage([](AreaSettings& s) { s.typingSpeed = 0; s.outline = true; s.shadowX = -3; s.shadowY = 4; s.textSize = 150; });
	stage.area.setText("[wave=7,20][shake=5,1]abcd");
	for (int i = 0; i < 40; ++i)
	{
		stage.frames(1);
		const Image image = stage.draw();
		const Rect drawn = ink(image);
		CHECK(drawn.left > 0 && drawn.top > 0 && drawn.right < image.width && drawn.bottom < image.height);
	}
}

TEST("A part of a text area looks the same as in the whole image")
{
	Stage stage([](AreaSettings& s) { s.typingSpeed = 0; s.outline = true; s.shadowX = 2; s.autoSize = AutoSize::Width; });
	stage.area.setText("[wave=3,20]abcdefghijklmnopqrstuvwxyz\nABC");
	const Image whole = stage.draw();
	const Rect r = stage.area.drawnArea();
	Image part(50, 12);
	stage.area.draw(part, r.left + 60, r.top + 7);
	bool same = true;
	for (int y = 0; y < part.height; ++y)
		for (int x = 0; x < part.width; ++x)
			same = same && part.at(x, y) == whole.pixels[static_cast<std::size_t>(y + 7) * whole.width + x + 60];
	CHECK(same);
}

TEST("While pages scroll, nothing is drawn above or below the text area")
{
	Stage stage([](AreaSettings& s) { s.pageScroll = 12; s.typingSpeed = 0; });
	stage.area.setText("a\nb\nc[page]d\ne\nf");
	stage.frames(1);
	stage.area.continueText();
	stage.frames(6);
	const Rect r = stage.area.drawnArea();
	const Rect drawn = moved(ink(stage.draw()), r.left, r.top);
	CHECK(drawn.top >= 0 && drawn.bottom <= 30);
}

TEST("A text area is drawn again only when it looks different")
{
	Stage stage;
	stage.change([](AreaSettings& s) { s.typingSpeed = 500; });
	stage.area.setText("ab");
	stage.frames(1);
	const unsigned before = stage.area.looks();
	stage.frames(4);
	CHECK_EQUAL(stage.area.looks(), before);
	stage.frames(1);
	CHECK(stage.area.looks() != before);
	const unsigned complete = stage.area.looks();
	stage.frames(10);
	stage.area.setText("ab");
	CHECK_EQUAL(stage.area.looks(), complete);
	stage.area.setText("[wave=2,20]ab");
	stage.frames(10);
	const unsigned moving = stage.area.looks();
	stage.frames(1);
	CHECK(stage.area.looks() != moving);
}
