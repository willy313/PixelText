// One text area: its settings, the text it shows, where it is, and how it looks right now (docs/spec.md, 4.1).
#pragma once
#include "image.h"
#include "playback.h"
#include "shapes.h"
#include <functional>

namespace pixeltext
{

struct Event
{
	EventKind kind;
	std::string area;       // the name of the text area
	std::string call;       // the name in the [call] tag
};

// What the text areas of an object have to tell the game and its developer
struct Outbox
{
	std::vector<Event> events;
	std::vector<std::string> warnings;
	std::function<int()> currentEvent;      // the number of the event in the event editor that is running; 0: none

	void warn(const std::string& message)
	{
		const int event = currentEvent ? currentEvent() : 0;
		warnings.push_back((event > 0 ? "Event " + std::to_string(event) + ": " : "") + message);
	}
};

class TextArea
{
public:
	TextArea(AreaSettings settings, const Kit& kit, Outbox& outbox);

	// ---- What events can do ----
	const AreaSettings& settings() const { return set; }
	void change(AreaSettings settings);     // text that is there already does not start to be typed
	void moveTo(int x, int y);
	void setText(std::string_view text);
	void continueText();
	void setPaused(bool paused) { playback.paused = paused; }
	void show();
	void hide() { visible = false; }
	void useNewButtons();                   // another controller, or other pictures for the buttons

	// One frame of the game. A hidden text area stands still.
	void update();

	// ---- What events can ask ----
	const std::string& text() const { return written; }
	const Playback& state() const { return playback; }
	bool isVisible() const { return visible; }
	bool isTyping() const { return visible && playback.isTyping(); }
	bool isWaiting() const { return visible && playback.isWaiting(); }
	int visibleLetters() const;             // on this page
	std::string lastLetter() const;         // empty for a picture
	int lineTop(int line) const;            // the first line is 0; lines that do not exist count as the nearest one

	// ---- Where it is, and how it looks ----
	Rect area() const;                      // as shown, with auto size
	Rect drawnArea() const;                 // with everything that may stick out: outline, shadow, moving letters
	void draw(Image& image, int left, int top);   // the image shows the part of drawnArea() that starts at left, top
	unsigned looks() const { return lookNumber; } // changes when it has to be drawn again; never the same for two text areas

	// The game object that the text area is attached to, by a number of the platform; 0 = none. While it is attached, its
	// position is measured from that object.
	int followed = 0;

private:
	void useFonts();
	std::shared_ptr<const Font> findFont(const std::string& name);
	Layout layOutText(const TaggedText& text, bool typed);
	void layOutAgain();
	void prepareSymbol();
	void showTextAtOnce();
	void drawAgain();
	void sendEvents();
	void warn(const std::vector<std::string>& messages);
	void noticeRestart();
	Rect inside() const;                    // the area without its padding
	int pageTop() const;
	Rect lineArea(const Line& line) const;
	Rect lastShownLine() const;
	Rect symbolArea() const;
	bool picturesMove();

	AreaSettings set;
	const Kit& kit;
	Outbox& outbox;
	std::shared_ptr<const Font> font, rubyFont;   // rubyFont: null when there is none
	ShapeCache shapes;

	std::string written;                    // the text with its tags
	Playback playback;
	bool visible;
	bool textIsNew = true;                  // Continue is ignored in the frame in which the text was set
	int framesWithText = 0;                 // since the text was set
	int restarts = 0;                       // how many times in a row the text was replaced just after it began to be typed
	std::uint32_t frame = 0;                // for moving letters
	int pictureTime = 0;                    // when the frames of animated pictures were last looked at
	unsigned lookNumber = 0;                // 0: before the first text

	TaggedText symbol;                      // the waiting symbol
	Layout symbolLayout;
};

}
