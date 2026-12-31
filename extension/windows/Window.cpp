#include "Window.hpp"
#include "../KitEditing.hpp"
#ifdef _MSC_VER
#pragma comment(lib, "comctl32.lib")
#endif

namespace pixeltext
{

// ---- Text ----

std::wstring wide(std::string_view text)
{
	std::wstring result(text.size(), L'\0');
	result.resize(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), static_cast<int>(result.size()))));
	return result;
}

std::string utf8(std::wstring_view text)
{
	std::string result(text.size() * 3, '\0');
	result.resize(static_cast<std::size_t>(WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), static_cast<int>(result.size()), nullptr, nullptr)));
	return result;
}

std::string readText(HWND control)
{
	std::wstring text(static_cast<std::size_t>(GetWindowTextLengthW(control)) + 1, L'\0');
	text.resize(static_cast<std::size_t>(GetWindowTextW(control, text.data(), static_cast<int>(text.size()))));
	text.erase(std::remove(text.begin(), text.end(), L'\r'), text.end());
	return utf8(text);
}

void writeText(HWND control, const std::string& text)
{
	std::string withWindowsLineBreaks;
	for (char c : text)
		if (c != '\r')
			withWindowsLineBreaks += c == '\n' ? "\r\n" : std::string(1, c);
	SetWindowTextW(control, wide(withWindowsLineBreaks).c_str());
}

// ---- Drop-down lists ----

void addItem(HWND dropDown, const std::string& text) { SendMessageW(dropDown, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide(text).c_str())); }
void select(HWND dropDown, int item) { SendMessageW(dropDown, CB_SETCURSEL, static_cast<WPARAM>(item), 0); }
int selected(HWND dropDown) { return static_cast<int>(SendMessageW(dropDown, CB_GETCURSEL, 0, 0)); }

void showFontNames(HWND dropDown, const char* first, const NamedList<Font>& fonts, const std::string& chosen)
{
	SendMessageW(dropDown, CB_RESETCONTENT, 0, 0);
	addItem(dropDown, first);
	select(dropDown, 0);
	for (std::size_t i = 0; i < fonts.all().size(); ++i)
	{
		addItem(dropDown, fonts.all()[i]->name);
		if (sameName(fonts.all()[i]->name, chosen))
			select(dropDown, static_cast<int>(i) + 1);
	}
}

std::string selectedFont(HWND dropDown, const NamedList<Font>& fonts)
{
	const int item = selected(dropDown);
	return item > 0 ? fonts.all()[static_cast<std::size_t>(item) - 1]->name : std::string();
}

// ---- Pictures ----

COLORREF windowsColor(int color) { return RGB(color >> 16 & 255, color >> 8 & 255, color & 255); }

static BITMAPINFO formatOf(const Image& image)
{
	BITMAPINFO format{};
	format.bmiHeader = { sizeof(BITMAPINFOHEADER), image.width, -image.height, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
	return format;
}

// Image lists want colors that are not multiplied by the alpha
HBITMAP makeBitmap(const Image& image, bool multiplied)
{
	const BITMAPINFO format = formatOf(image);
	void* pixels = nullptr;
	const HBITMAP bitmap = CreateDIBSection(nullptr, &format, DIB_RGB_COLORS, &pixels, nullptr, 0);
	if (bitmap)
		std::transform(image.pixels.begin(), image.pixels.end(), static_cast<std::uint32_t*>(pixels),
			[&](std::uint32_t pixel) { return multiplied ? pixel : straightAlpha(pixel); });
	return bitmap;
}

void drawImage(HDC target, const Image& image, int left, int top)
{
	const HBITMAP bitmap = makeBitmap(image, true);
	const HDC source = CreateCompatibleDC(target);
	const HGDIOBJ before = SelectObject(source, bitmap);
	GdiAlphaBlend(target, left, top, image.width, image.height, source, 0, 0, image.width, image.height, { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA });
	SelectObject(source, before);
	DeleteDC(source);
	DeleteObject(bitmap);
}

// ---- Making the controls ----

HWND Window::make(int id, const wchar_t* type, const std::string& text, DWORD style, Place place, const char* help)
{
	RECT pixels{ place.x, place.y, place.x + place.width, place.y + place.height };
	MapDialogRect(window, &pixels);
	const std::wstring_view name = type;
	const bool hasFrame = name == L"EDIT" || name == L"LISTBOX" || name == WC_LISTVIEWW || (name == L"STATIC" && (style & SS_TYPEMASK) == SS_OWNERDRAW);
	const HWND made = CreateWindowExW(hasFrame ? WS_EX_CLIENTEDGE : 0, type, wide(text).c_str(), WS_CHILD | WS_VISIBLE | style,
		pixels.left, pixels.top, pixels.right - pixels.left, pixels.bottom - pixels.top, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
		reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window, GWLP_HINSTANCE)), nullptr);
	SendMessageW(made, WM_SETFONT, static_cast<WPARAM>(SendMessageW(window, WM_GETFONT, 0, 0)), FALSE);

	if (std::wstring tipText = wide(help); !tipText.empty())
	{
		TOOLINFOW tip{};
		tip.cbSize = TTTOOLINFOW_V2_SIZE;
		tip.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
		tip.hwnd = window;
		tip.uId = reinterpret_cast<UINT_PTR>(made);
		tip.lpszText = tipText.data();
		SendMessageW(tips, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tip));
	}
	return made;
}

