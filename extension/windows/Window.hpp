// What the windows of the editor have in common: making controls, their text and pictures, and passing on messages.
// They know nothing of Fusion, so tools/windows.cpp can open them without it.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core/font.h"
#include "core/named_list.h"
#include "core/picture.h"
#include <windows.h>
#include <commctrl.h>

namespace pixeltext
{

// ---- Text: UTF-8 with \n in the project, UTF-16 with \r\n in Windows ----

std::wstring wide(std::string_view text);
std::string utf8(std::wstring_view text);
std::string readText(HWND control);
void writeText(HWND control, const std::string& text);

// ---- Drop-down lists ----

void addItem(HWND dropDown, const std::string& text);
void select(HWND dropDown, int item);
int selected(HWND dropDown);                        // -1: none
void showFontNames(HWND dropDown, const char* first, const NamedList<Font>& fonts, const std::string& chosen);   // `first` stands for no name
std::string selectedFont(HWND dropDown, const NamedList<Font>& fonts);

// ---- Pictures ----

COLORREF windowsColor(int color);
void drawImage(HDC target, const Image& image, int left = 0, int top = 0);
HBITMAP makeBitmap(const Image& image, bool multiplied);

// ---- Windows ----

// A place in the window, in dialog units: a quarter of a letter's width, and an eighth of its height
struct Place { int x, y, width, height; };

constexpr int controlHeight = 12, buttonHeight = 14;
constexpr DWORD pushButton = BS_PUSHBUTTON | WS_TABSTOP;
constexpr DWORD listBox = LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_TABSTOP;
constexpr DWORD dropDown = CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP;

class Window
{
public:
	Window() = default;
	Window(const Window&) = delete;
	virtual ~Window() = default;

	// Waits until the user closes the window. True after OK
	bool open(HWND parent, const std::wstring& title, int width, int height);

protected:
	virtual void makeControls() = 0;
	virtual void onCommand(int id, int code) = 0;
	virtual void onDraw(const DRAWITEMSTRUCT&) {}               // a control that the window draws itself
	virtual LRESULT onNotify(NMHDR&) { return 0; }              // from a table
	virtual void onMouse(UINT, POINT) {}
	virtual void onTimer() {}

	HWND make(int id, const wchar_t* type, const std::string& text, DWORD style, Place place, const char* help = "");
	HWND control(int id) const { return GetDlgItem(window, id); }
	void close(int result) { EndDialog(window, result); }
	void showProblem(const std::string& problem) const;

	// ---- Tables, and lists with a picture for each entry ----
	struct Column { const char* title; int width; };            // dialog units
	HWND makeTable(int id, DWORD style, Place place, const std::vector<Column>& columns, const char* help = "");
	void addColumn(HWND table, int index, const std::string& title, int width);
	static void setPictures(HWND table, int kind, const std::vector<std::shared_ptr<const Picture>>& pictures, SIZE size);   // kind: LVSIL_NORMAL or LVSIL_SMALL
	static void setCell(HWND table, int row, int column, const std::string& text, int picture = I_IMAGENONE);   // a new row starts with column 0
	static int selectedRow(HWND table) { return ListView_GetNextItem(table, -1, LVNI_SELECTED); }
	static void selectRow(HWND table, int row);

	HWND window = nullptr;
	bool filling = false;                                       // the window writes in its controls, not the user

private:
	static INT_PTR CALLBACK receive(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
	bool onMessage(UINT message, WPARAM wParam, LPARAM lParam);

	std::wstring windowTitle;
	HWND tips = nullptr;
};

}
