// The Fusion side: what the events of a game do with a Pixel Text object. The game is a stand-in, see DarkEdif.hpp.
#include "../../extension/Common.hpp"
#include "../../extension/AreaWindow.hpp"
#include "../../extension/Editor.hpp"
#include "../../extension/ObjectData.hpp"
#include "../helpers.h"
#include <cstdlib>

EDITDATA* mvReAllocEditData(mv*, EDITDATA* data, std::uint32_t newSize)
{
	const std::uint32_t oldSize = data->eHeader.extSize;
	auto* const moved = static_cast<EDITDATA*>(std::calloc(1, newSize));
	std::memcpy(static_cast<void*>(moved), data, std::min(oldSize, newSize));
	moved->eHeader.extSize = newSize;
	std::free(data);
	return moved;
}

// What the user does in the Text area window. True: they click OK
static std::function<bool(Project&)> userInWindow;
bool pixeltext::showAreaWindow(void*, Project& project) { return userInWindow(project); }

struct SavedObject
{
	explicit SavedObject(const Project& project)
	{
		data->eHeader.extSize = sizeof(EDITDATA);
		save(project);
	}
	~SavedObject() { std::free(data); }
	SavedObject(const SavedObject&) = delete;
	void save(const Project& project) { CHECK(writeObject(nullptr, data, project)); }

	EDITDATA* data = static_cast<EDITDATA*>(std::calloc(1, sizeof(EDITDATA)));
};

// A frame with a Pixel Text object at 20, 30. Its text area is 10 letters wide and 3 lines high.
struct Game
{
	explicit Game(const std::function<void(AreaSettings&)>& setUp = {}) : Game(Stage::project(setUp)) {}
	explicit Game(const Project& project) : saved(project)
	{
		text.Runtime.whenTriggered = [this](int condition)
		{
			for (const auto& [number, name] : std::map<int, const char*>{ { condition::OnTypingStarted, "started" }, { condition::OnLetterTyped, "letter" },
				{ condition::OnCallTagReached, "call" }, { condition::OnWaitingForContinue, "waiting" }, { condition::OnDialogEnded, "ended" } })
				if (number == condition)
					events += std::string(events.empty() ? "" : " ") + name + ":" + text.EventArea() + text.CallName();
			if (eventSheet)
				eventSheet(condition);
		};
	}

	void frames(int count)
	{
		for (int i = 0; i < count; ++i)
		{
			text.Handle();
			header.screen = { Image(320, 240) };
			text.Display();
		}
	}
	std::string place(const char* area) { return std::to_string(text.AreaX(area)) + "," + std::to_string(text.AreaY(area)); }

	// Where the first drawn pixel is on the screen, from the left and from the top
	std::string drawnAt()
	{
		Image& screen = header.screen.image;
		int left = screen.width, top = screen.height;
		for (int y = 0; y < screen.height; ++y)
			for (int x = 0; x < screen.width; ++x)
				if (screen.at(x, y) != 0)
					left = std::min(left, x), top = std::min(top, y);
		return left == screen.width ? "nowhere" : std::to_string(left) + "," + std::to_string(top);
	}
	std::string problems()
	{
		frames(1);
		return text.FusionDebugger.log;
	}

	RunHeader header;
	RunObject object{ header, 1, 20, 30 };
	SavedObject saved;
	Extension text{ &object, saved.data, nullptr };
	std::string events;
	std::function<void(int condition)> eventSheet;
};

TEST("The dialog of the example in the spec works with Fusion's events")
{
	Game game([](AreaSettings& settings) { settings.name = "dialog"; settings.visibleAtStart = false; });
	CHECK(!game.text.IsVisible("dialog"));
	game.text.SetText("dialog", "Hi[call=wave]!");
	game.text.ContinueText("dialog");                     // the same key in the same frame
	CHECK(game.text.IsVisible("dialog") && game.text.IsTyping("dialog"));

	bool arrow = false;
	game.eventSheet = [&](int condition)
	{
		if (condition == condition::OnWaitingForContinue && game.text.OnWaitingForContinue("DIALOG"))
			arrow = true;
		if (condition == condition::OnDialogEnded && game.text.OnDialogEnded(""))
			game.text.HideTextArea("dialog");
	};
	game.frames(1);
	CHECK_EQUAL(game.events, "started:dialog letter:dialog");
	CHECK_EQUAL(std::string(game.text.LastLetter("dialog")), "H");
	game.frames(2);
	CHECK_EQUAL(game.events, "started:dialog letter:dialog letter:dialog call:dialogwave letter:dialog waiting:dialog");
	CHECK(arrow && game.text.IsWaitingForContinue("dialog") && game.text.IsOnLastPage("dialog"));
	game.text.ContinueText("dialog");
	CHECK(game.text.IsVisible("dialog"));                 // the event comes in the next frame
	game.frames(1);
	CHECK(!game.text.IsVisible("dialog"));
	CHECK_EQUAL(std::string(game.text.EventArea()), "");  // no event is running any more
	CHECK_EQUAL(game.problems(), "");
}

