// The Text areas window (docs/spec.md, 4.3), where the user sets up the text areas.
#pragma once

namespace pixeltext
{

struct Project;

// Lets the user change the project, and waits until they close the window. True after OK; after Cancel nothing has changed.
// `parent` is the window of Fusion's editor (a HWND on Windows).
bool showAreaWindow(void* parent, Project& project);

}
