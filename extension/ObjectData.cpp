#include "ObjectData.hpp"
#include "core/editor_picture.h"
#include <cstring>

std::string_view savedBlock(const EDITDATA* edPtr)
{
	const std::uint32_t size = edPtr->eHeader.extSize;
	if (edPtr->projectSize == 0 || edPtr->projectStart > size || edPtr->projectSize > size - edPtr->projectStart)
		return {};
	return { reinterpret_cast<const char*>(edPtr) + edPtr->projectStart, edPtr->projectSize };
}

pixeltext::Project readObject(const EDITDATA* edPtr, std::string& error)
{
	const std::string_view block = savedBlock(edPtr);
	if (block.empty())
	{
		if (edPtr->projectSize != 0)
			error = "The settings of this Pixel Text object are damaged";
		return {};
	}
	const std::unique_ptr<pixeltext::Project> project = pixeltext::readProject(block, error);
	if (!project)
		return {};
	return std::move(*project);
}

#if EditorBuild
static void fitToTextAreas(EDITDATA* edPtr, const pixeltext::Project& project)
{
	const pixeltext::Rect size = pixeltext::objectRectangle(project);
	edPtr->objSize = { size.width(), size.height() };
}

void setUpNewObject(EDITDATA* edPtr)
{
	edPtr->projectStart = edPtr->projectSize = 0;
	fitToTextAreas(edPtr, {});
}

bool writeObject(mv* mV, EDITDATA*& edPtr, const pixeltext::Project& project)
{
	const std::string block = pixeltext::saveProject(project);
	const std::uint32_t start = savedBlock(edPtr).empty() ? edPtr->eHeader.extSize : edPtr->projectStart;
	const std::uint32_t size = static_cast<std::uint32_t>(block.size());
	EDITDATA* const moved = static_cast<EDITDATA*>(mvReAllocEditData(mV, edPtr, start + size));
	if (!moved)
		return false;
	edPtr = moved;
	std::memcpy(reinterpret_cast<char*>(edPtr) + start, block.data(), size);
	edPtr->projectStart = start;
	edPtr->projectSize = size;
	fitToTextAreas(edPtr, project);
	return true;
}
#endif