TEST("Events are only true for their own text area and call name")
{
	Game game;
	bool right = false, wrong = false;
	game.eventSheet = [&](int condition)
	{
		if (condition != condition::OnCallTagReached)
			return;
		right = game.text.OnCallTagReached("main", "DOOR") && game.text.OnCallTagReached("", "");
		wrong = game.text.OnCallTagReached("main", "window") || game.text.OnCallTagReached("other", "door");
	};
	game.text.SetText("", "[call=door]");
	game.frames(1);
	CHECK(right && !wrong);
}

TEST("Text raised by an event waits for the next frame")
{
	Game game([](AreaSettings& settings) { settings.letterByLetter = false; });
	int calls = 0;
	game.eventSheet = [&](int)
	{
		++calls;
		game.text.SetText("", calls % 2 ? "[call=a]" : "[call=b]");   // endless, if it were not for the frames
	};
	game.text.SetText("", "[call=b]");
	game.frames(3);
	CHECK_EQUAL(calls, 3);
}

TEST("Positions in events are on the screen, or in the frame when the object follows the frame")
{
	Game game([](AreaSettings& settings) { settings.x = 5; settings.y = 6; settings.defaultText = "A"; settings.letterByLetter = false; });
	game.header.window = { 100, 50, 420, 290 };
	game.object.x = 120, game.object.y = 80;              // Fusion moved it with the window
	CHECK_EQUAL(game.place(""), "25,36");
	CHECK_EQUAL(game.text.LineY("", 1), 36);
	game.frames(1);
	CHECK_EQUAL(game.drawnAt(), "25,36");
	game.text.SetAreaPosition("", 40, 41);
	game.frames(1);
	CHECK_EQUAL(game.place(""), "40,41");
	CHECK_EQUAL(game.drawnAt(), "40,41");

	game.object.followsFrame = true;
	CHECK_EQUAL(game.place(""), "140,91");
	game.text.SetAreaPosition("", 110, 60);
	game.frames(1);
	CHECK_EQUAL(game.drawnAt(), "10,10");
	CHECK(game.object.rectangle == game.header.window);   // so Fusion always draws the object
}

TEST("A text area follows an object, and lets go when the object is destroyed")
{
	Game game([](AreaSettings& settings) { settings.defaultText = "A"; settings.letterByLetter = false; });
	RunObject guard(game.header, 7, 200, 100);
	game.text.Runtime.objects[7] = &guard;
	game.text.AttachToObject("", &guard, 3, -10);
	game.frames(1);
	CHECK_EQUAL(game.drawnAt(), "203,90");
	guard.x = 150;                                        // moved after the object's own turn: there is no delay
	game.text.Display();
	CHECK_EQUAL(game.drawnAt(), "153,90");
	CHECK_EQUAL(game.place(""), "153,90");

	game.text.DetachFromObject("");
	guard.x = 10;
	game.frames(1);
	CHECK_EQUAL(game.drawnAt(), "153,90");

	game.text.AttachToObject("", &guard, 0, 0);
	game.text.SetAreaPosition("", 50, 60);                // also lets go
	guard.x = 80;
	CHECK_EQUAL(game.place(""), "50,60");

	game.text.AttachToObject("", &guard, 0, 0);
	game.text.Runtime.objects.clear();
	game.frames(1);
	CHECK(!game.text.IsVisible(""));
	CHECK_EQUAL(game.drawnAt(), "nowhere");
}

TEST("Text areas can be made, copied and destroyed by events")
{
	Game game([](AreaSettings& settings) { settings.letterByLetter = false; settings.textColor = 0x112233; });
	game.text.CreateTextArea("damage", "", 60, 70);
	game.text.SetText("damage", "12");
	game.frames(1);
	CHECK_EQUAL(game.place("damage"), "60,70");
	CHECK_EQUAL(game.drawnAt(), "60,70");
	CHECK_EQUAL(game.header.screen.image.at(60, 70), 0xFF112233u);
	game.text.DestroyTextArea("damage");
	game.frames(1);
	CHECK_EQUAL(game.drawnAt(), "nowhere");
	CHECK_EQUAL(game.text.AreaWidth("damage"), 0);
	CHECK_EQUAL(game.problems(), "There is no text area \"damage\"\n");
}

