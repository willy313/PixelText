// Opens the Text area window without Fusion, to work on it: make window, then start build/area_window.exe in Windows or
// Wine. Font files that are given on the command line are added to the object first.
#include "../core/settings.h"
#include "../extension/AreaWindow.hpp"
#include <fstream>
#include <iostream>
#include <iterator>

using namespace pixeltext;

int main(int count, char** arguments)
{
	Project project;
	for (int i = 1; i < count; ++i)
	{
		std::ifstream file(arguments[i], std::ios::binary);
		std::string error;
		if (const auto font = Font::read({ std::istreambuf_iterator<char>(file), {} }, error))
			project.fonts.add(font);
		else
			std::cout << arguments[i] << ": " << error << "\n";
	}
	std::cout << (showAreaWindow(nullptr, project) ? "OK" : "Cancel") << "\n";
	for (const AreaSettings& area : project.areas)
		std::cout << area.name << " at " << area.x << ", " << area.y << ", " << area.width << " x " << area.height << ", font \"" << area.font << "\": "
			<< area.defaultText << "\n";
}
