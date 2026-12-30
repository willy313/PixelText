#include "helpers.h"

// Letters are 10 pixels wide and lines 10 high, so the sizes are given in letters and lines
static std::string laidOut(std::string_view tagged, int lettersPerLine, int linesPerPage = 0, bool sentences = false)
{
	const TaggedText text = parseTags(tagged);
	LayoutOptions options;
	options.font = blocks().get();
	options.width = lettersPerLine * 10;
	options.height = linesPerPage * 10;
	options.endPagesAtSentences = sentences;
	return describe(text, layOut(text, options));
}

TEST("Words wrap at spaces")
{
	CHECK_EQUAL(laidOut("The old bridge", 8), "The old/bridge");
	CHECK_EQUAL(laidOut("The old bridge", 7), "The old/bridge");
	CHECK_EQUAL(laidOut("The old    bridge", 8), "The old/bridge");
	CHECK_EQUAL(laidOut("The old bridge", 0), "The old bridge");
	CHECK_EQUAL(laidOut("old ", 3), "old ");
}

TEST("Written line breaks and spaces after them are kept")
{
	CHECK_EQUAL(laidOut("a\n  b\n\nc", 0), "a/  b//c");
	CHECK_EQUAL(laidOut("a\n", 0), "a");
	CHECK_EQUAL(laidOut("", 5), "");
}

TEST("A word longer than the line breaks between letters")
{
	CHECK_EQUAL(laidOut("incomprehensible", 5), "incom/prehe/nsibl/e");
	CHECK_EQUAL(laidOut("an incomprehensible", 5), "an/incom/prehe/nsibl/e");
}

TEST("Japanese breaks between characters, but not before or after certain marks")
{
	CHECK_EQUAL(laidOut("日本語日本語", 4), "日本語日/本語");
	CHECK_EQUAL(laidOut("日本語。日本", 3), "日本/語。日/本");
	CHECK_EQUAL(laidOut("日本「語」", 3), "日本/「語」");
	CHECK_EQUAL(laidOut("ちょっと", 1), "ち/ょ/っ/と");
	CHECK_EQUAL(laidOut("。。。。", 2), "。。/。。");
	CHECK_EQUAL(laidOut("日本Fusion語", 6), "日本/Fusion/語");
}

TEST("Pages hold whole lines")
{
	CHECK_EQUAL(laidOut("a b c d e", 1, 2), "a/b|c/d|e");
	CHECK_EQUAL(laidOut("a[page]b", 5, 2), "a|b");
	CHECK_EQUAL(laidOut("a\nb\n[page]c", 5, 2), "a/b|c");
	CHECK_EQUAL(laidOut("a\nb\n\n  c", 5, 2), "a/b|  c");
	CHECK_EQUAL(laidOut("a[page]", 5, 2), "a");
}

TEST("[page] is a line break in a text area with auto size")
{
	const TaggedText text = parseTags("a[page]b[page]c");
	LayoutOptions options;
	options.font = blocks().get();
	const Layout layout = layOut(text, options);
	CHECK_EQUAL(describe(text, layout), "a/b/c");
	CHECK_EQUAL(layout.warnings.size(), 1u);
}

TEST("The sentence rule: the first example of the specification")
{
	CHECK_EQUAL(laidOut("The old bridge is broken. You will need a boat to cross the river. Ask Marten at the harbor.", 26, 3, true),
		"The old bridge is broken./You will need a boat to/cross the river.|Ask Marten at the harbor.");
	CHECK_EQUAL(laidOut("The old bridge is broken. You will need a boat to cross the river. Ask Marten at the harbor.", 26, 3, false),
		"The old bridge is broken./You will need a boat to/cross the river. Ask|Marten at the harbor.");
}

TEST("The sentence rule: text that fits stays on one page")
{
	CHECK_EQUAL(laidOut("Bakery\nOpen 8 to 16.\nClosed today. Sorry!", 20, 3, true), "Bakery/Open 8 to 16./Closed today. Sorry!");
}

