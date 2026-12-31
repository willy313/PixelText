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
	AreaList(const AreaList&) = delete;     // the text areas refer to the kit and the outbox
	AreaList& operator=(const AreaList&) = delete;

	// An empty name means the first text area. Null when there is none with this name, which is then reported once.
	TextArea* find(std::string_view name);

	// Makes a text area that is shown and has no text, with the settings of another one. It replaces one with the same name.
	// Null when there is no text area to copy.
	TextArea* create(std::string_view name, std::string_view nameToCopy, int x, int y);
	void remove(std::string_view name);

	void update();                          // one frame of the game
	int framesPerSecond = 60;               // for animated pictures, whose speed is in seconds

	// ---- Buttons, for the texts of all text areas ----
	const ButtonTable& buttons() const { return kit.buttons; }
	void setController(std::string_view name);
	void setButton(std::string_view button, std::string_view controller, std::string_view picture);   // no controller: the one that is shown
	void resetButtons();                    // to the pictures from the start of the frame

	// ---- Fonts ----
	bool hasFont(std::string_view name) const { return kit.fonts.find(name) != nullptr; }
	void addFont(std::shared_ptr<const Font> font) { kit.fonts.add(std::move(font)); }

	std::vector<Event> takeEvents();

	void warn(std::string message) { outbox.warnings.push_back(std::move(message)); }
	std::vector<std::string> takeWarnings();   // each different one only once

	const std::vector<std::unique_ptr<TextArea>>& all() const { return areas; }

private:
	std::vector<std::unique_ptr<TextArea>>::iterator position(std::string_view name);
	void showNewButtons();

	Kit kit;
	std::vector<Button> buttonsAtStart;
	std::int64_t frames = 0;
	Outbox outbox;
	std::vector<std::unique_ptr<TextArea>> areas;
	std::vector<std::string> reported;
};

}
