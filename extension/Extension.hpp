// A Pixel Text object in a running game. It passes events to the text areas (core/), and draws them.
#pragma once
#include "DarkEdif.hpp"
#include "MenuIds.hpp"
#include "Platform.hpp"
#include "core/area_list.h"
#include <deque>

class Extension final
{
public:
	// ---- What DarkEdif needs (do not reorder) ----
	RunHeader* rhPtr;
	RunObjectMultiPlatPtr rdPtr;
	Edif::Runtime Runtime;

	static const int MinimumBuild = 254;
	static const int Version = 2;   // one higher for each change of the properties in menus.py, see docs/building.md

	static constexpr OEFLAGS OEFLAGS = OEFLAGS::MANUAL_DISPLAY_EXT | OEFLAGS::SPRITES | OEFLAGS::VALUES | OEFLAGS::BACK_SAVE
		| OEFLAGS::NEVER_KILL | OEFLAGS::NEVER_SLEEP | OEFLAGS::SCROLLING_INDEPENDENT;
	// The options that Fusion shows for the object: "Follow the frame", and the tab with effects
	static constexpr OEPREFS OEPREFS = OEPREFS::BACK_SAVE | OEPREFS::FINE_COLLISIONS | OEPREFS::INK_EFFECTS
		| OEPREFS::SCROLLING_INDEPENDENT;

	Extension(RunObject* const rdPtr, const EDITDATA* const edPtr, const CreateObjectInfo* const cobPtr);
	~Extension();

	DarkEdif::FusionDebugger FusionDebugger;

	// ---- Actions (Actions.cpp) ----
	void CreateTextArea(const TCHAR* newArea, const TCHAR* areaToCopy, int x, int y);
	void DeleteTextArea(const TCHAR* area);
	void ShowTextArea(const TCHAR* area);
	void HideTextArea(const TCHAR* area);

	void SetText(const TCHAR* area, const TCHAR* text);

	void ContinueText(const TCHAR* area);
	void PauseTyping(const TCHAR* area);
	void ResumeTyping(const TCHAR* area);
	void SetTypingSpeed(const TCHAR* area, float framesPerLetter);
	void SetPageScroll(const TCHAR* area, int frames);
	void SetWaitingSymbol(const TCHAR* area, const TCHAR* symbol);
	void SetWaitingSymbolPosition(const TCHAR* area, int position, int offsetX, int offsetY);
	void SetEndPagesAtSentences(const TCHAR* area, int on);

	void SetPosition(const TCHAR* area, int x, int y);
	void SetSize(const TCHAR* area, int width, int height);
	void SetAutoSize(const TCHAR* area, int autoSize);
	void AttachToObject(const TCHAR* area, RunObject* object, int offsetX, int offsetY);
	void DetachFromObject(const TCHAR* area);

	void SetFont(const TCHAR* area, const TCHAR* font);
	void SetRubyFont(const TCHAR* area, const TCHAR* font);
	void SetTextSize(const TCHAR* area, float size);
	void SetTextColor(const TCHAR* area, int color);
	void SetAlignment(const TCHAR* area, int alignment);
	void SetVerticalAlignment(const TCHAR* area, int alignment);
	void SetLineSpacing(const TCHAR* area, int pixels);
	void SetPadding(const TCHAR* area, int pixels);
	void SetOutline(const TCHAR* area, int on, int color);
	void SetShadow(const TCHAR* area, int color, int offsetX, int offsetY);

	void SetController(const TCHAR* controller);
	void SetButton(const TCHAR* button, const TCHAR* controller, const TCHAR* picture);
	void ResetButtons();

	// ---- Conditions (Conditions.cpp) ----
	bool IsShown(const TCHAR* area);

