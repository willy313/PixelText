// How far a text has come: typing, waiting, pages and events (docs/spec.md, 3.4 and 3.6).
#pragma once
#include "layout.h"
#include "settings.h"

namespace pixeltext
{

// In the order in which they are raised when several apply in one frame
enum class EventKind { TypingStarted, LetterTyped, CallReached, WaitingForContinue, DialogEnded };

struct PlaybackEvent
{
	EventKind kind;
	std::string call;       // the name in the [call] tag
};

class Playback
{
public:
	// Typed text appears letter by letter in update(). Other text appears in showAtOnce().
	void start(TaggedText text, Layout layout, bool typed);
	void changeLayout(Layout layout);       // keeps the first letter of the page on the screen
	void showAtOnce();                      // all letters up to the next [wait] or the end of the page
	void continueText(int scrollFrames);    // how long the scroll to the next page takes; 0: it appears at once
	void update(int typingSpeed);           // one frame; the speed is in hundredths of a frame per letter

	bool paused = false;                    // holds the typing

	const TaggedText& text() const { return tagged; }
	const Layout& layout() const { return placed; }
	const Page& page() const { return placed.pages[pageIndex]; }
	int pageNumber() const { return pageIndex; }
	int shown() const { return shownCount; }   // the letters before this index are visible
	bool isTyped() const { return typed; }
	bool isTyping() const { return typed && state == State::Typing; }
	bool isWaiting() const { return state == State::Waiting; }
	bool hasEnded() const { return state == State::Ended; }
	bool isScrolling() const { return state == State::Scrolling; }
	int leftToScroll(int height) const;     // how far the new page still is below its place, when pages are this high
	int shownAfterScroll() const;           // the letters of the new page that are visible while it scrolls in

	std::vector<PlaybackEvent> takeEvents();

private:
	enum class State
	{
		Typing,        // letters are still to come on this page
		Waiting,       // for Continue, at a [wait] or at the end of a page
		Scrolling,     // to the next page
		Complete,      // text that appears at once and needs no Continue
		Ended,         // Continue was used after the last page
	};

	void beginPage(int index);
	void finishPage();
	void passTags(bool obeyPauses);
	void raise(EventKind kind, std::string call = {}) { events.push_back({ kind, std::move(call) }); }
	bool needsContinue() const;
	int lettersEnd() const;                 // after the last letter of the page

	TaggedText tagged;
	Layout placed = layOut({}, {});
	State state = State::Complete;
	bool typed = false;
	int pageIndex = 0;
	int shownCount = 0;
	std::size_t nextMark = 0;               // the first [wait] or [call] that was not reached yet
	std::int64_t untilNextLetter = 0;       // hundredths of a frame
	bool inTimedWait = false;               // untilNextLetter belongs to a [wait=30]
	bool announceTyping = false;            // "On typing started" is still to be raised
	int scrollFrames = 1, scrollLeft = 0;   // of the whole scroll, and until it ends
	std::vector<PlaybackEvent> events;
};

}
