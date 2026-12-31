// What a text can use: fonts, icons and buttons. All text areas of an object share them, and a .pixelkit file takes them to
// other objects.
#pragma once
#include "buttons.h"
#include "tags.h"

namespace pixeltext
{

using FontList = NamedList<Font>;

struct Kit
{
	FontList fonts;
	PictureList icons;
	ButtonTable buttons;
	int time = 0;                       // hundredths of a second, for animated pictures. It is not saved

	std::shared_ptr<const Picture> picture(const PictureTag& tag) const;   // null when there is none
	std::string whyMissing(const PictureTag& tag) const;

	void add(const Kit& others);        // same names are replaced, and everything else stays
};

}
