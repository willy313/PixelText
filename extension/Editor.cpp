#include "Editor.hpp"
#include "AreaWindow.hpp"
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
	// Never destroyed: when Fusion closes, the code that frees a picture may already be gone
	static auto& pictures = *new std::map<const EDITDATA*, Kept>;
	constexpr std::size_t mostKept = 200;
	if (pictures.size() > mostKept)
		pictures.clear();

	const std::string_view data = savedBlock(edPtr);
	Kept& kept = pictures[edPtr];
	if (!kept.picture || kept.data != data)
	{
		std::string error;
		const EditorPicture made = drawForEditor(readObject(edPtr, error));
		kept = { std::string(data), made.left, made.top, std::make_unique<platform::Picture>(nullptr, made.image) };
	}
	kept.picture->draw(editor, left + kept.left, top + kept.top);
}

bool editTextAreas(mv* mV, EDITDATA*& edPtr)
{
	std::string error;
	Project project = readObject(edPtr, error);
	if (!error.empty())
		DarkEdif::MsgBox::Error(_T("Pixel Text"), _T("%s.\n\nThe window now opens with the standard settings. Click Cancel to keep the object as it is."), DarkEdif::UTF8ToTString(error).c_str());
	if (!showAreaWindow(mV->mvHEditWin, project) || !writeObject(mV, edPtr, project))
		return false;
	mvInvalidateObject(mV, edPtr);
	return true;
}

#endif
