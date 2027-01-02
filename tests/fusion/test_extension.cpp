// The Fusion side: what the events of a game do with a Pixel Text object. The game is a stand-in, see DarkEdif.hpp.
#include "../../extension/Common.hpp"
#include "../../extension/Editor.hpp"
#include "../../extension/EditorWindows.hpp"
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

// What the user does in the windows of the editor. True: they click OK
static std::function<bool(Project&)> userInAreaWindow;
static std::function<bool(Kit&)> userInButtonWindow, userInKitWindow;
bool pixeltext::showAreaWindow(void*, Project& project) { return userInAreaWindow(project); }
bool pixeltext::showButtonWindow(void*, Kit& kit) { return userInButtonWindow(kit); }
bool pixeltext::showKitWindow(void*, Kit& kit) { return userInKitWindow(kit); }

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

// A frame with a Pixel Text object. Its text area is 10 letters wide and 3 lines high.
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
					events += std::string(events.empty() ? "" : " ") + name + ":" + text.TextAreaOfEvent() + text.NameInCallTag();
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
			if (hasSize)
				text.Display();
		}
	}
	std::string place(const char* area) { return std::to_string(text.TextAreaX(area)) + "," + std::to_string(text.TextAreaY(area)); }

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
	const bool hasSize = !object.rectangle.empty();       // Fusion never draws an object that has no size when it is created
	std::string events;
	std::function<void(int condition)> eventSheet;
};

