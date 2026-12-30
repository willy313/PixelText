// The preview in the Text area window: one text area with its default text, drawn as in the game.
#pragma once
#include "core/area_list.h"

namespace pixeltext
{

class Preview
{
public:
	static constexpr int zooms[] = { 25, 50, 100, 200, 300, 400 };   // percent
	int zoom = 0;                           // one of them, or 0: the largest one that shows the whole text area
	int background = 0x506878;

	void show(const AreaSettings& settings, const FontList& fonts);   // after its text was typed

	void play();                            // types the text, and goes on until the dialog ends
	void stop();
	bool isPlaying() const { return playing; }
	void update();                          // one frame

	void continueText() { shown->continueText(); }
	void drag(int x, int y);                // screen pixels

	Image draw(int width, int height);
	std::vector<std::string> takeWarnings() { return areas->takeWarnings(); }

private:
	int percent(int width, int height) const;

	Project project;                        // the text area, moved to 0, 0
	std::unique_ptr<AreaList> areas;
	TextArea* shown = nullptr;
	bool playing = false;
	Point dragged;
};

}
