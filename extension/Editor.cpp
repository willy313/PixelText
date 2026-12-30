#include "Editor.hpp"
#include "AreaWindow.hpp"
#include "ObjectData.hpp"

#if EditorBuild

bool editTextAreas(mv* mV, EDITDATA*& edPtr)
{
	std::string error;
	pixeltext::Project project = readObject(edPtr, error);
	if (!error.empty())
		DarkEdif::MsgBox::Error(_T("Pixel Text"), _T("%s.\n\nThe window now opens with the standard settings. Click Cancel to keep the object as it is."), DarkEdif::UTF8ToTString(error).c_str());
	return showAreaWindow(mV->mvHEditWin, project) && writeObject(mV, edPtr, project);
}

#endif
