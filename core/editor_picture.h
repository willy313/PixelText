// How a Pixel Text object looks in the frame editor: every text area with its outline, its name and its default text.
#pragma once
#include "image.h"
#include "settings.h"

namespace pixeltext
{

// The rectangle that encloses all text areas, from the object's corner. A text area with centered or right-aligned text
// that grows to the left can stick out of it.
Rect objectRectangle(const Project& project);

struct EditorPicture
{
	Image image;
	int left = 0, top = 0;      // from the object's corner
};
EditorPicture drawForEditor(const Project& project);

// Dashes in two colors, which can be seen on every background
void drawDashedFrame(Image& image, const Rect& area);

}