void Window::showProblem(const std::string& problem) const
{
	MessageBoxW(window, wide(problem).c_str(), L"Pixel Text", MB_OK | MB_ICONWARNING);
}

// ---- Tables ----

HWND Window::makeTable(int id, DWORD style, Place place, const std::vector<Column>& columns, const char* help)
{
	const HWND table = make(id, WC_LISTVIEWW, "", style | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_TABSTOP, place, help);
	const bool hasTitles = (style & LVS_TYPEMASK) == LVS_REPORT && !(style & LVS_NOCOLUMNHEADER);
	ListView_SetExtendedListViewStyle(table, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP | (hasTitles ? LVS_EX_GRIDLINES : 0));
	for (const Column& column : columns)
		addColumn(table, static_cast<int>(&column - columns.data()), column.title, column.width);
	return table;
}

void Window::addColumn(HWND table, int index, const std::string& title, int width)
{
	RECT pixels{ 0, 0, width, 0 };
	MapDialogRect(window, &pixels);
	std::wstring text = wide(title);
	LVCOLUMNW column{};
	column.mask = LVCF_TEXT | LVCF_WIDTH;
	column.cx = pixels.right;
	column.pszText = text.data();
	SendMessageW(table, LVM_INSERTCOLUMNW, static_cast<WPARAM>(index), reinterpret_cast<LPARAM>(&column));
}

void Window::setPictures(HWND table, int kind, const std::vector<std::shared_ptr<const Picture>>& pictures, SIZE size)
{
	const HIMAGELIST list = ImageList_Create(size.cx, size.cy, ILC_COLOR32, static_cast<int>(pictures.size()), 16);
	for (const auto& picture : pictures)
	{
		const HBITMAP bitmap = makeBitmap(thumbnail(*picture, size.cx, size.cy), false);
		ImageList_Add(list, bitmap, nullptr);
		DeleteObject(bitmap);
	}
	ImageList_Destroy(ListView_SetImageList(table, list, kind));   // the one before; the table deletes the last one itself
}

void Window::setCell(HWND table, int row, int column, const std::string& text, int picture)
{
	std::wstring shown = wide(text);
	LVITEMW cell{};
	cell.mask = LVIF_TEXT | LVIF_IMAGE;
	cell.iItem = row;
	cell.iSubItem = column;
	cell.pszText = shown.data();
	cell.iImage = picture;
	SendMessageW(table, column == 0 ? LVM_INSERTITEMW : LVM_SETITEMW, 0, reinterpret_cast<LPARAM>(&cell));
}

