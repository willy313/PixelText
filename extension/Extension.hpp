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
	static const int Version = 1;   // must not change, see ObjectData.hpp

	static constexpr OEFLAGS OEFLAGS = OEFLAGS::MANUAL_DISPLAY_EXT | OEFLAGS::SPRITES | OEFLAGS::VALUES | OEFLAGS::BACK_SAVE
		| OEFLAGS::NEVER_KILL | OEFLAGS::NEVER_SLEEP | OEFLAGS::SCROLLING_INDEPENDENT;
	// The options that Fusion shows for the object: "Follow the frame", and the tab with effects
	static constexpr OEPREFS OEPREFS = OEPREFS::BACK_SAVE | OEPREFS::FINE_COLLISIONS | OEPREFS::INK_EFFECTS
		| OEPREFS::SCROLLING_INDEPENDENT;

	Extension(RunObject* const rdPtr, const EDITDATA* const edPtr, const CreateObjectInfo* const cobPtr);
	~Extension();

	DarkEdif::FusionDebugger FusionDebugger;

	// ---- Actions (Actions.cpp) ----
	void SetText(const TCHAR* area, const TCHAR* text);
	void ContinueText(const TCHAR* area);
	void PauseTyping(const TCHAR* area);
	void ResumeTyping(const TCHAR* area);

	void CreateTextArea(const TCHAR* newArea, const TCHAR* areaToCopy, int x, int y);
	void DestroyTextArea(const TCHAR* area);
	void SetAreaPosition(const TCHAR* area, int x, int y);
	void SetAreaSize(const TCHAR* area, int width, int height);
	void SetFit(const TCHAR* area, int fit);
	void AttachToObject(const TCHAR* area, RunObject* object, int offsetX, int offsetY);
	void DetachFromObject(const TCHAR* area);
	void ShowTextArea(const TCHAR* area);
	void HideTextArea(const TCHAR* area);

	void SetHowTextAppears(const TCHAR* area, int letterByLetter);
	void SetTypingSpeed(const TCHAR* area, float framesPerLetter);
	void SetEndPagesAtSentences(const TCHAR* area, int on);
	void SetPageTransition(const TCHAR* area, int transition);
	void SetWaitingSymbol(const TCHAR* area, const TCHAR* symbol);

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

	// ---- Conditions (Conditions.cpp) ----
	bool OnTypingStarted(const TCHAR* area);
	bool OnWaitingForContinue(const TCHAR* area);
	bool OnDialogEnded(const TCHAR* area);
	bool OnCallTagReached(const TCHAR* area, const TCHAR* call);
	bool OnLetterTyped(const TCHAR* area);
	bool IsTyping(const TCHAR* area);
	bool IsWaitingForContinue(const TCHAR* area);
	bool IsVisible(const TCHAR* area);
	bool IsOnLastPage(const TCHAR* area);
	bool IsMouseOver(const TCHAR* area);

	// ---- Expressions (Expressions.cpp) ----
	int VisibleLetters(const TCHAR* area);
	const TCHAR* LastLetter(const TCHAR* area);
	int LineCount(const TCHAR* area);
	int LineY(const TCHAR* area, int line);
	int TextWidth(const TCHAR* area);
	int TextHeight(const TCHAR* area);
	const TCHAR* CallName();
	const TCHAR* PlainText(const TCHAR* text);
	int Page(const TCHAR* area);
	int PageCount(const TCHAR* area);
	int AreaX(const TCHAR* area);
	int AreaY(const TCHAR* area);
	int AreaWidth(const TCHAR* area);
	int AreaHeight(const TCHAR* area);
	const TCHAR* EventArea();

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
	bool isEventIn(const TCHAR* area) const;     // empty = any text area
	void triggerEvents();

	// ---- Positions ----
	// Text areas are measured from the Pixel Text object, or from the object that they follow (core/text_area.h).
	// Events measure from the corner of the window, or from the corner of the frame with "Follow the frame" on.
	pixeltext::Point placeInFrame(const pixeltext::TextArea& area);   // of the point that the text area is measured from
	pixeltext::Point placeInEvents(const pixeltext::TextArea& area);
	void detach(pixeltext::TextArea& area);      // it stays where it is
	void letGoOfDestroyedObjects();

	// ---- Fonts ----
	std::string useFont(const TCHAR* fontOrFile);   // its name in the object

	// ---- Drawing ----
	struct DrawnArea
	{
		unsigned looks = 0;                      // of the text area when the picture was made
		pixeltext::Rect part;                    // of its drawnArea() that is in the picture
		std::unique_ptr<platform::Picture> picture;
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
	void updateDebugger();
};