TEST("The dialog of the example in the spec works with Fusion's events")
{
	Game game([](AreaSettings& settings) { settings.name = "dialog"; settings.shownAtStart = false; });
	CHECK(!game.text.IsShown("dialog"));
	game.text.SetText("dialog", "Hi[call=wave]!");
	game.text.ContinueText("dialog");                     // the same key in the same frame
	CHECK(game.text.IsShown("dialog") && game.text.IsTyping("dialog"));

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
	CHECK_EQUAL(std::string(game.text.LastTypedLetter("dialog")), "H");
	game.frames(2);
	CHECK_EQUAL(game.events, "started:dialog letter:dialog letter:dialog call:dialogwave letter:dialog waiting:dialog");
	CHECK(arrow && game.text.IsWaitingForContinue("dialog") && game.text.IsOnLastPage("dialog"));
	game.text.ContinueText("dialog");
	CHECK(game.text.IsShown("dialog"));                 // the event comes in the next frame
	game.frames(1);
	CHECK(!game.text.IsShown("dialog"));
	CHECK_EQUAL(std::string(game.text.TextAreaOfEvent()), "");  // no event is running any more
	CHECK_EQUAL(game.problems(), "Note: Text area \"dialog\": No event reacted to [call=wave]\n");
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
	Game game([](AreaSettings& settings) { settings.typingSpeed = 0; });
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

TEST("Positions are on the screen, or in the frame when the object follows the frame")
{
	Game game([](AreaSettings& settings) { settings.x = 25; settings.y = 36; settings.text = "A"; settings.typingSpeed = 0; });
	game.header.window = { 10, 20, 330, 260 };
	game.frames(1);
	CHECK_EQUAL(game.place("") + " " + game.drawnAt(), "25,36 25,36");
	CHECK_EQUAL(game.text.LineY("", 1), 36);
	game.object.x = 200;                                  // where the object is does not matter
	game.text.SetPosition("", 40, 41);
	game.frames(1);
	CHECK_EQUAL(game.place("") + " " + game.drawnAt(), "40,41 40,41");

	game.object.followsFrame = true;
	game.frames(1);
	CHECK_EQUAL(game.place("") + " " + game.drawnAt(), "40,41 30,21");
	CHECK(game.object.rectangle == game.header.window);   // so Fusion always draws the object
}

TEST("A text area follows an object, and lets go when the object is destroyed")
{
	Game game([](AreaSettings& settings) { settings.text = "A"; settings.typingSpeed = 0; });
	RunObject guard(game.header, 7, 200, 100);
	game.text.Runtime.objects[7] = &guard;
	game.text.AttachToObject("", &guard, 3, -10);
	game.frames(1);
	CHECK_EQUAL(game.drawnAt(), "203,90");
	guard.x = 150;                                        // moved after the object's own turn: there is no delay
	game.text.Display();
	CHECK_EQUAL(game.drawnAt(), "153,90");
	CHECK_EQUAL(game.place(""), "153,90");
	game.header.window = { 100, 50, 420, 290 };
	CHECK_EQUAL(game.place(""), "53,40");                 // on the screen
	game.object.followsFrame = true;
	CHECK_EQUAL(game.place(""), "153,90");
	game.object.followsFrame = false;
	game.header.window = { 0, 0, 320, 240 };

	game.text.DetachFromObject("");
	guard.x = 10;
	game.frames(1);
	CHECK_EQUAL(game.drawnAt(), "153,90");

	game.text.AttachToObject("", &guard, 0, 0);
	game.text.SetPosition("", 50, 60);                // also lets go
	guard.x = 80;
	CHECK_EQUAL(game.place(""), "50,60");

	game.text.AttachToObject("", &guard, 0, 0);
	game.text.Runtime.objects.clear();
	game.frames(1);
	CHECK(!game.text.IsShown(""));
	CHECK_EQUAL(game.drawnAt(), "nowhere");
}

TEST("Text areas can be created, copied and deleted by events")
{
	Game game([](AreaSettings& settings) { settings.typingSpeed = 0; settings.textColor = 0x112233; });
	game.text.CreateTextArea("damage", "", 60, 70);
	game.text.SetText("damage", "12");
	game.frames(1);
	CHECK_EQUAL(game.place("damage"), "60,70");
	CHECK_EQUAL(game.drawnAt(), "60,70");
	CHECK_EQUAL(game.header.screen.image.at(60, 70), 0xFF112233u);
	game.text.DeleteTextArea("damage");
	game.frames(1);
	CHECK_EQUAL(game.drawnAt(), "nowhere");
	CHECK_EQUAL(game.text.TextAreaWidth("damage"), 0);
	CHECK_EQUAL(game.problems(), "There is no text area \"damage\"\n");
}

TEST("The mouse is over a text area when it is in its rectangle")
{
	Game game([](AreaSettings& settings) { settings.x = 20; settings.y = 30; });
	game.header.window = { 1000, 0, 1320, 240 };
	const auto isOverAt = [&](int x, int y) { game.header.mouse = { x, y }; return game.text.IsMouseOver(""); };
	CHECK(isOverAt(1020, 30) && isOverAt(1119, 59));
	CHECK(!isOverAt(1019, 30) && !isOverAt(1120, 59) && !isOverAt(1119, 60));
	game.text.HideTextArea("");
	CHECK(!isOverAt(1020, 30));
	CHECK(!game.text.IsMouseOver("other"));
}

TEST("Only the objects that overlap the text area stay picked")
{
	Game game([](AreaSettings& settings) { settings.x = 20; settings.y = 30; });
	game.header.window = { 1000, 0, 1320, 240 };          // the text area is at 1020, 30 in the frame
	RunObject left(game.header, 7, 0, 0), touching(game.header, 8, 0, 0), inside(game.header, 9, 0, 0);
	left.rectangle = { 1004, 30, 1020, 46 };
	touching.rectangle = { 1005, 30, 1021, 46 };
	inside.rectangle = { 1050, 40, 1066, 56 };
	const std::vector<RunObject*> all{ &left, &touching, &inside }, overlapping{ &touching, &inside };
	auto& picked = game.header.picked[3];
	picked = all;
	CHECK(game.text.ObjectOverlaps(3, "") && picked == overlapping);
	picked = { &left };
	CHECK(!game.text.ObjectOverlaps(3, "") && picked.size() == 1);   // for a negated condition
	picked = all;
	game.text.HideTextArea("");
	CHECK(!game.text.ObjectOverlaps(3, "") && picked == all);
}

TEST("Every setting has an action")
{
	Game game([](AreaSettings& settings) { settings.x = 20; settings.y = 30; });
	game.text.SetText("", "one two");
	game.text.SetSize("", 40, 50);
	CHECK_EQUAL(game.text.NumberOfLines(""), 2);
	game.text.SetAutoSize("", 1);
	CHECK_EQUAL(game.text.TextAreaWidth(""), 70);
	game.text.SetPadding("", 3);
	CHECK_EQUAL(game.text.TextAreaWidth(""), 76);
	game.text.SetTextSize("", 1.5f);
	CHECK_EQUAL(game.text.TextWidth(""), 105);
	game.text.SetLineSpacing("", 4);
	game.text.SetTypingSpeed("", 0);
	game.text.SetText("", "a\nb");
	CHECK_EQUAL(game.text.TextHeight(""), 34);
	CHECK_EQUAL(game.text.NumberOfLettersShown(""), 2);
	game.text.SetAutoSize("", 99);                             // the nearest choice
	CHECK_EQUAL(game.text.NumberOfLines(""), 2);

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
	CHECK_EQUAL(game.problems(), "Text area \"main\": The auto size is out of range, so the nearest possible one is used\n");
}

TEST("Pages, sentences, speed and the waiting symbol can be set by events")
{
	Game game;
	game.text.SetTypingSpeed("", 0.5f);
	game.text.SetEndPagesAtSentences("", 0);
	game.text.SetPageScroll("", 4);
	game.text.SetWaitingSymbol("", "v");
	game.text.SetWaitingSymbolPosition("", 0, 100, 20);   // to the right of the text area, and below it
	game.text.SetAlignment("", 2);
	game.text.SetVerticalAlignment("", 2);
	game.text.SetText("", "a b[page]c");
	game.text.PauseTyping("");
	game.frames(5);
	CHECK_EQUAL(game.text.NumberOfLettersShown(""), 0);
	game.text.ResumeTyping("");
	game.frames(2);
	CHECK_EQUAL(game.text.NumberOfLettersShown(""), 3);
	CHECK_EQUAL(game.text.CurrentPage("") * 10 + game.text.NumberOfPages(""), 12);
	CHECK(game.header.screen.image.at(100, 40) != 0);
	game.text.ContinueText("");
	game.frames(3);
	CHECK_EQUAL(game.text.NumberOfLettersShown(""), 0);         // still scrolling
	game.frames(1);
	CHECK_EQUAL(game.text.NumberOfLettersShown(""), 1);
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

TEST("Tags in a text can be ignored")
{
	Game game([](AreaSettings& settings) { settings.typingSpeed = 0; });
	game.text.SetText("", game.text.IgnoreTags("[b]"));
	CHECK_EQUAL(game.text.NumberOfLettersShown(""), 3);
}

TEST("A picture is made again only when the text area changes")
{
	Game game([](AreaSettings& settings) { settings.text = "A"; settings.typingSpeed = 0; });
	const auto drawnWhenAt = [&](int x)
	{
		game.text.SetPosition("", x, 30);
		game.frames(1);
		return game.drawnAt();
	};
	CHECK_EQUAL(drawnWhenAt(20), "20,30");
	CHECK_EQUAL(drawnWhenAt(-5), "0,30");                 // partly outside the window
	CHECK_EQUAL(drawnWhenAt(316), "316,30");
	CHECK_EQUAL(drawnWhenAt(5000), "nowhere");
}

TEST("The debugger lists the text areas and the last problem")
{
	Game game;
	game.text.SetText("", "Hello");
	game.text.CreateTextArea("other", "", 0, 0);
	game.text.HideTextArea("nobody");
	game.frames(1);
	game.text.DeleteTextArea("other");
	game.frames(15);
	std::string lines;
	for (const auto& line : game.text.FusionDebugger.lines)
		lines += line.title + line.text + "\n";
	CHECK_EQUAL(lines,
		"Last problem: There is no text area \"nobody\"\n"
		"Drawn: 15 of 16 frames, object at 20, 30, window at 0, 0 with 320 x 240 pixels\n"
		"main: waiting for Continue, page 1 of 1, at 0, 0, font Blocks: Hello\n"
		"other: deleted\n");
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
	CHECK(project.kit.fonts.find("Blocks") != nullptr);

	object.data->projectSize += 1;                        // damaged
	CHECK_EQUAL(readObject(object.data, error).areas.front().name + ": " + error, "main: The settings of this Pixel Text object are damaged");
}

TEST("A new object has one text area")
{
	auto* const data = static_cast<EDITDATA*>(std::calloc(1, sizeof(EDITDATA)));
	data->eHeader.extSize = sizeof(EDITDATA);
	std::string error;
	CHECK(readObject(data, error).areas == Project{}.areas);
	CHECK_EQUAL(error, "");
	std::free(data);
}

TEST("The Text areas window changes the object only after OK")
{
	SavedObject object(Stage::project([](AreaSettings& settings) { settings.name = "sign"; }));
	mv editor;
	std::string error;
	const auto nameAfter = [&](bool ok)
	{
		userInAreaWindow = [&](Project& project)
		{
			project.areas[0].name += "!";
			return ok;
		};
		CHECK_EQUAL(editTextAreas(&editor, object.data), ok);
		return readObject(object.data, error).areas[0].name;
	};
	CHECK_EQUAL(nameAfter(false), "sign");
	CHECK_EQUAL(nameAfter(true), "sign!");
}

TEST("Each button in the Properties panel opens its own window")
{
	SavedObject object(Project{});
	mv editor;
	std::string opened;
	userInAreaWindow = [&](Project&) { return opened += "areas ", false; };
	userInButtonWindow = [&](Kit& kit) { return opened += "buttons ", kit.buttons.addButton("jump"), true; };
	userInKitWindow = [&](Kit& kit) { return opened += "kit ", kit.icons.add(square("coin", 4, 0xFF0000)), true; };
	for (const char* title : { "Text areas", "Buttons", "Import/Export", "" })
		editProperty(&editor, object.data, title);
	CHECK_EQUAL(opened, "areas buttons kit ");
	std::string error;
	const Kit kit = readObject(object.data, error).kit;
	CHECK(kit.buttons.findButton("jump") && kit.icons.find("coin"));
}

TEST("Events change the controller, a button, and back")
{
	Project project = Stage::project([](AreaSettings& settings) { settings.typingSpeed = 0; settings.text = "[button=jump]"; });
	project.kit.buttons = twoControllers();
	Game game(project);
	const auto width = [&] { return game.text.TextWidth("main"); };
	CHECK_EQUAL(width(), 9);                               // "a" on xbox
	game.text.SetController("Keyboard");
	CHECK_EQUAL(width(), 21);                              // "space"
	game.text.SetButton("jump", "", "x");
	CHECK_EQUAL(width(), 11);
	game.text.SetButton("jump", "xbox", "b");
	CHECK_EQUAL(width(), 11);                              // still the keyboard
	game.text.SetController("xbox");
	CHECK_EQUAL(width(), 13);
	CHECK_EQUAL(game.problems(), "Note: The controller \"keyboard\" has no picture for these buttons: map\n");
	game.text.FusionDebugger.log.clear();
	game.text.ResetButtons();
	CHECK_EQUAL(width(), 9);
	game.text.SetController("gamepad");
	game.text.SetButton("jmp", "xbox", "a");
	game.text.SetButton("jump", "pad", "a");
	game.text.SetButton("jump", "xbox", "space");
	CHECK_EQUAL(width(), 9);
	CHECK_EQUAL(game.problems(), "There is no controller \"gamepad\"\nThere is no button \"jmp\"\n"
		"There is no controller \"pad\"\nThe controller \"xbox\" has no picture \"space\"\n");
}

TEST("Animated pictures keep their speed at every frame rate")
{
	for (const int framesPerSecond : { 25, 50, 100 })
	{
		Project project = Stage::project([](AreaSettings& settings) { settings.typingSpeed = 0; settings.text = "[icon=blink]"; });
		project.kit.icons.add(blinking("blink", 20));      // hundredths of a second for each of its two frames
		Game game(project);
		game.header.framesPerSecond = framesPerSecond;
		Extension text(&game.object, game.saved.data, nullptr);
		int changes = 0;
		std::uint32_t before = 0;
		for (int i = 0; i < framesPerSecond; ++i)          // one second
		{
			text.Handle();
			game.header.screen = { Image(320, 240) };
			text.Display();
			const std::uint32_t now = game.header.screen.image.at(1, 4);
			changes += now != before && i > 0;
			before = now;
		}
		CHECK_EQUAL(changes, 5);
	}
}

TEST("Warnings have the number of the event that they come from")
{
	Game game([](AreaSettings& settings) { settings.typingSpeed = 100; });
	DarkEdif::runningEvent = 42;
	game.text.HideTextArea("other");
	game.text.SetTextSize("", 1000);
	CHECK_EQUAL(game.problems(), "Event 42: There is no text area \"other\"\n"
		"Event 42: Text area \"main\": The text size is out of range, so the nearest possible one is used\n");
	game.text.FusionDebugger.log.clear();

	game.text.SetText("", "[call=door]");                 // no event reacts, which is found out while no event runs
	CHECK_EQUAL(game.problems(), "Note: Text area \"main\": No event reacted to [call=door]\n");
	game.text.FusionDebugger.log.clear();

	game.eventSheet = [&](int condition)
	{
		if (condition == condition::OnCallTagReached)
			game.text.OnCallTagReached("mian", "window") || game.text.OnCallTagReached("main", "window");
	};
	game.text.SetText("", "[call=window]");
	CHECK_EQUAL(game.problems() + game.problems(), "Event 42: Note: This event is for the text area \"mian\", which does not exist now\n"
		"Event 42: Note: This event is for the text area \"mian\", which does not exist now\n");   // the same log twice
	DarkEdif::runningEvent = -1;
}

TEST("The property turns the output window off, and the debugger still shows the last problem")
{
	SavedObject saved{ Project{} };
	saved.data->Props.unchecked[0] = 1;
	RunHeader header;
	RunObject object{ header, 1, 0, 0 };
	Extension text{ &object, saved.data, nullptr };
	text.HideTextArea("other");
	text.Handle();
	CHECK_EQUAL(text.FusionDebugger.log, "");
	CHECK_EQUAL(text.FusionDebugger.lines.front().text, "There is no text area \"other\"");
}

TEST("An object of an older version keeps its text areas, whatever the size of the new properties")
{
	Project project;
	project.areas.front().text = "Still here";
	SavedObject old(project);
	old.data->objSize = { 32, 31 };
	constexpr std::uint32_t moreProperties = 9;
	const std::uint32_t sizeBefore = sizeof(EDITDATA) + moreProperties, room = EDITDATA::RoomBehindProps(old.data);
	auto* const fresh = static_cast<EDITDATA*>(std::calloc(1, sizeBefore + room));
	fresh->eHeader.extSize = fresh->eHeader.extMaxSize = sizeBefore;
	CHECK(EDITDATA::MigrateMiddle(nullptr, old.data, fresh));
	std::string error;
	CHECK_EQUAL(readObject(fresh, error).areas.front().text + error, "Still here");
	CHECK_EQUAL(fresh->eHeader.extSize, sizeBefore + room);
	CHECK_EQUAL(fresh->eHeader.extMaxSize, sizeBefore + room);
	CHECK_EQUAL(fresh->objSize.height, 31);
	std::free(fresh);
	CHECK_EQUAL(EDITDATA::RoomBehindProps(nullptr), 0u);
}
