// All text areas of one Pixel Text object, in the order in which they are drawn.
#pragma once
#include "text_area.h"
#include <memory>

namespace pixeltext
{

class AreaList
{
public:
	explicit AreaList(Project project);
	AreaList(const AreaList&) = delete;     // the text areas refer to the fonts and the outbox
	AreaList& operator=(const AreaList&) = delete;

	// An empty name means the first text area. Null when there is none with this name, which is then reported once.
	TextArea* find(std::string_view name);

	// Makes a text area that is shown and has no text, with the settings of another one. It replaces one with the same name.
	// Null when there is no text area to copy.
	TextArea* create(std::string_view name, std::string_view nameToCopy, int x, int y);
	void remove(std::string_view name);

	void update();                          // one frame of the game

	std::vector<Event> takeEvents();

	void warn(std::string message) { outbox.warnings.push_back(std::move(message)); }
	std::vector<std::string> takeWarnings();   // each different one only once

	const std::vector<std::unique_ptr<TextArea>>& all() const { return areas; }
	FontList fonts;

private:
	std::vector<std::unique_ptr<TextArea>>::iterator position(std::string_view name);

	Outbox outbox;
	std::vector<std::unique_ptr<TextArea>> areas;
	std::vector<std::string> reported;
};

}