void Window::selectRow(HWND table, int row)
{
	ListView_SetItemState(table, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
	ListView_EnsureVisible(table, row, FALSE);
}

// ---- Messages ----

bool Window::onMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_INITDIALOG:
		SetWindowTextW(window, windowTitle.c_str());
		tips = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, window, nullptr, nullptr, nullptr);
		SendMessageW(tips, TTM_SETMAXTIPWIDTH, 0, 400);
		SendMessageW(tips, TTM_SETDELAYTIME, TTDT_AUTOPOP, 30000);
		makeControls();
		return false;                   // makeControls() sets the focus
	case WM_COMMAND:
		// The field to rename something in a table has the same number as the OK button, and tells about each letter
		if (LOWORD(wParam) != IDOK || HIWORD(wParam) == BN_CLICKED)
			onCommand(LOWORD(wParam), HIWORD(wParam));
		return true;
	case WM_NOTIFY:
		SetWindowLongPtrW(window, DWLP_MSGRESULT, onNotify(*reinterpret_cast<NMHDR*>(lParam)));
		return true;
	case WM_TIMER:
		onTimer();
		return true;
	case WM_LBUTTONDOWN: case WM_MOUSEMOVE: case WM_LBUTTONUP:
		onMouse(message, { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) });
		return true;
	case WM_DRAWITEM:
		onDraw(*reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
		return true;
	}
	return false;
}

INT_PTR CALLBACK Window::receive(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	if (message == WM_INITDIALOG)
	{
		SetWindowLongPtrW(window, DWLP_USER, lParam);
		reinterpret_cast<Window*>(lParam)->window = window;
	}
	auto* const self = reinterpret_cast<Window*>(GetWindowLongPtrW(window, DWLP_USER));
	try
	{
		return self && self->onMessage(message, wParam, lParam);
	}
	catch (const std::exception& error)     // never into Fusion: that could close it, with the user's unsaved work
	{
		EndDialog(window, IDCANCEL);
		MessageBoxA(window, error.what(), "Pixel Text: the window had to be closed", MB_OK | MB_ICONERROR);
		return false;
	}
}

// ---- Opening ----

namespace
{

// Buttons and fields in the look of today's Windows, also when Fusion does not ask for it. The Windows file shell32.dll has
// a description of that look (resource 124) that others may use.
class ModernLook
{
public:
	ModernLook()
	{
		wchar_t folder[MAX_PATH] = {};
		GetSystemDirectoryW(folder, MAX_PATH);
		ACTCTXW look{};
		look.cbSize = sizeof(look);
		look.dwFlags = ACTCTX_FLAG_RESOURCE_NAME_VALID | ACTCTX_FLAG_ASSEMBLY_DIRECTORY_VALID;
		look.lpSource = L"shell32.dll";
		look.lpAssemblyDirectory = folder;
		look.lpResourceName = MAKEINTRESOURCEW(124);
		context = CreateActCtxW(&look);
		active = context != INVALID_HANDLE_VALUE && ActivateActCtx(context, &cookie);
		const INITCOMMONCONTROLSEX controls{ sizeof(controls), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES };
		InitCommonControlsEx(&controls);
	}
	~ModernLook()
	{
		if (active)
			DeactivateActCtx(0, cookie);
		if (context != INVALID_HANDLE_VALUE)
			ReleaseActCtx(context);
	}
	ModernLook(const ModernLook&) = delete;

private:
	HANDLE context;
	ULONG_PTR cookie = 0;
	bool active;
};

}

bool Window::open(HWND parent, const std::wstring& title, int width, int height)
{
	const ModernLook look;

	// An empty window with the font Segoe UI 9; makeControls() fills it
	struct
	{
		DLGTEMPLATE dialog{ DS_SETFONT | DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU, 0, 0, 0, 0, 0, 0 };
		WORD menu = 0, type = 0, noTitle = 0;
		WORD fontSize = 9;
		wchar_t font[9] = L"Segoe UI";
	} description;
	description.dialog.cx = static_cast<short>(width);
	description.dialog.cy = static_cast<short>(height);
	windowTitle = title;
	HINSTANCE module = nullptr;
	GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&receive), &module);
	return DialogBoxIndirectParamW(module, &description.dialog, parent, &receive, reinterpret_cast<LPARAM>(this)) == IDOK;
}

}
