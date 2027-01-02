// The conditions, in the order of the menu.
#include "Common.hpp"
#include "core/unicode.h"

using namespace pixeltext;

// ---- Text areas ----

bool Extension::IsShown(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found && found->isVisible();
}

// ---- Typing and pages: triggered by Extension::triggerEvents ----

bool Extension::isEventIn(const TCHAR* area)
{
	const std::string name = DarkEdif::TStringToUTF8(area);
	if (!name.empty() && !areas.has(name))
		areas.note("This event is for the text area \"" + name + "\", which does not exist now");
	return name.empty() || sameName(name, currentEvent.area);
}

bool Extension::OnTypingStarted(const TCHAR* area) { return isEventIn(area); }
bool Extension::OnLetterTyped(const TCHAR* area) { return isEventIn(area); }

bool Extension::OnCallTagReached(const TCHAR* area, const TCHAR* call)
{
	const std::string name = DarkEdif::TStringToUTF8(call);
	const bool reacts = isEventIn(area) && (name.empty() || sameName(name, currentEvent.call));
	callWasUsed = callWasUsed || reacts;
	return reacts;
}

bool Extension::OnWaitingForContinue(const TCHAR* area) { return isEventIn(area); }
bool Extension::OnDialogEnded(const TCHAR* area) { return isEventIn(area); }

// ---- Typing and pages: true for as long as it lasts ----

bool Extension::IsTyping(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found && found->isTyping();
}

bool Extension::IsWaitingForContinue(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found && found->isWaiting();
}

bool Extension::IsOnLastPage(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found && found->state().pageNumber() + 1 == static_cast<int>(found->state().layout().pages.size());
}

// ---- Position and size: never true for a hidden text area ----

bool Extension::IsMouseOver(const TCHAR* area)
{
	const TextArea* const found = find(area);
	const Point mouse = platform::mouse(rhPtr);
	return found && found->isVisible() && placeInFrame(*found).contains(mouse.x, mouse.y);
}

bool Extension::ObjectOverlaps(int objects, const TCHAR* area)
{
	const TextArea* const found = find(area);
	if (!found || !found->isVisible())
		return false;
	const Rect place = placeInFrame(*found);
	return platform::pickOnly(*this, objects, [&](const Rect& object) { return !common(object, place).empty(); });
}
