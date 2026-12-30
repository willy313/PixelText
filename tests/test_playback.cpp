#include "helpers.h"

TEST("Letters appear one by one, and events come once and in order")
{
	Stage stage;
	stage.area.setText("Hi you");
	CHECK_EQUAL(stage.shown(), "");
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "H");
	CHECK_EQUAL(stage.events(), "started letter");
	stage.frames(4);
	CHECK_EQUAL(stage.events(), "letter letter letter letter");
	CHECK(stage.area.isTyping());
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "Hi you");
	CHECK_EQUAL(stage.events(), "letter waiting");
	CHECK(stage.area.isWaiting() && !stage.area.isTyping());
	stage.frames(5);
	CHECK_EQUAL(stage.events(), "");
	stage.area.continueText();
	stage.area.continueText();
	CHECK_EQUAL(stage.events(), "ended");
	CHECK_EQUAL(stage.shown(), "Hi you");
}

TEST("Typing speed")
{
	Stage stage;
	stage.change([](AreaSettings& s) { s.typingSpeed = 50; });
	stage.area.setText("abcdef");
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "ab");
	CHECK_EQUAL(stage.events(), "started letter");
	stage.change([](AreaSettings& s) { s.typingSpeed = 300; });
	stage.area.setText("abc[speed=1]de[/speed]f");
	stage.frames(3);
	CHECK_EQUAL(stage.shown(), "a");
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "ab");
	stage.frames(5);
	CHECK_EQUAL(stage.shown(), "abc");
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "abcd");
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "abcde");
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "abcdef");
}

TEST("Line breaks and spaces dropped at a break take no time")
{
	Stage stage([](AreaSettings& s) { s.width = 30; });
	stage.area.setText("abc def\ng");
	stage.frames(4);
	CHECK_EQUAL(stage.shown(), "abcd");
	stage.frames(3);
	CHECK_EQUAL(stage.shown(), "abcdefg");
	CHECK_EQUAL(stage.area.visibleLetters(), 7);
	CHECK_EQUAL(stage.area.lastLetter(), "g");
}

TEST("Continue finishes the typing, then turns the page")
{
	Stage stage;
	stage.area.setText("one[page]two");
	stage.area.continueText();                  // ignored in the frame of Set text
	CHECK_EQUAL(stage.events(), "");
	stage.frames(1);
	stage.events();
	stage.area.continueText();
	CHECK_EQUAL(stage.shown(), "one");
	CHECK_EQUAL(stage.events(), "waiting");
	stage.area.continueText();
	CHECK_EQUAL(stage.area.state().pageNumber(), 1);
	CHECK_EQUAL(stage.shown(), "");
	stage.frames(1);
	CHECK_EQUAL(stage.events(), "started letter");
	stage.frames(2);
	stage.area.continueText();
	CHECK_EQUAL(stage.events(), "letter letter waiting ended");
}

TEST("[wait] stops until Continue, on the same page")
{
	Stage stage;
	stage.area.setText("ab[wait]cd");
	stage.frames(5);
	CHECK_EQUAL(stage.shown(), "ab");
	CHECK_EQUAL(stage.events(), "started letter letter waiting");
	stage.area.continueText();
	CHECK(stage.area.isTyping());
	stage.frames(2);
	CHECK_EQUAL(stage.shown(), "abcd");
	CHECK_EQUAL(stage.events(), "started letter letter waiting");
}

TEST("A [wait] at the end of a page is one stop, not two")
{
	Stage stage;
	stage.area.setText("ab[wait][call=x][page]cd[wait]");
	stage.frames(9);
	CHECK_EQUAL(stage.events(), "started letter letter waiting");
	stage.area.continueText();
	CHECK_EQUAL(stage.events(), "call:x");
	CHECK_EQUAL(stage.area.state().pageNumber(), 1);
	stage.frames(9);
	stage.area.continueText();
	CHECK_EQUAL(stage.events(), "started letter letter waiting ended");
}

TEST("[wait=30] goes on by itself, and Continue skips it")
{
	Stage stage;
	stage.area.setText("a[wait=3]b[wait=100]c");
	stage.frames(4);
	CHECK_EQUAL(stage.shown(), "a");
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "ab");
	CHECK_EQUAL(stage.events(), "started letter letter");
	stage.area.continueText();
	CHECK_EQUAL(stage.shown(), "abc");
	CHECK_EQUAL(stage.events(), "waiting");
}

