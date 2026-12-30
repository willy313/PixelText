#include "Common.hpp"
#include "ObjectData.hpp"

using namespace pixeltext;

Extension::Extension(RunObject* const object, const EDITDATA* const edPtr, const CreateObjectInfo* const)
	: rhPtr(object->get_rHo()->get_AdRunHeader()), rdPtr(object), Runtime(this), FusionDebugger(this),
	  areas(readObject(edPtr, dataError))
{
	// Written by menus.py
	LinkAction(0, SetText);
	LinkAction(1, ContinueText);
	LinkAction(2, PauseTyping);
	LinkAction(3, ResumeTyping);
	LinkAction(4, CreateTextArea);
	LinkAction(5, DestroyTextArea);
	LinkAction(6, SetAreaPosition);
	LinkAction(7, SetAreaSize);
	LinkAction(8, SetFit);
	LinkAction(9, AttachToObject);
	LinkAction(10, DetachFromObject);
	LinkAction(11, ShowTextArea);
	LinkAction(12, HideTextArea);
	LinkAction(13, SetHowTextAppears);
	LinkAction(14, SetTypingSpeed);
	LinkAction(15, SetEndPagesAtSentences);
	LinkAction(16, SetPageTransition);
	LinkAction(17, SetWaitingSymbol);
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
	LinkCondition(0, OnTypingStarted);
	LinkCondition(1, OnWaitingForContinue);
	LinkCondition(2, OnDialogEnded);
	LinkCondition(3, OnCallTagReached);
	LinkCondition(4, OnLetterTyped);
	LinkCondition(5, IsTyping);
	LinkCondition(6, IsWaitingForContinue);
	LinkCondition(7, IsVisible);
	LinkCondition(8, IsOnLastPage);
	LinkCondition(9, IsMouseOver);
	LinkExpression(0, VisibleLetters);
	LinkExpression(1, LastLetter);
	LinkExpression(2, LineCount);
	LinkExpression(3, LineY);
	LinkExpression(4, TextWidth);
	LinkExpression(5, TextHeight);
	LinkExpression(6, CallName);
	LinkExpression(7, PlainText);
	LinkExpression(8, Page);
	LinkExpression(9, PageCount);
	LinkExpression(10, AreaX);
	LinkExpression(11, AreaY);
	LinkExpression(12, AreaWidth);
	LinkExpression(13, AreaHeight);
	LinkExpression(14, EventArea);
	// End of the links

	// Already here: Fusion never draws an object that has no size when it is created
	platform::coverWindow(rdPtr, platform::window(rhPtr));
	if (!dataError.empty())
		areas.warn(dataError);
}

// The SDK's build tool looks for the links between the constructor and this line, so it must stay here
Extension::~Extension() = default;

// ---- Every frame ----

REFLAG Extension::Handle()
{
	platform::coverWindow(rdPtr, platform::window(rhPtr));
	++framesRun;
	letGoOfDestroyedObjects();
	areas.update();
	triggerEvents();
	updateDebugger();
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
		Runtime.GenerateEvent(conditionFor(currentEvent.kind));
	}
	currentEvent = {};
}

// ---- Text areas by name ----

TextArea* Extension::find(const TCHAR* area) { return areas.find(DarkEdif::TStringToUTF8(area)); }

// ---- Positions ----

Point Extension::placeInFrame(const TextArea& area)
{
	const RunObjectMultiPlatPtr followed = area.followed != 0 ? Runtime.RunObjPtrFromFixed(area.followed) : nullptr;
	const auto* place = (followed ? followed : rdPtr)->get_rHo();
	return { place->get_X(), place->get_Y() };
}

Point Extension::placeInEvents(const TextArea& area)
{
	Point place = placeInFrame(area);
	if (!platform::followsFrame(rdPtr))
	{
		const Rect window = platform::window(rhPtr);
		place = { place.x - window.left, place.y - window.top };
	}
	return place;
}

void Extension::detach(TextArea& area)
{
	const Point before = placeInFrame(area);
	area.followed = 0;
	const Point after = placeInFrame(area);
	area.moveTo(area.settings().x + before.x - after.x, area.settings().y + before.y - after.y);
}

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
		const Point place = placeInFrame(area);
		const Rect whole = area.drawnArea();
		const Rect onScreen = moved(whole, place.x - window.left, place.y - window.top);
		const Rect shown = common(onScreen, visible);
		if (!area.isVisible() || shown.empty())
			continue;

		DrawnArea& last = drawn[i];
		const Rect part = moved(shown, -onScreen.left, -onScreen.top);
		if (!last.picture || last.looks != area.looks() || last.part != part)
		{
			Image image(part.width(), part.height());
			area.draw(image, whole.left + part.left, whole.top + part.top);
			last = { area.looks(), part, std::make_unique<platform::Picture>(rhPtr, image) };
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
