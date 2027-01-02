// Opens an object of version 1.0.0-beta.1 with the real extension, as Fusion does with an older project. ci/test-upgrade.ps1
// builds and runs it on Windows.  upgrade.exe <Pixel Text.mfx for the editor> <object-of-beta-1.bin>
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

// The start of EDITDATA (extension/Common.hpp)
struct Saved
{
	std::uint32_t size, maxSize, version, id, propertiesStart;
	std::int32_t width, height;
	std::uint32_t blockStart, blockSize;
	std::string block() const { return { reinterpret_cast<const char*>(this) + blockStart, blockSize }; }
};

static int failures = 0;
static void check(bool right, const char* what)
{
	std::printf("%s: %s\n", right ? "ok" : "FAILED", what);
	failures += !right;
}

// Fusion's side: a list of values and functions ("struct mv" in the SDK), of which this test needs three
static DWORD CALLBACK version() { return 0x02050000; }
static LRESULT CALLBACK call(void*, int, LPARAM, LPARAM, LPARAM) { return 0; }
static void* fusion[256];
constexpr int openedProject = 13, getVersion = 84, callFunction = 85;

// Prints every message box and closes it
static BOOL CALLBACK answer(HWND window, LPARAM)
{
	char type[20] = "";
	GetClassNameA(window, type, sizeof type);
	if (std::strcmp(type, "#32770") == 0 && IsWindowVisible(window))
	{
		char text[2000] = "";
		GetDlgItemTextA(window, 0xFFFF, text, sizeof text);
		std::printf("--- message ---\n%s\n---------------\n", text);
		PostMessageA(window, WM_CLOSE, 0, 0);
		Sleep(300);
	}
	return TRUE;
}
static DWORD WINAPI answerAll(void* mainThread)
{
	for (int i = 0; i < 300; ++i, Sleep(100))
		EnumThreadWindows(static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(mainThread)), answer, 0);
	std::printf("FAILED: nothing happened for a long time\n");
	TerminateProcess(GetCurrentProcess(), 1);
	return 0;
}

template <class Function> static Function* find(HMODULE extension, const char* name, int bytes)
{
	FARPROC found = GetProcAddress(extension, name);
	if (!found)
		found = GetProcAddress(extension, ("_" + std::string(name) + "@" + std::to_string(bytes)).c_str());
	if (!found)
		std::printf("FAILED: the extension has no function %s\n", name), std::exit(1);
	return reinterpret_cast<Function*>(found);
}

int main(int, char** arguments)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	CreateThread(nullptr, 0, answerAll, reinterpret_cast<void*>(static_cast<std::uintptr_t>(GetCurrentThreadId())), 0, nullptr);
	fusion[openedProject] = fusion;
	fusion[getVersion] = reinterpret_cast<void*>(version);
	fusion[callFunction] = reinterpret_cast<void*>(call);

	const HMODULE extension = LoadLibraryA(arguments[1]);
	if (!extension)
		return std::printf("FAILED: the extension does not load, error %lu\n", GetLastError()), 1;
	const auto initialize = find<int WINAPI(void*, int)>(extension, "Initialize", 8);
	const auto upgrade = find<HGLOBAL WINAPI(void*, void*)>(extension, "UpdateEditStructure", 8);
	const auto isChecked = find<BOOL WINAPI(void*, void*, unsigned)>(extension, "GetPropCheck", 12);
	const auto setChecked = find<void WINAPI(void*, void*, unsigned, BOOL)>(extension, "SetPropCheck", 16);
	check(initialize(fusion, TRUE) == 0, "the extension starts");

	std::ifstream file(arguments[2], std::ios::binary);
	std::string data{ std::istreambuf_iterator<char>(file), {} };
	auto& old = *reinterpret_cast<Saved*>(data.data());
	constexpr unsigned sendErrors = 0x80000 + 3;   // the fourth property

	auto* const fresh = static_cast<Saved*>(GlobalLock(upgrade(fusion, &old)));
	if (!fresh)
		return std::printf("FAILED: the object was not converted\n"), 1;
	check((fresh->version & 0xFF) == 2, "the object has the new version");
	check(fresh->width == old.width && fresh->height == old.height, "it keeps its size");
	check(fresh->blockSize == old.blockSize && fresh->block() == old.block(), "it keeps its text areas, fonts, icons and buttons");
	check(fresh->blockStart > old.blockStart && fresh->size == fresh->blockStart + fresh->blockSize, "they are behind the longer list of properties");
	check(isChecked(fusion, fresh, sendErrors) != FALSE, "the new property is on");
	setChecked(fusion, fresh, sendErrors, FALSE);
	check(isChecked(fusion, fresh, sendErrors) == FALSE && fresh->block() == old.block(), "it can be turned off, and the rest stays");
	check(upgrade(fusion, fresh) == nullptr, "the object is not converted twice");

	auto* const created = static_cast<Saved*>(GlobalLock(upgrade(fusion, nullptr)));
	check(created && created->blockSize == 0 && isChecked(fusion, created, sendErrors) != FALSE, "a new object has the property on");
	std::printf("%d failed\n", failures);
	std::fflush(stdout);
	TerminateProcess(GetCurrentProcess(), failures);   // without the clean-up of the extension, which needs Fusion
}
