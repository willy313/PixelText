// What Fusion's editor asks from a Pixel Text object. ci/assemble.ps1 calls these functions in the files of the SDK.
#pragma once
#include "Common.hpp"

#if EditorBuild

// They open a window, and are true if the user changed something. edPtr is then another one.
bool editTextAreas(mv* mV, EDITDATA*& edPtr);                               // a double-click on the object, or Edit in its menu
bool editProperty(mv* mV, EDITDATA*& edPtr, const std::string& title);      // a button in the Properties panel (menus.py)

#endif
