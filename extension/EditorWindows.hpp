// The windows of the editor, where the user sets up a Pixel Text object. Each waits until the user closes it, and is true
// when something was changed. `parent` is the window of Fusion's editor (a HWND on Windows).
#pragma once

namespace pixeltext
{

struct Project;
struct Kit;

bool showAreaWindow(void* parent, Project& project);   // Text areas (docs/spec.md, 4.3)
bool showButtonWindow(void* parent, Kit& kit);         // Buttons (4.9)
bool showKitWindow(void* parent, Kit& kit);            // Import/Export (4.10)

}
