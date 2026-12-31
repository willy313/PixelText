#include "kit.h"

namespace pixeltext
{

std::shared_ptr<const Picture> Kit::picture(const PictureTag& tag) const
{
	if (tag.kind == PictureTag::Icon)
		return icons.find(tag.name);
	const Button* const button = buttons.findButton(tag.name);
	const Controller* const controller = buttons.findController(buttons.controller);
	return button && controller ? buttons.picture(*button, *controller) : nullptr;
}

std::string Kit::whyMissing(const PictureTag& tag) const
{
	const std::string name = "\"" + tag.name + "\"";
	if (tag.kind == PictureTag::Icon)
		return "There is no icon " + name;
	if (!buttons.findButton(tag.name))
		return "There is no button " + name;
	if (buttons.controllers.empty())
		return "There is no controller yet for the button " + name;
	return "The button " + name + " has no picture for the controller \"" + buttons.controller + "\"";
}

void Kit::add(const Kit& others)
{
	fonts.add(others.fonts);
	icons.add(others.icons);
	buttons.add(others.buttons);
}

}