	bool OnTypingStarted(const TCHAR* area);
	bool OnLetterTyped(const TCHAR* area);
	bool OnCallTagReached(const TCHAR* area, const TCHAR* call);
	bool OnWaitingForContinue(const TCHAR* area);
	bool OnDialogEnded(const TCHAR* area);
	bool IsTyping(const TCHAR* area);
	bool IsWaitingForContinue(const TCHAR* area);
	bool IsOnLastPage(const TCHAR* area);

	bool IsMouseOver(const TCHAR* area);
	bool ObjectOverlaps(int objects, const TCHAR* area);   // the number of the objects' type or qualifier in Fusion's list

	// ---- Expressions (Expressions.cpp) ----
	const TCHAR* TextAreaOfEvent();

	int TextWidth(const TCHAR* area);
	int TextHeight(const TCHAR* area);
	int NumberOfLines(const TCHAR* area);
	int LineY(const TCHAR* area, int line);
	const TCHAR* IgnoreTags(const TCHAR* text);

	int NumberOfLettersShown(const TCHAR* area);
	const TCHAR* LastTypedLetter(const TCHAR* area);
	int CurrentPage(const TCHAR* area);
	int NumberOfPages(const TCHAR* area);
	const TCHAR* NameInCallTag();

	int TextAreaX(const TCHAR* area);
	int TextAreaY(const TCHAR* area);
	int TextAreaWidth(const TCHAR* area);
	int TextAreaHeight(const TCHAR* area);

	// ---- What Fusion calls ----
	REFLAG Handle();                             // once per frame
	void Display();
	void GetZoneInfos() {}
	DarkEdif::Surface* GetDisplaySurface() { return nullptr; }   // Display() draws instead
	DarkEdif::CollisionMask* GetCollisionMask(std::uint32_t flags);
	void UnlinkedAction(int ID);
	long UnlinkedCondition(int ID);
	long UnlinkedExpression(int ID);

private:
	// ---- The text areas ----
	std::string dataError;                       // why the saved text areas could not be read
	pixeltext::AreaList areas;
	pixeltext::Event currentEvent{};             // the one that the "On ..." conditions are being triggered for

	pixeltext::TextArea* find(const TCHAR* area);
	template <class Change> void change(const TCHAR* area, Change change);
	bool isEventIn(const TCHAR* area);           // empty = any text area
	void triggerEvents();
	bool callWasUsed = false;                    // whether an event reacted to the [call] tag
	bool eventsRun = true;                       // false while the object does its own work, once per frame

	// ---- Positions ----
	// The user measures positions from the corner of the window, or with "Follow the frame" on from the corner of the frame.
	// A text area that is attached to an object is measured from that object (core/text_area.h).
	pixeltext::Point corner();                                  // where the user's position 0, 0 is in the frame
	pixeltext::Point origin(const pixeltext::TextArea& area);   // what the text area is measured from, in the frame
	pixeltext::Rect placeInFrame(const pixeltext::TextArea& area);
	pixeltext::Rect placeForUser(const pixeltext::TextArea& area);
	void letGoOfDestroyedObjects();

	// ---- Fonts ----
	std::string useFont(const TCHAR* fontOrFile);   // its name in the object

	// ---- Drawing ----
	struct DrawnArea
	{
		unsigned looks = 0;                      // of the text area when the picture was made
		pixeltext::Rect part;                    // of its drawnArea() that is in the picture
		std::unique_ptr<platform::ScreenImage> picture;
	};
	std::vector<DrawnArea> drawn;                // in the order of the text areas
	platform::Screen screen;
	std::unique_ptr<DarkEdif::CollisionMask> mask;
	pixeltext::Rect maskFor;                     // the window that the mask was made for
	void drawAreas(DarkEdif::Surface& target);

	// ---- The debugger (Debugger.cpp) ----
	std::deque<std::string> listedInDebugger;    // the debugger keeps pointers to these names, and a deque never moves them
	int framesUntilListed = 0;
	int framesRun = 0, framesDrawn = 0;
	bool sendsErrors = false;                    // to the output window
	void updateDebugger();
};
