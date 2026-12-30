// What Fusion's editor asks from a Pixel Text object. ci/assemble.ps1 calls this function in the files of the SDK.
#pragma once
#include "Common.hpp"

#if EditorBuild

// Opens the Text areas window: a double-click on the object, Edit in its menu, or the button in the Properties panel.
// True if the user changed something. edPtr is then another one.
bool editTextAreas(mv* mV, EDITDATA*& edPtr);

#endif
