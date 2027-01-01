// The expressions, in the order of the menu. For a text area that does not exist they return 0 or an empty text.
#include "Common.hpp"
#include "core/tags.h"

using namespace pixeltext;

static const TCHAR* returned(Edif::Runtime& runtime, const std::string& text)
{
	return runtime.CopyString(DarkEdif::UTF8ToTString(text).c_str());
}

// ---- Text areas ----

const TCHAR* Extension::TextAreaOfEvent() { return returned(Runtime, currentEvent.area); }

// ---- Text ----

int Extension::TextWidth(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found ? found->state().page().width : 0;
}

int Extension::TextHeight(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found ? found->state().page().height : 0;
}

int Extension::NumberOfLines(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found ? found->state().page().lines.end - found->state().page().lines.begin : 0;
}

int Extension::LineY(const TCHAR* area, int line)
{
	const TextArea* const found = find(area);
	return found ? origin(*found).y - corner().y + found->lineTop(line - 1) : 0;
}

const TCHAR* Extension::IgnoreTags(const TCHAR* text) { return returned(Runtime, withoutTags(DarkEdif::TStringToUTF8(text))); }

// ---- Typing and pages ----

int Extension::NumberOfLettersShown(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found ? found->visibleLetters() : 0;
}

const TCHAR* Extension::LastTypedLetter(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return returned(Runtime, found ? found->lastLetter() : std::string());
}

int Extension::CurrentPage(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found ? found->state().pageNumber() + 1 : 0;
}

int Extension::NumberOfPages(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found ? static_cast<int>(found->state().layout().pages.size()) : 0;
}

const TCHAR* Extension::NameInCallTag() { return returned(Runtime, currentEvent.call); }

// ---- Position and size ----

int Extension::TextAreaX(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found ? placeForUser(*found).left : 0;
}

int Extension::TextAreaY(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found ? placeForUser(*found).top : 0;
}

int Extension::TextAreaWidth(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found ? found->area().width() : 0;
}

int Extension::TextAreaHeight(const TCHAR* area)
{
	const TextArea* const found = find(area);
	return found ? found->area().height() : 0;
}
