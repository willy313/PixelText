#include "picture.h"

namespace pixeltext
{

int Picture::frameAt(int time) const
{
	int total = 0;
	for (const Frame& frame : frames)
		total += frame.duration;
	if (total <= 0)
		return 0;
	time %= total;
	int index = 0;
	while (time >= frames[index].duration)
		time -= frames[index++].duration;
	return index;
}

std::string findProblem(int width, int height, std::size_t frames)
{
	constexpr std::size_t mostPixels = 1'000'000;   // of all frames together: 4 MB
	if (width <= 0 || height <= 0 || frames == 0)
		return "It has no pixels.";
	if (width > largestPicture || height > largestPicture)
		return "It is too large. A picture can have up to 256 x 256 pixels.";
	if (static_cast<std::size_t>(width) * height * frames > mostPixels)
		return "The animation is too long for its size.";
	return {};
}

Glyph asGlyph(const Picture& picture, const Font& font)
{
	const Glyph capital = font.glyph(U'H');
	Glyph glyph;
	glyph.width = picture.width();
	glyph.height = picture.height();
	glyph.offsetY = floorDivide(2 * capital.offsetY + capital.height - glyph.height, 2);
	glyph.advance = glyph.width + 1;
	return glyph;
}

std::vector<Picture::Frame> completeFrames(int width, int height, const std::vector<GifFrame>& frames)
{
	std::vector<Picture::Frame> result;
	Image shown(width, height);
	for (const GifFrame& frame : frames)
	{
		const Rect place = common({ 0, 0, width, height }, { frame.left, frame.top, frame.left + frame.image.width, frame.top + frame.image.height });
		const auto change = [&](const auto& newPixel)
		{
			for (int y = place.top; y < place.bottom; ++y)
				for (int x = place.left; x < place.right; ++x)
					shown.at(x, y) = newPixel(x, y);
		};
		const Image before = shown;
		change([&](int x, int y) { return over(shown.at(x, y), frame.image.at(x - frame.left, y - frame.top)); });
		result.push_back({ shown, frame.duration });
		if (frame.afterIt == GifFrame::GoBack)
			shown = before;
		else if (frame.afterIt == GifFrame::Clear)
			change([](int, int) { return 0u; });
	}
	return result;
}

}