TEST("[call] tags after a letter, at the start, after a wait and at the end")
{
	Stage stage;
	stage.area.setText("[call=start]a[call=one][call=two]b[wait=2][call=waited]c[call=end]");
	stage.frames(1);
	CHECK_EQUAL(stage.events(), "started letter call:start call:one call:two");
	stage.frames(1);
	CHECK_EQUAL(stage.events(), "letter");
	stage.frames(2);
	CHECK_EQUAL(stage.events(), "");
	stage.frames(1);
	CHECK_EQUAL(stage.events(), "letter call:waited call:end waiting");
}

TEST("[call] tags before and after [wait] and [page]")
{
	Stage stage;
	stage.area.setText("a[call=1][wait][call=2]b[call=3][page][call=4]c");
	stage.frames(3);
	CHECK_EQUAL(stage.events(), "started letter call:1 waiting");
	stage.area.continueText();
	CHECK_EQUAL(stage.events(), "");
	stage.frames(1);
	CHECK_EQUAL(stage.events(), "started letter call:2 call:3 waiting");
	stage.area.continueText();
	stage.frames(1);
	CHECK_EQUAL(stage.events(), "started letter call:4 waiting");
}

TEST("Tags that are skipped with Continue still raise their events")
{
	Stage stage;
	stage.area.setText("a[call=1]b[call=2]c[page][call=3]d");
	stage.frames(1);
	stage.events();
	stage.area.continueText();
	CHECK_EQUAL(stage.events(), "call:2 waiting");
}

TEST("Text that appears all at once raises only [call] events, unless it needs Continue")
{
	Stage stage([](AreaSettings& s) { s.typingSpeed = 0; });
	stage.area.setText("[call=1]Score[wait=30][call=2]");
	CHECK_EQUAL(stage.shown(), "Score");
	CHECK_EQUAL(stage.events(), "call:1 call:2");
	CHECK(!stage.area.isWaiting() && !stage.area.isTyping());
	stage.frames(2);
	stage.area.continueText();
	CHECK_EQUAL(stage.events(), "");

	stage.area.setText("a[call=1][wait][call=2]b[page][call=3]c");
	CHECK_EQUAL(stage.shown(), "a");
	CHECK_EQUAL(stage.events(), "call:1 waiting");
	stage.frames(1);
	stage.area.continueText();
	CHECK_EQUAL(stage.shown(), "ab");
	CHECK_EQUAL(stage.events(), "call:2 waiting");
	stage.area.continueText();
	CHECK_EQUAL(stage.shown(), "c");
	CHECK_EQUAL(stage.events(), "call:3 waiting");
	stage.area.continueText();
	CHECK_EQUAL(stage.events(), "ended");
}

TEST("Setting the same text again")
{
	Stage stage;
	stage.area.setText("[call=x]ab");
	stage.frames(3);
	stage.events();
	stage.area.setText("[call=x]ab");
	stage.frames(3);
	CHECK_EQUAL(stage.events(), "");             // still in use: nothing happens
	stage.area.continueText();
	stage.area.setText("[call=x]ab");            // the dialog has ended: it starts again
	stage.frames(1);
	CHECK_EQUAL(stage.events(), "ended started letter call:x");
	stage.area.hide();
	stage.area.setText("[call=x]ab");            // hidden: it is shown and starts again
	CHECK(stage.area.isVisible());
	stage.frames(1);
	CHECK_EQUAL(stage.events(), "started letter call:x");
}

TEST("A hidden text area stands still")
{
	Stage stage([](AreaSettings& s) { s.shownAtStart = false; s.text = "[call=x]ab"; });
	stage.frames(3);
	CHECK_EQUAL(stage.shown(), "");
	stage.area.show();
	stage.frames(1);
	CHECK_EQUAL(stage.events(), "started letter call:x");
	stage.area.hide();
	stage.frames(5);
	stage.area.continueText();
	CHECK_EQUAL(stage.shown(), "a");
	stage.area.show();
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "ab");
}

TEST("Hidden text that appears all at once waits for its area to be shown")
{
	Stage stage([](AreaSettings& s) { s.shownAtStart = false; s.typingSpeed = 0; });
	stage.area.setText("[call=x]ab");
	stage.frames(2);
	CHECK(!stage.area.isVisible());
	CHECK_EQUAL(stage.events(), "");
	stage.area.show();
	CHECK_EQUAL(stage.shown(), "ab");
	CHECK_EQUAL(stage.events(), "call:x");
}

TEST("Pause typing")
{
	Stage stage;
	stage.area.setText("abc");
	stage.frames(1);
	stage.area.setPaused(true);
	stage.frames(5);
	stage.area.continueText();
	CHECK_EQUAL(stage.shown(), "a");
	stage.area.setPaused(false);
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "ab");
}

