// What Pixel Text needs from a Fusion runtime and that DarkEdif has no function for. windows/Platform.cpp is the version for
// Windows, tests/fusion/Platform.cpp the one of the tests. A port adds a file with the same functions.
#pragma once
#include "DarkEdif.hpp"
#include "core/image.h"
#include <functional>
#include <memory>
#include <string>

class Extension;

namespace platform
{

// ---- The game window and the object ----

pixeltext::Rect window(RunHeader* game);            // the part of the frame that the player sees, in frame positions
pixeltext::Point mouse(RunHeader* game);            // in frame positions
int framesPerSecond(RunHeader* game);               // the frame rate in the properties of the application
bool followsFrame(RunObjectMultiPlatPtr object);    // Fusion's option "Follow the frame"

// Fusion only draws objects that have a size and touch the window. This stretches the object's rectangle over the whole
// window, and leaves its position alone: that is the user's.
void coverWindow(RunObjectMultiPlatPtr object, const pixeltext::Rect& window);

// Goes through the objects that an event has picked so far, by the number that a condition gets for them. Only those for which
// `wanted` is true stay picked. When there are none it returns false, and changes nothing.
bool pickOnly(Extension& extension, int objects, const std::function<bool(const pixeltext::Rect& object)>& wanted);

// ---- Files ----

// Looks in the application's Binary Data, at the path itself, and next to the application
bool readFile(RunHeader* game, const std::string& path, std::string& contents);

// ---- Drawing ----

// An image that Fusion can draw
class ScreenImage
{
public:
	ScreenImage(RunHeader* game, const pixeltext::Image& image);
	void draw(DarkEdif::Surface& target, int left, int top) const;   // what sticks out of the target is left out

private:
	std::unique_ptr<DarkEdif::Surface> surface;
};

// Shows what `draw` draws in the game window, with the object's Fusion effect if it has one
class Screen
{
public:
	void show(RunHeader* game, RunObjectMultiPlatPtr object, const std::function<void(DarkEdif::Surface& target)>& draw);

private:
	std::unique_ptr<DarkEdif::Surface> frame, effect;
};

// Tells Fusion that the mouse and other objects never touch the object: a text area is not solid
std::unique_ptr<DarkEdif::CollisionMask> emptyMask(int width, int height);

}