TEST("The mouse is over a text area when it is in its rectangle")
{
	Game game;
	game.header.window = { 1000, 0, 1320, 240 };
	game.object.x = 1020;
	const auto isOverAt = [&](int x, int y) { game.header.mouse = { x, y }; return game.text.IsMouseOver(""); };
	CHECK(isOverAt(1020, 30) && isOverAt(1119, 59));
	CHECK(!isOverAt(1019, 30) && !isOverAt(1120, 59) && !isOverAt(1119, 60));
	game.text.HideTextArea("");
	CHECK(!isOverAt(1020, 30));
	CHECK(!game.text.IsMouseOver("other"));
}

TEST("Every setting has an action")
{
	Game game;
	game.text.SetText("", "one two");
	game.text.SetAreaSize("", 40, 50);
	CHECK_EQUAL(game.text.LineCount(""), 2);
	game.text.SetFit("", 1);
	CHECK_EQUAL(game.text.AreaWidth(""), 70);
	game.text.SetPadding("", 3);
	CHECK_EQUAL(game.text.AreaWidth(""), 76);
	game.text.SetTextSize("", 1.5f);
	CHECK_EQUAL(game.text.TextWidth(""), 105);
	game.text.SetLineSpacing("", 4);
	game.text.SetHowTextAppears("", 0);
	game.text.SetText("", "a\nb");
	CHECK_EQUAL(game.text.TextHeight(""), 34);
	CHECK_EQUAL(game.text.VisibleLetters(""), 2);
	game.text.SetFit("", 99);                             // the nearest choice
	CHECK_EQUAL(game.text.LineCount(""), 2);

	game.text.SetTextColor("", 0x332211);                 // Fusion stores blue first
	game.text.SetOutline("", 1, 0x665544);
	game.text.SetShadow("", 0x998877, 9, 9);
	game.text.SetTextSize("", 1);
	game.text.SetPadding("", 0);
	game.frames(1);
	Image& screen = game.header.screen.image;
	CHECK_EQUAL(screen.at(20, 30), 0xFF112233u);
	CHECK_EQUAL(screen.at(19, 29), 0xFF445566u);
	CHECK_EQUAL(screen.at(20 + 17, 30 + 16), 0xFF778899u);
	CHECK_EQUAL(game.problems(), "");
}

TEST("Pages, sentences, speed and the waiting symbol can be set by events")
{
	Game game;
	game.text.SetTypingSpeed("", 0.5f);
	game.text.SetEndPagesAtSentences("", 0);
	game.text.SetPageTransition("", 1);
	game.text.SetWaitingSymbol("", "v");
	game.text.SetAlignment("", 2);
	game.text.SetVerticalAlignment("", 2);
	game.text.SetText("", "a b[page]c");
	game.text.PauseTyping("");
	game.frames(5);
	CHECK_EQUAL(game.text.VisibleLetters(""), 0);
	game.text.ResumeTyping("");
	game.frames(2);
	CHECK_EQUAL(game.text.VisibleLetters(""), 3);
	CHECK_EQUAL(game.text.Page("") * 10 + game.text.PageCount(""), 12);
	game.text.ContinueText("");
	game.frames(12);
	CHECK_EQUAL(game.text.Page(""), 2);
}

TEST("A font is found by its name, or read from a file once")
{
	Game game;
	game.text.SetText("", "abcd");
	game.text.SetFont("", "small BLOCKS");
	CHECK_EQUAL(game.text.TextWidth(""), 20);
	game.text.SetFont("", "");
	CHECK(game.text.TextWidth("") != 20);

	game.header.files["C:\\fonts\\big.pixelfont"] = blockFont("Big blocks", 20)->file();
	game.text.SetFont("", "C:\\fonts\\big.pixelfont");
	CHECK_EQUAL(game.text.TextWidth(""), 80);
	game.header.files.clear();
	Game nextFrame;
	nextFrame.text.SetText("", "abcd");
	nextFrame.text.SetFont("", "C:\\fonts\\big.pixelfont");
	CHECK_EQUAL(nextFrame.text.TextWidth(""), 80);

	nextFrame.text.SetFont("", "D:/old folder/Small blocks.pixelfont");   // in the object, so no file is needed
	CHECK_EQUAL(nextFrame.text.TextWidth(""), 20);
	CHECK_EQUAL(nextFrame.problems(), "");
	nextFrame.text.SetFont("", "lost.pixelfont");
	CHECK(nextFrame.problems().find("The font lost.pixelfont could not be loaded: the file was not found") != std::string::npos);
}