TEST("A text area without text raises no events")
{
	Stage stage;
	stage.frames(3);
	stage.area.setText("a");
	stage.area.setText("");
	stage.frames(3);
	stage.area.continueText();
	CHECK_EQUAL(stage.events(), "");
}

TEST("Pages scroll in over as many frames as the user wants, and Continue finishes that at once")
{
	Stage stage([](AreaSettings& s) { s.pageScroll = 5; });
	stage.area.setText("a[page][call=x]b[page]c");
	stage.frames(1);
	stage.area.continueText();
	stage.events();
	CHECK_EQUAL(stage.area.state().leftToScroll(30), 30);
	stage.change([](AreaSettings& s) { s.pageScroll = 50; });       // for the next scroll
	stage.frames(4);
	CHECK_EQUAL(stage.area.state().leftToScroll(30), 6);
	CHECK_EQUAL(stage.events(), "");
	CHECK_EQUAL(stage.shown(), "");
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "b");
	CHECK_EQUAL(stage.events(), "started letter call:x waiting");
	stage.area.continueText();
	stage.area.continueText();
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "c");
}

TEST("A changed size keeps the first visible letter on the screen")
{
	Stage stage([](AreaSettings& s) { s.width = 10; s.endPagesAtSentences = false; });
	stage.area.setText("abcdefghi");
	stage.frames(3);
	stage.area.continueText();
	stage.frames(3);
	CHECK_EQUAL(stage.shown(), "def");
	stage.events();
	stage.change([](AreaSettings& s) { s.height = 20; });     // ab|cd|ef|gh|i
	CHECK_EQUAL(stage.shown(), "cd");
	CHECK(stage.area.isWaiting());
	stage.change([](AreaSettings& s) { s.height = 40; });     // abcd|efgh|i
	CHECK_EQUAL(stage.shown(), "abcd");
	CHECK_EQUAL(stage.events(), "");
	stage.change([](AreaSettings& s) { s.width = 200; });     // everything on one page: the typing goes on
	stage.frames(9);
	CHECK_EQUAL(stage.shown(), "abcdefghi");
	CHECK_EQUAL(stage.events(), "started letter letter letter letter letter waiting");
}

TEST("Typing speed 0 shows the text all at once")
{
	Stage stage;
	stage.area.setText("abc");
	stage.frames(1);
	stage.change([](AreaSettings& s) { s.typingSpeed = 0; });
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "abc");
	CHECK_EQUAL(stage.events(), "started letter letter waiting");
	stage.area.setText("def");
	CHECK_EQUAL(stage.shown(), "def");
	CHECK_EQUAL(stage.events(), "");
	stage.change([](AreaSettings& s) { s.typingSpeed = 100; });     // text that is there already stays
	stage.frames(1);
	CHECK_EQUAL(stage.shown(), "def");
}

TEST("A new text area shows what tags can do")
{
	AreaList list{ Project{} };
	const TextArea& area = *list.all().front();
	CHECK(area.isVisible() && area.state().layout().pages.size() == 1);
	CHECK_EQUAL(area.state().text().characters.size(), 44u);        // without the tags
	CHECK(list.takeWarnings().empty());
}

TEST("Text areas are found, copied and removed by name")
{
	Stage stage([](AreaSettings& s) { s.name = "Dialog"; s.text = "Hello"; s.padding = 3; s.shownAtStart = false; });
	CHECK(stage.list.find("dialog") == &stage.area);
	CHECK(stage.list.find("") == &stage.area);
	CHECK(stage.list.find("menu") == nullptr);
	CHECK(stage.list.find("menu") == nullptr);
	CHECK_EQUAL(stage.warnings(), "There is no text area \"menu\"");

	TextArea* copy = stage.list.create("menu", "dialog", 5, 6);
	CHECK(copy && copy->isVisible() && copy->text().empty());
	CHECK_EQUAL(copy->settings().padding, 3);
	CHECK_EQUAL(copy->area().left, 5);
	CHECK_EQUAL(stage.list.all().size(), 2u);
	stage.list.create("MENU", "menu", 0, 0);
	CHECK_EQUAL(stage.list.all().size(), 2u);
	CHECK(stage.warnings() != "");
	stage.list.remove("menu");
	CHECK_EQUAL(stage.list.all().size(), 1u);
}

TEST("Mistakes in a text are reported")
{
	Stage stage;
	stage.area.setText("[gate]a");
	CHECK_EQUAL(stage.warnings(), "Text area \"main\": The tag [gate] is unknown or incomplete, so it is shown as written");
	stage.change([](AreaSettings& s) { s.font = "Nothing"; });
	CHECK_EQUAL(stage.warnings(), "Text area \"main\": The font Nothing was not found");
}
