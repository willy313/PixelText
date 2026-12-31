// How everything the user sets up is saved: in the Fusion object, and the fonts, icons and buttons also in a .pixelkit file.
#pragma once
#include "settings.h"

namespace pixeltext
{

std::string saveProject(const Project& project);
std::string saveKit(const Kit& kit);

// Null when the data is damaged or was saved by a newer version that this one cannot read; `error` then says why.
std::unique_ptr<Project> readProject(std::string_view data, std::string& error);
std::unique_ptr<Kit> readKit(std::string_view data, std::string& error);

}
