// The conditions, in the order of the menu.
#include "Common.hpp"
#include "core/unicode.h"

using namespace pixeltext;

// ---- Text: triggered by Extension::triggerEvents ----

bool Extension::isEventIn(const TCHAR* area) const
{
	const std::string name = DarkEdif::TStringToUTF8(area);
	return name.empty() || sameName(name, currentEvent.area);
}

bool Extension::OnTypingStarted(const TCHAR* area) { return isEventIn(area); }
bool Extension::OnWaitingForContinue(const TCHAR* area) { return isEventIn(area); }
bool Extension::OnDialogEnded(const TCHAR* area) { return isEventIn(area); }
bool Extension::OnLetterTyped(const TCHAR* area) { return isEventIn(area); }

bool Extension::OnCallTagReached(const TCHAR* area, const TCHAR* call)
{
	const std::string name = DarkEdif::TStringToUTF8(call);
	return isEventIn(area) && (name.empty() || sameName(name, currentEvent.call));
}

// ---- Text: true for as long as it lasts ----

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

// ---- Text area ----

bool Extension::IsVisible(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found && found->isVisible();
}

bool Extension::IsOnLastPage(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found && found->state().pageNumber() + 1 == static_cast<int>(found->state().layout().pages.size());
}

bool Extension::IsMouseOver(const TCHAR* area)
{
	const TextArea* const found = find(area);
	if (!found || !found->isVisible())
		return false;
	const Point mouse = platform::mouse(rhPtr), place = placeInFrame(*found);
	return found->area().contains(mouse.x - place.x, mouse.y - place.y);
}
