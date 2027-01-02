#include "Common.hpp"
#include "ObjectData.hpp"

using namespace pixeltext;

Extension::Extension(RunObject* const object, const EDITDATA* const edPtr, const CreateObjectInfo* const)
	: rhPtr(object->get_rHo()->get_AdRunHeader()), rdPtr(object), Runtime(this), FusionDebugger(this),
	  areas(readObject(edPtr, dataError))
{
	// Written by menus.py
	LinkAction(0, CreateTextArea);
	LinkAction(1, DeleteTextArea);
	LinkAction(2, ShowTextArea);
	LinkAction(3, HideTextArea);
	LinkAction(4, SetText);
	LinkAction(5, ContinueText);
	LinkAction(6, PauseTyping);
	LinkAction(7, ResumeTyping);
	LinkAction(8, SetTypingSpeed);
	LinkAction(9, SetPageScroll);
	LinkAction(10, SetWaitingSymbol);
	LinkAction(11, SetWaitingSymbolPosition);
	LinkAction(12, SetEndPagesAtSentences);
	LinkAction(13, SetPosition);
	LinkAction(14, SetSize);
	LinkAction(15, SetAutoSize);
	LinkAction(16, AttachToObject);
	LinkAction(17, DetachFromObject);
	LinkAction(18, SetFont);
	LinkAction(19, SetRubyFont);
	LinkAction(20, SetTextSize);
	LinkAction(21, SetTextColor);
	LinkAction(22, SetAlignment);
	LinkAction(23, SetVerticalAlignment);
	LinkAction(24, SetLineSpacing);
	LinkAction(25, SetPadding);
	LinkAction(26, SetOutline);
	LinkAction(27, SetShadow);
	LinkAction(28, SetController);
	LinkAction(29, SetButton);
	LinkAction(30, ResetButtons);
	LinkCondition(0, IsShown);
	LinkCondition(1, OnTypingStarted);
	LinkCondition(2, OnLetterTyped);
	LinkCondition(3, OnCallTagReached);
	LinkCondition(4, OnWaitingForContinue);
	LinkCondition(5, OnDialogEnded);
	LinkCondition(6, IsTyping);
	LinkCondition(7, IsWaitingForContinue);
	LinkCondition(8, IsOnLastPage);
	LinkCondition(9, IsMouseOver);
	LinkCondition(10, ObjectOverlaps);
	LinkExpression(0, TextAreaOfEvent);
	LinkExpression(1, TextWidth);
	LinkExpression(2, TextHeight);
	LinkExpression(3, NumberOfLines);
	LinkExpression(4, LineY);
	LinkExpression(5, IgnoreTags);
	LinkExpression(6, NumberOfLettersShown);
	LinkExpression(7, LastTypedLetter);
	LinkExpression(8, CurrentPage);
	LinkExpression(9, NumberOfPages);
	LinkExpression(10, NameInCallTag);
	LinkExpression(11, TextAreaX);
	LinkExpression(12, TextAreaY);
	LinkExpression(13, TextAreaWidth);
	LinkExpression(14, TextAreaHeight);
	// End of the links

	areas.framesPerSecond = platform::framesPerSecond(rhPtr);

	// Already here: Fusion never draws an object that has no size when it is created
	platform::coverWindow(rdPtr, platform::window(rhPtr));
	if (!dataError.empty())
		areas.warn(dataError);
	areas.noteMissingPictures();
#if EditorBuild
	sendsErrors = edPtr->Props.IsPropChecked("Send errors to output window");   // the title in menus.py
	areas.tellCurrentEvent([this] { return eventsRun ? DarkEdif::GetCurrentFusionEventNum(this) : 0; });
#endif
}

// The SDK's build tool looks for the links between the constructor and this line, so it must stay here
Extension::~Extension() = default;

// ---- Every frame ----

REFLAG Extension::Handle()
{
	eventsRun = false;
	platform::coverWindow(rdPtr, platform::window(rhPtr));
	++framesRun;
	letGoOfDestroyedObjects();
	areas.update();
	triggerEvents();
	updateDebugger();
	eventsRun = true;
	return REFLAG::DISPLAY;
}

