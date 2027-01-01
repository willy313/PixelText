#include "helpers.h"

static std::string plain(const TaggedText& text)
{
	std::string result;
	for (const Character& c : text.characters)
		result += c.code == U'\n' ? "/" : c.code == pageEnd ? "|" : toUtf8(c.code);
	return result;
}
static const Style& styleAt(const TaggedText& text, int index) { return text.styles[text.characters[index].style]; }

TEST("Tags give their value to the text they surround")
{
	const TaggedText text = parseTags("a[color=#FF8800]b[size=1.5]c[/color]d[/size]e");
	CHECK_EQUAL(plain(text), "abcde");
	CHECK_EQUAL(styleAt(text, 0).color, -1);
	CHECK_EQUAL(styleAt(text, 1).color, 0xFF8800);
	CHECK_EQUAL(styleAt(text, 2).color, 0xFF8800);
	CHECK_EQUAL(styleAt(text, 2).size, 150);
	CHECK_EQUAL(styleAt(text, 3).color, -1);
	CHECK_EQUAL(styleAt(text, 3).size, 150);
	CHECK_EQUAL(styleAt(text, 4).size, 0);
	CHECK(text.warnings.empty());
}

TEST("A closing tag gives back the value of the tag around it")
{
	const TaggedText text = parseTags("[color=#000001]a[color=#000002]b[/color]c[/color]d");
	CHECK_EQUAL(styleAt(text, 1).color, 2);
	CHECK_EQUAL(styleAt(text, 2).color, 1);
	CHECK_EQUAL(styleAt(text, 3).color, -1);
}

TEST("Effects, speed and names in capitals")
{
	const TaggedText text = parseTags("[WAVE=4,25][Shake=1,4][speed=0.5]a");
	CHECK_EQUAL(styleAt(text, 0).waveHeight, 4);
	CHECK_EQUAL(styleAt(text, 0).wavePeriod, 25);
	CHECK_EQUAL(styleAt(text, 0).shakeStrength, 1);
	CHECK_EQUAL(styleAt(text, 0).shakeInterval, 4);
	CHECK_EQUAL(styleAt(text, 0).speed, 50);
}

TEST("Unknown and wrong tags are shown as written and reported")
{
	for (const char* wrong : { "[gate]", "[color=red]", "[size=0.2]", "[size=99]", "[wave=4]", "[wave=4,0]", "[shake=1.5,4]", "[wait=x]", "[/color]", "[call=]", "[]", "[/]", "[=]" })
	{
		const TaggedText text = parseTags(wrong);
		CHECK_EQUAL(plain(text), wrong);
		CHECK_EQUAL(text.warnings.size(), 1u);
	}
	CHECK_EQUAL(plain(parseTags("Open [the")), "Open [the");
}

TEST("Line breaks in every form")
{
	CHECK_EQUAL(plain(parseTags("a\r\nb\rc\nd[br]e\\nf[break]g")), "a/b/c/d/e/f/g");
	CHECK_EQUAL(plain(parseTags("a\\\\nb")), "a\\nb");
	CHECK_EQUAL(plain(parseTags("C:\\temp")), "C:\\temp");
	CHECK_EQUAL(plain(parseTags("a[page]b")), "a|b");
}

TEST("Marks remember their place")
{
	const TaggedText text = parseTags("ab[wait]c[wait=30][call=sound:door [1]");
	CHECK_EQUAL(text.marks.size(), 3u);
	CHECK(text.marks[0].kind == Mark::Wait && text.marks[0].position == 2);
	CHECK(text.marks[1].kind == Mark::Pause && text.marks[1].position == 3 && text.marks[1].frames == 30);
	CHECK(text.marks[2].kind == Mark::Call && text.marks[2].name == "sound:door [1");
}

TEST("Icons, buttons and spaces without a line break")
{
	const TaggedText text = parseTags("a[icon=Big coin][space][button=jump]");
	CHECK(text.warnings.empty());
	CHECK_EQUAL(text.characters.size(), 4u);
	CHECK(text.characters[1].code == pictureCode && text.characters[2].code == noBreakSpace);
	CHECK_EQUAL(text.characters[0].picture, -1);
	CHECK_EQUAL(text.characters[1].picture, 0);
	CHECK_EQUAL(text.characters[3].picture, 1);
	CHECK(text.pictures[0].kind == PictureTag::Icon && text.pictures[1].kind == PictureTag::Button);
	CHECK_EQUAL(text.pictures[0].name + "," + text.pictures[1].name, "Big coin,jump");
	CHECK_EQUAL(parseTags("[icon=][icon][button=]").warnings.size(), 3u);
}

TEST("Ruby groups")
{
	const TaggedText text = parseTags("あ[ruby=かんじ]漢字[/ruby]い");
	CHECK_EQUAL(plain(text), "あ漢字い");
	CHECK_EQUAL(text.characters[0].ruby, -1);
	CHECK_EQUAL(text.characters[1].ruby, 0);
	CHECK_EQUAL(text.characters[2].ruby, 0);
	CHECK_EQUAL(text.characters[3].ruby, -1);
	CHECK_EQUAL(toUtf8(text.rubies[0]), "かんじ");
	CHECK_EQUAL(parseTags("[ruby=a]b\nc[/ruby]").warnings.size(), 2u);
}

TEST("Text with its tags turned off shows as typed")
{
	for (const char* typed : { "[color=#FF0000]Eve", "[[", "a\\nb", "a\\\\nb", "\\", "Bob [page]" })
		CHECK_EQUAL(plain(parseTags(withoutTags(typed))), typed);
}

TEST("Damaged UTF-8 does no harm")
{
	CHECK_EQUAL(toUtf8(fromUtf8("a\xFF" "b\xE3\x81")), "a\uFFFDb\uFFFD");
	CHECK_EQUAL(toUtf8(fromUtf8("é漢😀")), "é漢😀");
}

TEST("Numbers with decimals")
{
	int value = 0;
	CHECK(readHundredths("1.5", value) && value == 150);
	CHECK(readHundredths(".25", value) && value == 25);
	CHECK(readHundredths("3", value) && value == 300);
	CHECK(readHundredths("0.129", value) && value == 12);
	for (const char* wrong : { "", ".", "-1", "1,5", "2x", "99999999999" })
		CHECK(!readHundredths(wrong, value));
}
