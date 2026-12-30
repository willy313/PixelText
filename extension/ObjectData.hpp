// Reads and writes the text areas and fonts of a Pixel Text object in the data that Fusion saves for it.
//
// They are not DarkEdif properties: a font can be larger than a property may be. Two things must therefore stay as they
// are, or DarkEdif rebuilds the data of existing objects and loses the block: Extension::Version, and the list of
// properties in menus.py. Settings that are added later go into the block, which has a version of its own (core/settings.h).
#pragma once
#include "Common.hpp"
#include "core/settings.h"

std::string_view savedBlock(const EDITDATA* edPtr);   // empty: a new object, or damaged data

// A new object has one text area. `error` tells what went wrong with damaged data, which is then read as a new object.
pixeltext::Project readObject(const EDITDATA* edPtr, std::string& error);

#if EditorBuild
void setUpNewObject(EDITDATA* edPtr);

// Fusion moves the data when its size changes, so edPtr is another one afterwards. False: there was not enough memory.
bool writeObject(mv* mV, EDITDATA*& edPtr, const pixeltext::Project& project);
#endif
