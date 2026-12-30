#include "Preview.hpp"
#include "core/layout.h"

namespace pixeltext
{

// The average of a square of pixels
static std::uint32_t average(Image& image, int left, int top, int size)
{
	std::uint32_t result = 0;
	for (int shift = 0; shift < 32; shift += 8)
	{
		std::uint32_t sum = 0;
		for (int y = top; y < top + size; ++y)
			for (int x = left; x < left + size; ++x)
				sum += image.at(x, y) >> shift & 255;
		result |= sum / static_cast<std::uint32_t>(size * size) << shift;
	}
	return result;
}

// Dashes in two colors, which can be seen on every background
static void drawDashedFrame(Image& image, const Rect& area)
{
	const Rect inside = common(area, { 0, 0, image.width, image.height });
	for (int y = inside.top; y < inside.bottom; ++y)
		for (int x = inside.left; x < inside.right; ++x)
			if (x == area.left || x == area.right - 1 || y == area.top || y == area.bottom - 1)
				image.at(x, y) = (x - area.left + y - area.top) / 4 % 2 ? 0xFFFFFFFF : 0xFF1F5FBF;
}

void Preview::show(const AreaSettings& settings, const FontList& fonts)
{
	AreaSettings area = settings;
	area.x = area.y = 0;
	area.visibleAtStart = true;
	if (area.defaultText.empty())
		area.defaultText = "Only a sample: not shown in the game. Type your own default text.";
	if (area.name != project.areas.front().name)
		dragged = {};
	project = { { area }, fonts };
	stop();
}

void Preview::play()
{
	areas = std::make_unique<AreaList>(project);
	shown = areas->all().front().get();
	playing = true;
}

void Preview::stop()
{
	play();
	playing = false;
	areas->update();
	if (shown->isTyping())
		shown->continueText();
}

void Preview::update()
{
	areas->update();
	for (const Event& event : areas->takeEvents())
		if (event.kind == EventKind::DialogEnded)
			return stop();
}

int Preview::percent(int width, int height) const
{
	if (zoom != 0)
		return zoom;
	const Rect area = shown->area();
	int best = zooms[0];
	for (int step : zooms)
		if (area.width() * step <= width * 100 && area.height() * step <= height * 100)
			best = step;
	return best;
}

void Preview::drag(int x, int y)
{
	dragged.x += x;
	dragged.y += y;
}

Image Preview::draw(int width, int height)
{
	// Either `times` screen pixels show one pixel of the game, or one screen pixel is the average of `block` by `block`
	const int size = percent(width, height), times = std::max(1, size / 100), block = std::max(1, 100 / size);
	const Rect area = shown->area();
	const int shownWidth = area.width() * times / block, shownHeight = area.height() * times / block;

	// The text area is in the middle, and can be dragged as far as its edges
	const auto place = [](int space, int needed, int& by)
	{
		const int farthest = std::max(0, (needed - space) / 2 + 8);
		by = std::clamp(by, -farthest, farthest);
		return (space - needed) / 2 + by;
	};
	const int left = place(width, shownWidth, dragged.x), top = place(height, shownHeight, dragged.y);

	const auto inGame = [&](int screen) { return floorDivide(screen, times) * block; };
	const Rect seen{ inGame(-left), inGame(-top), inGame(width - 1 - left) + block, inGame(height - 1 - top) + block };
	Image game(seen.width(), seen.height());
	shown->draw(game, area.left + seen.left, area.top + seen.top);

	Image result(width, height);
	std::fill(result.pixels.begin(), result.pixels.end(), 0xFF000000u | static_cast<std::uint32_t>(background));
	drawDashedFrame(result, { left - 1, top - 1, left + shownWidth + 1, top + shownHeight + 1 });
	for (int y = 0; y < height; ++y)
		for (int x = 0; x < width; ++x)
			result.at(x, y) = over(result.at(x, y), average(game, inGame(x - left) - seen.left, inGame(y - top) - seen.top, block));
	return result;
}

}
