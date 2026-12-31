// The files that the windows of the editor read and write: choosing them, their contents, and pictures from .png and .gif.
#pragma once
#include "Window.hpp"
#include <filesystem>

namespace pixeltext
{

using Path = std::filesystem::path;

// `types` is a list for Windows: L"Pixel fonts (*.pixelfont)\0*.pixelfont\0". Nothing chosen: an empty list or path.
std::vector<Path> chooseFiles(HWND parent, const wchar_t* types, bool several);
Path chooseFileToSave(HWND parent, const wchar_t* types, const wchar_t* ending);
Path chooseFolder(HWND parent, const wchar_t* title);

std::string readFile(const Path& path);
bool writeFile(const Path& path, const std::string& contents);

std::string nameOf(const Path& path);               // of the file, without its folder and its ending, or of the folder

// Null when the file cannot be used; `error` then says why.
std::shared_ptr<const Picture> readPicture(const Path& path, std::string& error);

// Adds the pictures from these files, and shows a message with the ones that cannot be used.
void addPictures(HWND parent, const std::vector<Path>& files, PictureList& pictures);

std::vector<Path> picturesIn(const Path& folder);   // the .png and .gif files, by name
std::vector<Path> foldersIn(const Path& folder);

}
