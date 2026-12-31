#include "Editor.hpp"
#include "EditorWindows.hpp"
#include "ObjectData.hpp"

#if EditorBuild

using namespace pixeltext;

static bool edit(mv* mV, EDITDATA*& edPtr, const std::function<bool(void* parent, Project& project)>& showWindow)
{
	std::string error;
	Project project = readObject(edPtr, error);
	if (!error.empty())
		DarkEdif::MsgBox::Error(_T("Pixel Text"), _T("%s.\n\nThe window now opens with the standard settings. Click Cancel to keep the object as it is."), DarkEdif::UTF8ToTString(error).c_str());
	return showWindow(mV->mvHEditWin, project) && writeObject(mV, edPtr, project);
}

bool editTextAreas(mv* mV, EDITDATA*& edPtr) { return edit(mV, edPtr, showAreaWindow); }

// DarkEdif gives the title in small letters
bool editProperty(mv* mV, EDITDATA*& edPtr, const std::string& title)
{
	if (sameName(title, "Buttons"))
		return edit(mV, edPtr, [](void* parent, Project& project) { return showButtonWindow(parent, project.kit); });
	if (sameName(title, "Import/Export"))
		return edit(mV, edPtr, [](void* parent, Project& project) { return showKitWindow(parent, project.kit); });
	return editTextAreas(mV, edPtr);
}

#endif