TEST("Tags in a text can be turned off")
{
	Game game([](AreaSettings& settings) { settings.letterByLetter = false; });
	game.text.SetText("", game.text.PlainText("[b]"));
	CHECK_EQUAL(game.text.VisibleLetters(""), 3);
}

TEST("A picture is made again only when the text area changes")
{
	Game game([](AreaSettings& settings) { settings.defaultText = "A"; settings.letterByLetter = false; });
	game.frames(1);
	const std::string before = game.drawnAt();
	game.object.x = -5;                                   // partly outside the window
	game.frames(1);
	CHECK_EQUAL(before + " " + game.drawnAt(), "20,30 0,30");
	game.object.x = 316;
	game.frames(1);
	CHECK_EQUAL(game.drawnAt(), "316,30");
	game.object.x = 5000;
	game.frames(1);
	CHECK_EQUAL(game.drawnAt(), "nowhere");
}

TEST("The debugger lists the text areas and the last problem")
{
	Game game;
	game.text.SetText("", "Hello");
	game.text.CreateTextArea("other", "", 0, 0);
	game.text.HideTextArea("nobody");
	game.frames(1);
	game.text.DestroyTextArea("other");
	game.frames(15);
	std::string lines;
	for (const auto& line : game.text.FusionDebugger.lines)
		lines += line.title + line.text + "\n";
	CHECK_EQUAL(lines,
		"Last problem: There is no text area \"nobody\"\n"
		"main: waiting for Continue, page 1 of 1, at 0, 0, font Blocks: Hello\n"
		"other: destroyed\n");
}

TEST("Text areas and fonts are saved in the object, also when they change size")
{
	SavedObject object(Project{});
	const std::uint32_t start = object.data->projectStart;
	object.save(Stage::project({}));
	object.save(Project{});
	object.save(Stage::project([](AreaSettings& settings) { settings.name = "sign"; }));
	CHECK_EQUAL(object.data->projectStart, start);
	std::string error;
	const Project project = readObject(object.data, error);
	CHECK_EQUAL(project.areas.front().name + error, "sign");
	CHECK(project.fonts.find("Blocks") != nullptr);

	object.data->projectSize += 1;                        // damaged
	CHECK_EQUAL(readObject(object.data, error).areas.front().name + ": " + error, "main: The settings of this Pixel Text object are damaged");
}

TEST("The frame editor draws the object, and draws it anew when it was changed")
{
	SavedObject object(Stage::project([](AreaSettings& settings) { settings.defaultText = "A"; }));
	CHECK_EQUAL(object.data->objSize.width * 1000 + object.data->objSize.height, 100030);
	DarkEdif::Surface editor{ Image(320, 240) };
	drawInFrameEditor(editor, object.data, 40, 50);
	CHECK_EQUAL(editor.image.at(45, 55), 0xFFFFFFFFu);
	object.save(Stage::project([](AreaSettings& settings) { settings.defaultText = "A"; settings.textColor = 0xFF0000; }));
	drawInFrameEditor(editor, object.data, 40, 50);
	CHECK_EQUAL(editor.image.at(45, 55), 0xFFFF0000u);
}

TEST("A new object has one empty text area")
{
	auto* const data = static_cast<EDITDATA*>(std::calloc(1, sizeof(EDITDATA)));
	data->eHeader.extSize = sizeof(EDITDATA);
	setUpNewObject(data);
	CHECK_EQUAL(data->objSize.width * 1000 + data->objSize.height, 200060);
	std::string error;
	CHECK(readObject(data, error).areas == Project{}.areas);
	CHECK_EQUAL(error, "");
	std::free(data);
}

TEST("The Text area window changes the object only after OK")
{
	SavedObject object(Stage::project([](AreaSettings& settings) { settings.name = "sign"; }));
	mv editor;
	std::string error;
	const auto nameAfter = [&](bool ok)
	{
		userInWindow = [&](Project& project)
		{
			project.areas[0].name += "!";
			return ok;
		};
		CHECK_EQUAL(editTextAreas(&editor, object.data), ok);
		return readObject(object.data, error).areas[0].name;
	};
	CHECK_EQUAL(nameAfter(false), "sign");
	CHECK_EQUAL(editor.redrawn, 0);
	CHECK_EQUAL(nameAfter(true), "sign!");
	CHECK_EQUAL(editor.redrawn, 1);
}
