// Opens a window of the editor without Fusion, to work on it: make windows, then start in Windows or Wine
//   build/windows.exe areas|buttons|kit [files and folders]
// The files are added to the object first: .pixelfont files, .png and .gif icons, .pixelkit files, and folders with a controller.
#include "../core/saved_data.h"
#include "../extension/EditorWindows.hpp"
#include "../extension/windows/Files.hpp"
#include <iostream>

using namespace pixeltext;

static void add(const Path& path, Kit& kit)
{
	std::string error;
	const std::string ending = path.extension().string();
	if (std::filesystem::is_directory(path))
		addPictures(nullptr, picturesIn(path), kit.buttons.addController(nameOf(path)).pictures);
	else if (ending == ".pixelfont")
	{
		if (const auto font = Font::read(readFile(path), error))
			kit.fonts.add(font);
	}
	else if (ending == ".pixelkit")
	{
		if (const auto file = readKit(readFile(path), error))
			kit.add(*file);
	}
	else if (const auto icon = readPicture(path, error))
		kit.icons.add(icon);
	if (!error.empty())
		std::cout << path.string() << ": " << error << "\n";
}

int main(int count, char** arguments)
{
	const std::string window = count > 1 ? arguments[1] : "areas";
	Project project;
	Kit& kit = project.kit;
	for (int i = 2; i < count; ++i)
		add(arguments[i], kit);
	const bool changed = window == "buttons" ? showButtonWindow(nullptr, kit) : window == "kit" ? showKitWindow(nullptr, kit) : showAreaWindow(nullptr, project);
	std::cout << (changed ? "Changed" : "Not changed") << "\n";
	for (const AreaSettings& area : project.areas)
		std::cout << area.name << " at " << area.x << ", " << area.y << ", " << area.width << " x " << area.height << ", font \"" << area.font << "\": " << area.text << "\n";
	for (const auto& icon : kit.icons.all())
		std::cout << "icon " << icon->name << ": " << icon->width() << " x " << icon->height() << ", " << icon->frames.size() << " frames\n";
	std::cout << "at the start: " << kit.buttons.controller << "\n";
	for (const Button& button : kit.buttons.buttons)
		for (const auto& [controller, picture] : button.pictures)
			std::cout << button.name << " on " << controller << ": " << picture << "\n";
}
