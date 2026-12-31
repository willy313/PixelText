// Platform.hpp for the stand-in game of DarkEdif.hpp
#include "../../extension/Common.hpp"
#include <iterator>

using namespace pixeltext;

namespace platform
{

Rect window(RunHeader* game) { return game->window; }
Point mouse(RunHeader* game) { return game->mouse; }
int framesPerSecond(RunHeader* game) { return game->framesPerSecond; }
bool followsFrame(RunObject* object) { return object->followsFrame; }
void coverWindow(RunObject* object, const Rect& window) { object->rectangle = window; }

bool pickOnly(Extension& extension, int objects, const std::function<bool(const Rect& object)>& wanted)
{
	std::vector<RunObject*>& picked = extension.rhPtr->picked[objects];
	std::vector<RunObject*> kept;
	std::copy_if(picked.begin(), picked.end(), std::back_inserter(kept), [&](const RunObject* object) { return wanted(object->rectangle); });
	if (!kept.empty())
		picked = kept;
	return !kept.empty();
}

bool readFile(RunHeader* game, const std::string& path, std::string& contents)
{
	const auto found = game->files.find(path);
	if (found == game->files.end())
		return false;
	contents = found->second;
	return true;
}

ScreenImage::ScreenImage(RunHeader*, const Image& image) : surface(new DarkEdif::Surface{ image }) {}

void ScreenImage::draw(DarkEdif::Surface& target, int left, int top) const
{
	Image& picture = surface->image;
	for (int y = 0; y < picture.height; ++y)
		for (int x = 0; x < picture.width; ++x)
		{
			const std::uint32_t pixel = straightAlpha(picture.at(x, y));
			if (pixel >> 24 && left + x >= 0 && top + y >= 0 && left + x < target.image.width && top + y < target.image.height)
				target.image.blend(left + x, top + y, pixel & 0xFFFFFF, pixel >> 24);
		}
}

void Screen::show(RunHeader* game, RunObject*, const std::function<void(DarkEdif::Surface& target)>& draw)
{
	draw(game->screen);
}

std::unique_ptr<DarkEdif::CollisionMask> emptyMask(int width, int height)
{
	return std::make_unique<DarkEdif::CollisionMask>(DarkEdif::CollisionMask{ width, height });
}

}
