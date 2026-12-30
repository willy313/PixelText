#include "Editor.hpp"
#include "ObjectData.hpp"
#include "Platform.hpp"
#include "core/editor_picture.h"
#include <map>

#if EditorBuild

using namespace pixeltext;

// Fusion draws the frame editor often, so the picture is kept until the object's data changes
void drawInFrameEditor(DarkEdif::Surface& editor, const EDITDATA* edPtr, int left, int top)
{
	struct Kept
	{
		std::string data;
		int left = 0, top = 0;
		std::unique_ptr<platform::Picture> picture;
	};
	static std::map<const EDITDATA*, Kept> pictures;

	std::string data(savedBlock(edPtr));
	Kept& kept = pictures[edPtr];
	if (!kept.picture || kept.data != data)
	{
		std::string error;
		const EditorPicture made = drawForEditor(readObject(edPtr, error));
		kept = { std::move(data), made.left, made.top, std::make_unique<platform::Picture>(nullptr, made.image) };
	}
	kept.picture->draw(editor, left + kept.left, top + kept.top);
}

#endif
