// The picture of an icon or a button, still or animated (docs/spec.md, 3.7).
#pragma once
#include "font.h"
#include "image.h"
#include "named_list.h"

namespace pixeltext
{

constexpr int largestPicture = 256;     // pixels, for each side

struct Picture
{
	struct Frame
	{
		Image image;
		int duration = 0;               // hundredths of a second, as in a GIF file
	};

	std::string name;
	std::vector<Frame> frames;          // at least one, all of the same size

	int width() const { return frames.front().image.width; }
	int height() const { return frames.front().image.height; }
	int frameAt(int time) const;        // the frame that is shown at a time; the animation starts again when it is over
};
using PictureList = NamedList<Picture>;

// Why a text cannot use pictures of this size; empty if it can.
std::string findProblem(int width, int height, std::size_t frames);

// A picture stands in the text like a letter, with its middle at the middle of the capital letters.
Glyph asGlyph(const Picture& picture, const Font& font);

// One picture of a GIF file. It covers only a part of the animation, on top of the ones before it.
struct GifFrame
{
	enum AfterIt { Stay, Clear, GoBack };

	Image image;
	int left = 0, top = 0;
	int duration = 0;                   // hundredths of a second
	AfterIt afterIt = Stay;             // what happens to its place before the next frame is drawn
};
std::vector<Picture::Frame> completeFrames(int width, int height, const std::vector<GifFrame>& frames);

}