TEST("The sentence rule looks only at the last third of the lines")
{
	CHECK_EQUAL(laidOut("Aa.\nbbb\nccc\nddd", 3, 3, true), "Aa./bbb/ccc|ddd");
	CHECK_EQUAL(laidOut("aa bb\ncc. d\nee ff\ngg", 5, 3, true), "aa bb/cc. d/ee ff|gg");
	CHECK_EQUAL(laidOut("aa\nbb\ncc. d\nee\nff", 5, 4, true), "aa/bb/cc.|d/ee/ff");
}

TEST("What belongs to a sentence")
{
	CHECK_EQUAL(laidOut("「もう行くよ。」と言った", 11, 1, true), "「もう行くよ。」|と言った");
	CHECK_EQUAL(laidOut("\"Go now!\" said Eve", 14, 1, true), "\"Go now!\"|said Eve");
	CHECK_EQUAL(laidOut("Wait... what is this", 14, 1, true), "Wait...|what is this");
	CHECK_EQUAL(laidOut("It costs 3.50 gold", 14, 1, true), "It costs 3.50|gold");
	CHECK_EQUAL(laidOut("えっ！？なに？本当に", 8, 1, true), "えっ！？なに？|本当に");
}

TEST("Ruby never splits and makes room above the line")
{
	const TaggedText text = parseTags("あ[ruby=かんじ]漢字[/ruby]い");
	LayoutOptions options;
	options.font = blocks().get();
	options.rubyFont = smallBlocks().get();
	options.width = 20;
	const Layout layout = layOut(text, options);
	CHECK_EQUAL(describe(text, layout), "あ/漢字/い");
	CHECK_EQUAL(layout.lines[0].height, 10);
	CHECK_EQUAL(layout.lines[1].height, 15);
	CHECK_EQUAL(layout.rubyLetters.size(), 3u);
	CHECK_EQUAL(layout.rubyLetters[0].x, 3);          // 15 pixels, centered above 20
	CHECK_EQUAL(layout.rubyLetters[0].character, 1);
	CHECK_EQUAL(layout.letters[1].baseline, 10 + 5 + 8);
	CHECK_EQUAL(layout.rubyLetters[0].baseline, 10 + 4);
	options.rubyFont = nullptr;
	CHECK_EQUAL(layOut(text, options).lines[1].height, 10);
}

TEST("Ruby wider than its base makes the group wider")
{
	const TaggedText text = parseTags("[ruby=aaaaaa]b[/ruby]c");
	LayoutOptions options;
	options.font = blocks().get();
	options.rubyFont = smallBlocks().get();
	const Layout layout = layOut(text, options);
	CHECK_EQUAL(layout.letters[0].x, 10);
	CHECK_EQUAL(layout.letters[1].x, 30);
}

TEST("Letters of different sizes share a baseline")
{
	const TaggedText text = parseTags("a[size=2]b[/size]\nc");
	LayoutOptions options;
	options.font = blocks().get();
	options.lineSpacing = 3;
	const Layout layout = layOut(text, options);
	CHECK_EQUAL(layout.letters[0].baseline, 16);
	CHECK_EQUAL(layout.letters[1].baseline, 16);
	CHECK_EQUAL(layout.letters[1].x, 10);
	CHECK_EQUAL(layout.lines[0].width, 30);
	CHECK_EQUAL(layout.lines[0].height, 20);
	CHECK_EQUAL(layout.lines[1].top, 23);
	CHECK_EQUAL(layout.pages[0].height, 33);
}

TEST("Letters of size 1.5 and 0.75 stay evenly spaced")
{
	const TaggedText text = parseTags("[size=1.25]abcd[/size]");
	LayoutOptions options;
	options.font = blocks().get();
	const Layout layout = layOut(text, options);
	CHECK_EQUAL(layout.letters[1].x, 13);
	CHECK_EQUAL(layout.letters[2].x, 25);
	CHECK_EQUAL(layout.letters[3].x, 38);
	CHECK_EQUAL(layout.lines[0].width, 50);
}

TEST("A line that is too high gets its own page")
{
	const TaggedText text = parseTags("a\n[size=5]b[/size]\nc");
	LayoutOptions options;
	options.font = blocks().get();
	options.height = 30;
	const Layout layout = layOut(text, options);
	CHECK_EQUAL(describe(text, layout), "a|b|c");
	CHECK_EQUAL(layout.warnings.size(), 1u);
}
