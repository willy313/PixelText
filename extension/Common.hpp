// Included first by every file of the extension: what Fusion saves for a Pixel Text object, and the class that runs it.
#pragma once

// Do not move this define after #include of DarkEdif.hpp
#define MMFEXT		// Fusion 2.x, Fusion 2.x Dev

#include "DarkEdif.hpp"

#pragma pack (push, 1)
struct EDITDATA final
{
	NO_DEFAULT_CTORS_OR_DTORS(EDITDATA);
	extHeader eHeader;                          // required, must be the first
	DarkEdif::Size objSize;                     // required by the SDK, not used: the frame editor shows the icon

	// Where the text areas and fonts are: a block of data after the properties (ObjectData.hpp). 0, 0: a new object.
	std::uint32_t projectStart, projectSize;

	DarkEdif::Properties Props;                 // must be the last, its size varies

#if EditorBuild
	// When somebody opens an object of an older version, DarkEdif makes new data for it and fills in the properties. These two
	// take the rest along (ObjectData.cpp): the first tells how much room the block behind the properties needs.
	static std::uint32_t RoomBehindProps(const EDITDATA* from);
	static bool MigrateMiddle(mv* mV, const EDITDATA* const from, EDITDATA* const to);
#endif
};
#pragma pack (pop)

#if EditorBuild
// DarkEdif does not call a function that looks different, and then refuses to open older objects
static_assert(std::is_invocable_r<bool, decltype(EDITDATA::MigrateMiddle), mv*, const EDITDATA* const, EDITDATA* const>::value);
#endif

#include "Extension.hpp"
