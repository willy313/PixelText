// What the player presses: which picture shows each button on each controller (docs/spec.md, 3.7).
#pragma once
#include "picture.h"
#include <map>

namespace pixeltext
{

struct Controller
{
	std::string name;                   // "xbox"
	PictureList pictures;               // everything that can be pressed on it
};

struct Button
{
	std::string name;                   // what it is used for: "jump"
	std::map<std::string, std::string> pictures;   // the name of a controller, and of the picture chosen for it
};

class ButtonTable
{
public:
	std::vector<Controller> controllers;
	std::vector<Button> buttons;
	std::string controller;             // the one that is shown: at the start of the frame, until an event sets another one

	// Null when there is none with this name
	const Controller* findController(std::string_view name) const;
	const Button* findButton(std::string_view name) const;

	// The picture of a button on a controller. Null when none was chosen yet, or when it is not there any more.
	std::shared_ptr<const Picture> picture(const Button& button, const Controller& controller) const;

	Controller& addController(std::string_view name);   // or the one that is there already
	void removeController(std::string_view name);
	Button& addButton(std::string_view name);           // or the one that is there already
	void removeButton(std::string_view name);

	// Same names are replaced, picture by picture. Everything else stays.
	void add(const ButtonTable& others);
};

}
