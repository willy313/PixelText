// What Fusion's editor asks from a Pixel Text object. ci/assemble.ps1 calls these functions in the files of the SDK.
#pragma once
#include "Common.hpp"

#if EditorBuild

// In the frame editor, with the object's corner at this place
void drawInFrameEditor(DarkEdif::Surface& editor, const EDITDATA* edPtr, int left, int top);

// Opens the Text area window: a double-click on the object, Edit in its menu, or the button in the Properties panel.
// True if the user changed something. edPtr is then another one.
bool editTextAreas(mv* mV, EDITDATA*& edPtr);

#endif
