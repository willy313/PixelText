#include "playback.h"
#include <algorithm>

namespace pixeltext
{

void Playback::start(TaggedText text, Layout layout, bool letterByLetter)
{
	tagged = std::move(text);
	placed = std::move(layout);
	typed = letterByLetter;
	paused = false;
	nextMark = 0;
	beginPage(0);
}

void Playback::beginPage(int index)
{
	state = State::Typing;
	pageIndex = index;
	shownCount = page().characters.begin;
	untilNextLetter = 0;
	inTimedWait = false;
	announceTyping = typed;
}

void Playback::finishPage()
{
	shownCount = page().characters.end;
	state = needsContinue() ? State::Waiting : State::Complete;
	if (state == State::Waiting)
		raise(EventKind::WaitingForContinue);
}

bool Playback::needsContinue() const
{
	return typed || placed.pages.size() > 1
		|| std::any_of(tagged.marks.begin(), tagged.marks.end(), [](const Mark& mark) { return mark.kind == Mark::Wait; });
}

int Playback::lettersEnd() const
{
	const Range& lines = page().lines;
	for (int line = lines.end; line > lines.begin; --line)
		if (const Range& characters = placed.lines[line - 1].characters; characters.end > characters.begin)
			return characters.end;
	return page().characters.begin;
}

// Goes past everything that takes no time: tags, line breaks, and spaces dropped at a break. Stops before the next letter.
void Playback::passTags(bool obeyPauses)
{
	while (state == State::Typing && !inTimedWait)
	{
		if (nextMark < tagged.marks.size() && tagged.marks[nextMark].position <= shownCount)
		{
			const Mark& mark = tagged.marks[nextMark++];
			if (mark.kind == Mark::Call)
				raise(EventKind::CallReached, mark.name);
			else if (mark.kind == Mark::Pause && obeyPauses)
			{
				inTimedWait = true;
				untilNextLetter += static_cast<std::int64_t>(mark.frames) * 100;
			}
			else if (mark.kind == Mark::Wait && shownCount >= lettersEnd())
				finishPage();   // one stop is enough at the end of a page
			else if (mark.kind == Mark::Wait)
			{
				state = State::Waiting;
				raise(EventKind::WaitingForContinue);
			}
		}
		else if (shownCount >= page().characters.end)
			finishPage();
		else if (!placed.placed[shownCount])
			++shownCount;
		else
			return;
	}
}

void Playback::update(int typingSpeed)
{
	if (state == State::Scrolling && --scrollLeft == 0)
	{
		beginPage(pageIndex);
		if (!typed)
			showAtOnce();
	}
	if (!isTyping() || paused)
		return;
	if (announceTyping)
		raise(EventKind::TypingStarted);
	announceTyping = false;

	bool letterTyped = false;
	passTags(true);
	while (state == State::Typing && untilNextLetter < 100)
	{
		if (inTimedWait)
			inTimedWait = false;
		else
		{
			const int ownSpeed = tagged.styles[tagged.characters[shownCount].style].speed;
			untilNextLetter += ownSpeed >= 0 ? ownSpeed : typingSpeed;
			++shownCount;
			letterTyped = true;
		}
		passTags(true);
	}
	untilNextLetter -= 100;
	if (letterTyped)
		raise(EventKind::LetterTyped);
}

void Playback::showAtOnce()
{
	inTimedWait = false;
	while (state == State::Typing)
	{
		passTags(false);
		if (state == State::Typing)
			++shownCount;
	}
}

void Playback::continueText(int framesToScroll)
{
	if (state == State::Typing && !paused)
	{
		if (announceTyping)
			raise(EventKind::TypingStarted);
		announceTyping = false;
		showAtOnce();
	}
	else if (state == State::Scrolling)
	{
		beginPage(pageIndex);
		if (!typed)
			showAtOnce();
	}
	else if (state == State::Waiting && shownCount < page().characters.end)   // at a [wait]
	{
		state = State::Typing;
		untilNextLetter = 0;
		announceTyping = typed;
		if (!typed)
			showAtOnce();
	}
	else if (state == State::Waiting)
	{
		for (; nextMark < tagged.marks.size() && tagged.marks[nextMark].position <= shownCount; ++nextMark)
			if (tagged.marks[nextMark].kind == Mark::Call)
				raise(EventKind::CallReached, tagged.marks[nextMark].name);
		if (pageIndex + 1 == static_cast<int>(placed.pages.size()))
		{
			state = State::Ended;
			raise(EventKind::DialogEnded);
			return;
		}
		beginPage(pageIndex + 1);
		if (framesToScroll > 0)
		{
			state = State::Scrolling;
			scrollFrames = scrollLeft = framesToScroll;
		}
		else if (!typed)
			showAtOnce();
	}
}

int Playback::leftToScroll(int height) const { return isScrolling() ? height * scrollLeft / scrollFrames : 0; }

int Playback::shownAfterScroll() const
{
	if (typed)
		return page().characters.begin;
	for (std::size_t i = nextMark; i < tagged.marks.size() && tagged.marks[i].position < page().characters.end; ++i)
		if (tagged.marks[i].kind == Mark::Wait)
			return tagged.marks[i].position;
	return page().characters.end;
}

void Playback::changeLayout(Layout layout)
{
	const bool atWaitTag = state == State::Waiting && shownCount < page().characters.end;
	const int firstVisible = page().characters.begin;
	placed = std::move(layout);
	pageIndex = placed.pageWith(firstVisible);
	const int end = page().characters.end;

	if (state == State::Ended)
		shownCount = end;
	else if (state == State::Scrolling)
		beginPage(pageIndex);
	else if (state == State::Waiting)
	{
		if (shownCount < end && !atWaitTag)   // there is room for more on the page now
		{
			state = State::Typing;
			untilNextLetter = 0;
			announceTyping = typed;
		}
		shownCount = std::min(shownCount, end);
	}
	else
	{
		state = State::Typing;
		shownCount = std::clamp(shownCount, page().characters.begin, end);
	}
}

std::vector<PlaybackEvent> Playback::takeEvents()
{
	std::vector<PlaybackEvent> taken = std::move(events);
	events.clear();
	std::stable_sort(taken.begin(), taken.end(), [](const PlaybackEvent& a, const PlaybackEvent& b) { return a.kind < b.kind; });
	return taken;
}

}
