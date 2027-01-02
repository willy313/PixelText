// A stand-in for the DarkEdif SDK, so that the extension's own code can be tested without Windows and Fusion. It has only
// what extension/*.cpp uses. It proves that the extension does the right things, not that Fusion does what it is asked.
#pragma once
#include "../../core/image.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#define _T(text) text
#define EditorBuild 1
#define NO_DEFAULT_CTORS_OR_DTORS(type)
typedef char TCHAR;
namespace std { using tstring = string; using tstring_view = string_view; }

enum class REFLAG { NONE, ONE_SHOT, DISPLAY };
enum class OEFLAGS { NONE = 0, MANUAL_DISPLAY_EXT = 1, SPRITES = 2, VALUES = 4, BACK_SAVE = 8, NEVER_KILL = 16, NEVER_SLEEP = 32, SCROLLING_INDEPENDENT = 64 };
enum class OEPREFS { NONE = 0, BACK_SAVE = 1, FINE_COLLISIONS = 2, INK_EFFECTS = 4, SCROLLING_INDEPENDENT = 8 };
constexpr OEFLAGS operator|(OEFLAGS a, OEFLAGS b) { return OEFLAGS(int(a) | int(b)); }
constexpr OEPREFS operator|(OEPREFS a, OEPREFS b) { return OEPREFS(int(a) | int(b)); }
enum class ExpReturnType { Integer, Float, String };

class Extension;

namespace DarkEdif
{
struct Surface
{
	pixeltext::Image image;
	std::size_t GetWidth() const { return image.width; }
	std::size_t GetHeight() const { return image.height; }
};
}

// ---- The game: a window that shows a part of the frame, and objects in the frame ----

struct RunHeader
{
	pixeltext::Rect window{ 0, 0, 320, 240 };
	int framesPerSecond = 60;
	pixeltext::Point mouse;                          // in the frame
	DarkEdif::Surface screen{ pixeltext::Image(320, 240) };
	std::map<std::string, std::string> files;
	std::map<int, std::vector<struct RunObject*>> picked;   // by an event, for each number of a condition
};

struct RunObject
{
	RunObject(RunHeader& header, int fixedValue, int atX, int atY) : game(header), fixed(fixedValue), x(atX), y(atY) {}
	RunObject* get_rHo() { return this; }
	const RunObject* get_rHo() const { return this; }
	RunHeader* get_AdRunHeader() const { return &game; }
	int get_X() const { return x; }
	int get_Y() const { return y; }

	RunHeader& game;
	int fixed;
	int x, y;
	bool followsFrame = false;
	pixeltext::Rect rectangle;                       // in the frame
};
typedef RunObject* RunObjectMultiPlatPtr;

// ---- What the editor saves ----

#pragma pack (push, 1)
struct extHeader
{
	std::uint32_t extSize, extMaxSize;
};
#pragma pack (pop)

namespace DarkEdif
{

struct Size { int width, height; };
struct Properties
{
	char unchecked[40];
	bool IsPropChecked(std::string_view) const { return !unchecked[0]; }
};

inline int runningEvent = -1;                        // Fusion still knows the last event when the events are done
inline int GetCurrentFusionEventNum(const Extension*) { return runningEvent; }

inline std::string TStringToUTF8(std::string_view text) { return std::string(text); }
inline std::string UTF8ToTString(std::string_view text) { return std::string(text); }
namespace MsgBox { template <class... Values> void Error(const TCHAR*, const TCHAR*, Values...) {} }

struct CollisionMask { int width, height; };

struct FusionDebugger
{
	explicit FusionDebugger(Extension*) {}
	void AddItemToDebugger(std::string_view title, const TCHAR* text, std::nullptr_t, std::nullptr_t, std::size_t, const char* name)
	{
		lines.push_back({ name, std::string(title), text });
	}
	void UpdateItemInDebugger(const char* name, std::string_view text)
	{
		for (Line& line : lines)
			if (std::strcmp(line.name, name) == 0)
				line.text = text;
	}
	template <class... Values> void CF25PlusLog(const TCHAR*, Values... values) { log += (std::string(values) + ...) + "\n"; }

	struct Line { const char* name; std::string title, text; };
	std::vector<Line> lines;
	std::string log;
};

}

struct mv
{
	void* mvHEditWin = nullptr;
};
struct EDITDATA;
struct CreateObjectInfo {};

// Moves the data, as Fusion does. The tests free it.
EDITDATA* mvReAllocEditData(mv*, EDITDATA* data, std::uint32_t newSize);

// ---- The connection between Fusion and the extension ----

namespace Edif
{

struct Runtime
{
	explicit Runtime(Extension*) {}
	void GenerateEvent(int condition) { if (whenTriggered) whenTriggered(condition); }
	void CancelRepeatingObjectAction() {}
	TCHAR* CopyString(const TCHAR* text) { return strings.emplace_back(text).data(); }
	RunObject* RunObjPtrFromFixed(int fixed)
	{
		const auto found = objects.find(fixed);
		return found == objects.end() ? nullptr : found->second;
	}
	int FixedFromRunObjPtr(const RunObject* object) const { return object->fixed; }

	std::function<void(int condition)> whenTriggered;    // the event sheet of a test
	std::map<int, RunObject*> objects;
	std::deque<std::string> strings;
};

struct ExpressionInfo { struct { ExpReturnType ef; } Flags; };
struct SDKInfo { std::vector<ExpressionInfo*> ExpressionInfos; };
inline SDKInfo* const SDK = new SDKInfo();

}

#define LinkAction(number, function) (void)&Extension::function
#define LinkCondition(number, function) (void)&Extension::function
#define LinkExpression(number, function) (void)&Extension::function