// Each event runs the user's actions at once. What these actions raise waits in the list until the next frame.
void Extension::triggerEvents()
{
	const auto conditionFor = [](EventKind kind)
	{
		switch (kind)
		{
		case EventKind::TypingStarted: return condition::OnTypingStarted;
		case EventKind::LetterTyped: return condition::OnLetterTyped;
		case EventKind::CallReached: return condition::OnCallTagReached;
		case EventKind::WaitingForContinue: return condition::OnWaitingForContinue;
		default: return condition::OnDialogEnded;
		}
	};
	for (Event& event : areas.takeEvents())
	{
		currentEvent = std::move(event);
		callWasUsed = false;
		eventsRun = true;
		Runtime.GenerateEvent(conditionFor(currentEvent.kind));
		eventsRun = false;
		if (currentEvent.kind == EventKind::CallReached && !callWasUsed)
			areas.note("Text area \"" + currentEvent.area + "\": No event reacted to [call=" + currentEvent.call + "]");
	}
	currentEvent = {};
}

// ---- Text areas by name ----

TextArea* Extension::find(const TCHAR* area) { return areas.find(DarkEdif::TStringToUTF8(area)); }

// ---- Positions ----

Point Extension::corner()
{
	const Rect window = platform::window(rhPtr);
	return platform::followsFrame(rdPtr) ? Point{} : Point{ window.left, window.top };
}

Point Extension::origin(const TextArea& area)
{
	const RunObjectMultiPlatPtr followed = area.followed != 0 ? Runtime.RunObjPtrFromFixed(area.followed) : nullptr;
	return followed ? Point{ followed->get_rHo()->get_X(), followed->get_rHo()->get_Y() } : corner();
}

Rect Extension::placeInFrame(const TextArea& area) { return moved(area.area(), origin(area).x, origin(area).y); }
Rect Extension::placeForUser(const TextArea& area) { return moved(placeInFrame(area), -corner().x, -corner().y); }

void Extension::letGoOfDestroyedObjects()
{
	for (const auto& area : areas.all())
		if (area->followed != 0 && !Runtime.RunObjPtrFromFixed(area->followed))
		{
			area->followed = 0;
			area->hide();
		}
}

// ---- Drawing ----

void Extension::Display()
{
	++framesDrawn;
	letGoOfDestroyedObjects();
	screen.show(rhPtr, rdPtr, [this](DarkEdif::Surface& target) { drawAreas(target); });
}

// Each text area has a picture of its own. A new one is made only when the text area looks different, or when another part
// of it comes into the window.
void Extension::drawAreas(DarkEdif::Surface& target)
{
	const Rect window = platform::window(rhPtr);
	const Rect visible{ 0, 0, window.width(), window.height() };
	drawn.resize(areas.all().size());
	for (std::size_t i = 0; i < drawn.size(); ++i)
	{
		TextArea& area = *areas.all()[i];
		const Point from = origin(area);
		const Rect whole = area.drawnArea();
		const Rect onScreen = moved(whole, from.x - window.left, from.y - window.top);
		const Rect shown = common(onScreen, visible);
		if (!area.isVisible() || shown.empty())
			continue;

		DrawnArea& last = drawn[i];
		const Rect part = moved(shown, -onScreen.left, -onScreen.top);
		if (!last.picture || last.looks != area.looks() || last.part != part)
		{
			Image image(part.width(), part.height());
			area.draw(image, whole.left + part.left, whole.top + part.top);
			last = { area.looks(), part, std::make_unique<platform::ScreenImage>(rhPtr, image) };
		}
		last.picture->draw(target, shown.left, shown.top);
	}
}

DarkEdif::CollisionMask* Extension::GetCollisionMask(std::uint32_t)
{
	const Rect window = platform::window(rhPtr);
	const Rect size{ 0, 0, window.width(), window.height() };
	if (!mask || size != maskFor)
	{
		mask = platform::emptyMask(size.width(), size.height());
		maskFor = size;
	}
	return mask.get();
}

// ---- Events made with another version of the extension ----

void Extension::UnlinkedAction(int ID)
{
	DarkEdif::MsgBox::Error(_T("Pixel Text"), _T("This version of Pixel Text has no action %d. Please install the newest version."), ID);
}

long Extension::UnlinkedCondition(int ID)
{
	DarkEdif::MsgBox::Error(_T("Pixel Text"), _T("This version of Pixel Text has no condition %d. Please install the newest version."), ID);
	return 0;
}

long Extension::UnlinkedExpression(int ID)
{
	DarkEdif::MsgBox::Error(_T("Pixel Text"), _T("This version of Pixel Text has no expression %d. Please install the newest version."), ID);
	const bool isText = static_cast<std::size_t>(ID) < Edif::SDK->ExpressionInfos.size()
		&& Edif::SDK->ExpressionInfos[ID]->Flags.ef == ExpReturnType::String;
	return isText ? (long)Runtime.CopyString(_T("")) : 0;
}
