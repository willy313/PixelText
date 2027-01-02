#include "ObjectData.hpp"
#include <algorithm>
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
std::uint32_t EDITDATA::RoomBehindProps(const EDITDATA* from) { return from ? static_cast<std::uint32_t>(savedBlock(from).size()) : 0; }

bool EDITDATA::MigrateMiddle(mv*, const EDITDATA* const from, EDITDATA* const to)
{
	const std::string_view block = savedBlock(from);
	to->objSize = from->objSize;
	to->projectStart = to->eHeader.extSize;
	to->projectSize = from->projectSize;            // a damaged block has a size, but no data: it is then reported as damaged
	std::memcpy(reinterpret_cast<char*>(to) + to->projectStart, block.data(), block.size());
	to->eHeader.extSize += static_cast<std::uint32_t>(block.size());
	to->eHeader.extMaxSize = std::max(to->eHeader.extMaxSize, to->eHeader.extSize);
	return true;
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
	return true;
}
#endif
