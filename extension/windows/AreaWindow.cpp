// The Text areas window for Windows. Its controls are made from the tables in AreaFields.hpp, and it works on a copy of the
// project until the user clicks OK. It knows nothing of Fusion, so tools/area_window.cpp can open it without Fusion.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../AreaWindow.hpp"
#include "../AreaFields.hpp"
#include "../Preview.hpp"
#include "core/unicode.h"
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <fstream>
#include <iterator>
#ifdef _MSC_VER
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#endif

namespace pixeltext
{

namespace
{

// ---- Text: UTF-8 with \n in the project, UTF-16 with \r\n in Windows ----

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
std::string withWindowsLineBreaks(const std::string& text)
{
	std::string result;
	for (char c : text)
		if (c != '\r')
			result += c == '\n' ? "\r\n" : std::string(1, c);
	return result;
}
std::string readText(HWND control)
{
	std::wstring text(static_cast<std::size_t>(GetWindowTextLengthW(control)) + 1, L'\0');
	text.resize(static_cast<std::size_t>(GetWindowTextW(control, text.data(), static_cast<int>(text.size()))));
	text.erase(std::remove(text.begin(), text.end(), L'\r'), text.end());
	return utf8(text);
}
void writeText(HWND control, const std::string& text) { SetWindowTextW(control, wide(withWindowsLineBreaks(text)).c_str()); }

COLORREF windowsColor(int color) { return RGB(color >> 16 & 255, color >> 8 & 255, color & 255); }

void addItem(HWND dropDown, const std::string& text)
{
	SendMessageW(dropDown, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide(text).c_str()));
}
void select(HWND dropDown, int item) { SendMessageW(dropDown, CB_SETCURSEL, static_cast<WPARAM>(item), 0); }
int selected(HWND dropDown) { return static_cast<int>(SendMessageW(dropDown, CB_GETCURSEL, 0, 0)); }

// ---- The window ----

// A place in the window, in dialog units: a quarter of a letter's width, and an eighth of its height
struct Place { int x, y, width, height; };

constexpr int windowWidth = 580, windowHeight = 334;
constexpr int controlHeight = 12, titleHeight = 11, labelWidth = 66, margin = 6, gap = 3;

enum Id : int
{
	AreaBox = 100, Create, Duplicate, Delete, MoveUp, MoveDown, FontBox, AddFont, RemoveFont,
	PreviewBox, Zoom, Play, Background, InsertTag, Message,
	FirstField = 1000,
};

class AreaWindow
{
public:
	explicit AreaWindow(Project project) : project(std::move(project)) {}
	bool open(HWND parent);
	Project project;

private:
	static INT_PTR CALLBACK receive(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
	bool onMessage(UINT message, WPARAM wParam, LPARAM lParam);
	void onCommand(int id, int code);
	void onOk();

	// ---- Making the controls ----
	void makeControls();
	HWND make(int id, const wchar_t* type, const std::string& text, DWORD style, Place place, const char* help = "");
	void makeGroup(const FieldGroup& group, Place place);
	void makeField(const Field& field, Place place);
	void addHelp(HWND control, const char* help);
	HWND control(int id) const { return GetDlgItem(window, id); }

	// ---- The lists ----
	AreaSettings& area() { return project.areas[current]; }
	void showAreas(std::size_t select);
	void showFonts();
	void addFonts();
	void removeFont();

	// ---- The settings of the selected text area ----
	struct ShownField
	{
		const Field* field;
		HWND control, label, note;   // label and note: null when it has none
	};
	const ShownField& shownField(const Field& field) const;
	void showFields();
	void showField(const ShownField& shown);
	void showFontNames(const ShownField& shown);
	void readField(const ShownField& shown);
	void afterChange();         // grays out fields and draws the preview

	void insertTag();           // around the selected words

	// ---- The preview ----
	void drawPreview();
	void setPlaying(bool on);
	void playFrames();
	bool isInPreview(POINT point) const;
	void onMouse(UINT message, POINT point);

	bool chooseColor(int& color);   // false: the user clicked Cancel
	static void drawColor(const DRAWITEMSTRUCT& item, int color);

	HWND window = nullptr, tips = nullptr;
	std::vector<ShownField> fields;     // the id of a control is FirstField + its index
	std::size_t current = 0;            // the selected text area
	bool filling = false;               // the window writes in its controls, not the user

	int tagColor = 0xFFD040;            // the last one that the user chose for a [color] tag

	Preview preview;
	ULONGLONG playedSince = 0;          // milliseconds
	int playedFrames = 0;
	bool mouseIsDown = false, mouseDrags = false;
	POINT mouseAt{};
};

// ---- Making the controls ----

HWND AreaWindow::make(int id, const wchar_t* type, const std::string& text, DWORD style, Place place, const char* help)
{
	RECT pixels{ place.x, place.y, place.x + place.width, place.y + place.height };
	MapDialogRect(window, &pixels);
	const bool hasFrame = type == std::wstring_view(L"EDIT") || type == std::wstring_view(L"LISTBOX") || id == PreviewBox;
	const HWND made = CreateWindowExW(hasFrame ? WS_EX_CLIENTEDGE : 0, type, wide(text).c_str(), WS_CHILD | WS_VISIBLE | style,
		pixels.left, pixels.top, pixels.right - pixels.left, pixels.bottom - pixels.top, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
		reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(window, GWLP_HINSTANCE)), nullptr);
	SendMessageW(made, WM_SETFONT, static_cast<WPARAM>(SendMessageW(window, WM_GETFONT, 0, 0)), FALSE);
	addHelp(made, help);
	return made;
}

void AreaWindow::addHelp(HWND target, const char* help)
{
	std::wstring text = wide(help);
	if (text.empty())
		return;
	TOOLINFOW tip{};
	tip.cbSize = TTTOOLINFOW_V2_SIZE;
	tip.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
	tip.hwnd = window;
	tip.uId = reinterpret_cast<UINT_PTR>(target);
	tip.lpszText = text.data();
	SendMessageW(tips, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tip));
}

void AreaWindow::makeControls()
{
	constexpr DWORD button = BS_PUSHBUTTON | WS_TABSTOP, list = LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_TABSTOP;
	tips = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, window, nullptr, nullptr, nullptr);
	SendMessageW(tips, TTM_SETMAXTIPWIDTH, 0, 400);
	SendMessageW(tips, TTM_SETDELAYTIME, TTDT_AUTOPOP, 30000);

	// Left: the lists
	make(0, L"STATIC", textAreasGroup.title, 0, { 8, 6, 100, 9 });
	make(AreaBox, L"LISTBOX", "", list, { 8, 16, 100, 122 }, "The last one in the list is drawn on top.");
	make(Create, L"BUTTON", "&Create", button, { 8, 141, 48, 14 }, "Adds a text area with the standard settings, below the last one");
	make(Duplicate, L"BUTTON", "D&uplicate", button, { 60, 141, 48, 14 }, "Copies the selected text area and places the copy below it. menu1 becomes menu2");
	make(Delete, L"BUTTON", "&Delete", button, { 8, 157, 48, 14 }, "Removes the selected text area. At least one must remain");
	make(MoveUp, L"BUTTON", "U&p", button, { 60, 157, 22, 14 }, "The last one in the list is drawn on top.");
	make(MoveDown, L"BUTTON", "D&own", button, { 84, 157, 24, 14 }, "The last one in the list is drawn on top.");
	makeField(textAreasGroup.fields[0], { 8, 174, 100, controlHeight });

	make(0, L"STATIC", "Fonts in this object", 0, { 8, 195, 100, 9 });
	make(FontBox, L"LISTBOX", "", list, { 8, 205, 100, 86 }, "Text areas and events can use these fonts. They are part of your game, so players need no font files.");
	make(AddFont, L"BUTTON", "&Add...", button, { 8, 294, 48, 14 }, "Adds .pixelfont files, made with the font tool");
	make(RemoveFont, L"BUTTON", "&Remove", button, { 60, 294, 48, 14 }, "Removes the selected font from this object");

	// Middle: the preview, the text and how it is typed
	make(PreviewBox, L"STATIC", "", SS_OWNERDRAW, { 116, 8, 292, 112 });
	make(0, L"STATIC", "Zoom", SS_CENTERIMAGE, { 116, 123, 22, 14 });
	make(Zoom, L"COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, { 140, 124, 48, 120 }, "Fit shows the whole text area. Drag the preview to move it");
	make(Play, L"BUTTON", "Pla&y", button, { 196, 123, 50, 14 }, "Plays typing, effects and pages as in the game. Click the preview to continue");
	make(0, L"STATIC", "Preview background", SS_CENTERIMAGE | SS_RIGHT, { 300, 123, 76, 14 });
	make(Background, L"BUTTON", "", BS_OWNERDRAW | WS_TABSTOP, { 380, 124, 28, 12 }, "Only for the preview, so that light and dark text can both be seen");

	make(0, L"BUTTON", textGroup.title, BS_GROUPBOX, { 116, 140, 292, 88 });
	make(InsertTag, L"BUTTON", "Insert &tag...", button, { 344, 147, 58, 14 }, "Puts a tag into the text, around the selected words");
	makeField(textGroup.fields[0], { 122, 164, 280, 59 });
	makeGroup(typingAndPagesGroup, { 116, 230, 292, 78 });

	// Right: the place and the look
	makeGroup(positionAndSizeGroup, { 414, 4, 158, 78 });
	makeGroup(styleGroup, { 414, 84, 158, 224 });

	make(Message, L"STATIC", "", SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS, { 8, 314, 440, 14 });
	make(IDOK, L"BUTTON", "OK", BS_DEFPUSHBUTTON | WS_TABSTOP, { 464, 314, 52, 14 });
	make(IDCANCEL, L"BUTTON", "Cancel", button, { 520, 314, 52, 14 });

	addItem(control(Zoom), "Fit");
	for (int percent : Preview::zooms)
		addItem(control(Zoom), std::to_string(percent) + " %");
	select(control(Zoom), 0);
}

// One row for each field with a label. Fields without one share the row of the field before them.
void AreaWindow::makeGroup(const FieldGroup& group, Place place)
{
	make(0, L"BUTTON", group.title, BS_GROUPBOX, place);
	const auto rows = std::count_if(group.fields.begin(), group.fields.end(), [](const Field& field) { return *field.label != 0; });
	const int rowHeight = (place.height - titleHeight - gap) / static_cast<int>(rows);
	const int left = place.x + margin, controls = left + labelWidth, right = place.x + place.width - margin;
	int y = place.y + titleHeight;
	for (std::size_t first = 0, next; first < group.fields.size(); first = next, y += rowHeight)
	{
		for (next = first + 1; next < group.fields.size() && !*group.fields[next].label;)
			++next;
		std::size_t i = first;
		if (group.fields[first].kind == Field::Check)   // it has its label beside it, and takes the place of one
			makeField(group.fields[i++], { left, y, next == first + 1 ? right - left : labelWidth, controlHeight });
		const int count = static_cast<int>(next - i), shared = count == 0 ? 0 : (right - controls - (count - 1) * gap) / count;
		for (int x = controls; i < next; ++i)
		{
			const Field& field = group.fields[i];
			const int width = field.width != 0 ? field.width : shared;
			makeField(field, { x, y, width, controlHeight });
			x += width + gap + (field.noteWidth != 0 ? field.noteWidth + gap : 0);
		}
	}
}

void AreaWindow::makeField(const Field& field, Place place)
{
	const int id = FirstField + static_cast<int>(fields.size());
	const auto makeText = [&](const char* text, int x, int width)
	{
		return *text ? make(0, L"STATIC", text, SS_NOTIFY | SS_CENTERIMAGE, { x, place.y, width, controlHeight }, field.help) : nullptr;
	};
	const HWND label = makeText(field.kind == Field::Check ? "" : field.label, place.x - labelWidth, labelWidth);
	const HWND note = makeText(field.note, place.x + place.width + gap, field.noteWidth);
	HWND made = nullptr;
	switch (field.kind)
	{
	case Field::Text: case Field::Number: case Field::Hundredths:
		made = make(id, L"EDIT", "", ES_AUTOHSCROLL | WS_TABSTOP, place, field.help);
		break;
	case Field::Lines:
		made = make(id, L"EDIT", "", ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL | WS_TABSTOP, place, field.help);
		SendMessageW(made, EM_SETLIMITTEXT, 0, 0);   // the longest possible
		break;
	case Field::Check:
		made = make(id, L"BUTTON", field.label, BS_AUTOCHECKBOX | WS_TABSTOP, place, field.help);
		break;
	case Field::Color:
		made = make(id, L"BUTTON", "", BS_OWNERDRAW | WS_TABSTOP, place, field.help);
		break;
	case Field::Choice: case Field::FontName:
		place.height = 120;                          // with the opened list
		made = make(id, L"COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, place, field.help);
		for (const char* choice : field.choices)
			addItem(made, choice);
		break;
	}
	fields.push_back({ &field, made, label, note });
}

// ---- The lists ----

void AreaWindow::showAreas(std::size_t select)
{
	current = std::min(select, project.areas.size() - 1);
	const HWND box = control(AreaBox);
	SendMessageW(box, LB_RESETCONTENT, 0, 0);
	for (const AreaSettings& each : project.areas)
		SendMessageW(box, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide(each.name).c_str()));
	SendMessageW(box, LB_SETCURSEL, current, 0);
	EnableWindow(control(Delete), project.areas.size() > 1);
	EnableWindow(control(MoveUp), current > 0);
	EnableWindow(control(MoveDown), current + 1 < project.areas.size());
}

void AreaWindow::showFonts()
{
	const HWND box = control(FontBox);
	SendMessageW(box, LB_RESETCONTENT, 0, 0);
	for (const auto& font : project.fonts.all())
		SendMessageW(box, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide(font->name).c_str()));
	EnableWindow(control(RemoveFont), FALSE);   // until one is selected
}

void AreaWindow::addFonts()
{
	std::wstring files(32768, L'\0');
	OPENFILENAMEW dialog{};
	dialog.lStructSize = sizeof(dialog);
	dialog.hwndOwner = window;
	dialog.lpstrFilter = L"Pixel fonts (*.pixelfont)\0*.pixelfont\0";
	dialog.lpstrFile = files.data();
	dialog.nMaxFile = static_cast<DWORD>(files.size());
	dialog.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ALLOWMULTISELECT | OFN_EXPLORER;
	if (!GetOpenFileNameW(&dialog))
		return;

	// One file: its path. Several: the folder and then each name, with a zero between them.
	std::vector<std::wstring> parts;
	for (const wchar_t* part = files.c_str(); *part; part += parts.back().size() + 1)
		parts.push_back(part);
	for (std::size_t i = parts.size() == 1 ? 0 : 1; i < parts.size(); ++i)
	{
		const std::wstring path = parts.size() == 1 ? parts[0] : parts[0] + L"\\" + parts[i];
#ifdef _MSC_VER
		std::ifstream file(path, std::ios::binary);
#else
		std::ifstream file(utf8(path), std::ios::binary);
#endif
		std::string error;
		if (const auto font = Font::read({ std::istreambuf_iterator<char>(file), {} }, error))
			project.fonts.add(font);
		else
			MessageBoxW(window, (path + L"\n\n" + wide(error)).c_str(), L"This font cannot be used", MB_OK | MB_ICONWARNING);
	}
	showFonts();
	showFields();
}

void AreaWindow::removeFont()
{
	const int index = static_cast<int>(SendMessageW(control(FontBox), LB_GETCURSEL, 0, 0));
	if (index < 0)
		return;
	const std::string name = project.fonts.all()[static_cast<std::size_t>(index)]->name;
	project.fonts.remove(name);
	for (AreaSettings& each : project.areas)
		for (std::string* used : { &each.font, &each.rubyFont })
			if (sameName(*used, name))
				used->clear();
	showFonts();
	showFields();
}

// ---- The settings of the selected text area ----

void AreaWindow::showFields()
{
	for (const ShownField& shown : fields)
		showField(shown);
	afterChange();
}

void AreaWindow::showField(const ShownField& shown)
{
	filling = true;
	const Field& field = *shown.field;
	switch (field.kind)
	{
	case Field::Text: case Field::Lines: case Field::Number: case Field::Hundredths:
		writeText(shown.control, field.text(area()));
		break;
	case Field::Check:
		SendMessageW(shown.control, BM_SETCHECK, static_cast<WPARAM>(std::get<int>(field.get(area()))), 0);
		break;
	case Field::Choice:
		select(shown.control, std::get<int>(field.get(area())));
		break;
	case Field::Color:
		InvalidateRect(shown.control, nullptr, TRUE);
		break;
	case Field::FontName:
		showFontNames(shown);
		break;
	}
	filling = false;
}

void AreaWindow::showFontNames(const ShownField& shown)
{
	SendMessageW(shown.control, CB_RESETCONTENT, 0, 0);
	addItem(shown.control, shown.field == &styleGroup.fields[0] ? "(Built-in)" : "(None)");
	select(shown.control, 0);
	const std::string chosen = shown.field->text(area());
	const auto& all = project.fonts.all();
	for (std::size_t i = 0; i < all.size(); ++i)
	{
		addItem(shown.control, all[i]->name);
		if (sameName(all[i]->name, chosen))
			select(shown.control, static_cast<int>(i) + 1);
	}
}

void AreaWindow::readField(const ShownField& shown)
{
	const Field& field = *shown.field;
	switch (field.kind)
	{
	case Field::Text: case Field::Lines: case Field::Number: case Field::Hundredths:
		if (!field.setText(area(), readText(shown.control)))
			return;             // half a number, such as a minus sign: the old one is kept until it is complete
		break;
	case Field::Check:
		field.set(area(), static_cast<int>(SendMessageW(shown.control, BM_GETCHECK, 0, 0)));
		break;
	case Field::Choice:
		field.set(area(), selected(shown.control));
		break;
	case Field::Color:
	{
		int color = std::get<int>(field.get(area()));
		chooseColor(color);
		field.set(area(), color);
		InvalidateRect(shown.control, nullptr, TRUE);
		break;
	}
	case Field::FontName:
	{
		const int item = selected(shown.control);
		field.set(area(), item > 0 ? project.fonts.all()[static_cast<std::size_t>(item) - 1]->name : std::string());
		break;
	}
	}
	area() = withValidNumbers(area());
	if (shown.field == &positionAndSizeGroup.fields[0])   // the name
		showAreas(current);
	afterChange();
}

const AreaWindow::ShownField& AreaWindow::shownField(const Field& field) const
{
	return *std::find_if(fields.begin(), fields.end(), [&](const ShownField& shown) { return shown.field == &field; });
}

void AreaWindow::insertTag()
{
	const HMENU menu = CreatePopupMenu();
	for (std::size_t i = 0; i < tagMenu.size(); ++i)
	{
		const Tag& tag = tagMenu[i];
		const std::string entry = std::string(tag.name) + "\t" + tag.start + (*tag.end ? "..." : "") + tag.end;
		AppendMenuW(menu, *tag.name ? MF_STRING : MF_SEPARATOR, i + 1, wide(entry).c_str());
	}
	RECT button;
	GetWindowRect(control(InsertTag), &button);
	const int chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN, button.right, button.bottom, 0, window, nullptr);
	DestroyMenu(menu);
	if (chosen == 0)
		return;

	const Tag& tag = tagMenu[static_cast<std::size_t>(chosen) - 1];
	std::wstring start = wide(tag.start);
	if (tag.hasColor)
	{
		if (!chooseColor(tagColor))
			return;
		wchar_t color[20];
		swprintf_s(color, L"[color=#%06X]", static_cast<unsigned>(tagColor));
		start = color;
	}
	const HWND edit = shownField(textGroup.fields[0]).control;
	std::wstring text(static_cast<std::size_t>(GetWindowTextLengthW(edit)) + 1, L'\0');
	GetWindowTextW(edit, text.data(), static_cast<int>(text.size()));
	DWORD from = 0, to = 0;
	SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&from), reinterpret_cast<LPARAM>(&to));
	const std::wstring words = text.substr(from, to - from);
	SendMessageW(edit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>((start + words + wide(tag.end)).c_str()));
	SetFocus(edit);
	SendMessageW(edit, EM_SETSEL, from + start.size(), to + start.size());   // the same words again
}

void AreaWindow::afterChange()
{
	for (const ShownField& shown : fields)
	{
		const BOOL on = shown.field->hasEffect(area());
		for (HWND each : { shown.control, shown.label, shown.note })
			if (each)
				EnableWindow(each, on);
	}
	preview.show(area(), project.fonts);
	setPlaying(false);

	std::size_t index = 0;
	std::string message = findProblem(project.areas, index);
	for (const std::string& warning : preview.takeWarnings())
		if (message.empty())
			message = warning;
	writeText(control(Message), message);
}

// ---- The preview ----

void AreaWindow::drawPreview() { InvalidateRect(control(PreviewBox), nullptr, FALSE); }

void AreaWindow::setPlaying(bool on)
{
	if (on)
	{
		preview.play();
		playedSince = GetTickCount64();
		playedFrames = 0;
		SetTimer(window, Play, USER_TIMER_MINIMUM, nullptr);
	}
	else
	{
		KillTimer(window, Play);
		if (preview.isPlaying())
			preview.stop();
	}
	writeText(control(Play), on ? "Stop" : "Pla&y");
	drawPreview();
}

void AreaWindow::playFrames()
{
	constexpr int framesPerSecond = 60, mostAtOnce = 10;
	const int due = static_cast<int>((GetTickCount64() - playedSince) * framesPerSecond / 1000);
	for (playedFrames = std::max(playedFrames, due - mostAtOnce); playedFrames < due && preview.isPlaying(); ++playedFrames)
		preview.update();
	if (!preview.isPlaying())
		setPlaying(false);
	drawPreview();
}

bool AreaWindow::isInPreview(POINT point) const
{
	RECT place;
	GetWindowRect(control(PreviewBox), &place);
	ClientToScreen(window, &point);
	return PtInRect(&place, point) != FALSE;
}

// Dragging moves the text area, and a click continues the text
void AreaWindow::onMouse(UINT message, POINT point)
{
	if (message == WM_LBUTTONDOWN && isInPreview(point))
	{
		SetCapture(window);
		mouseIsDown = true;
		mouseDrags = false;
		mouseAt = point;
	}
	else if (message == WM_MOUSEMOVE && mouseIsDown)
	{
		const int x = point.x - mouseAt.x, y = point.y - mouseAt.y;
		mouseDrags = mouseDrags || std::abs(x) >= GetSystemMetrics(SM_CXDRAG) || std::abs(y) >= GetSystemMetrics(SM_CYDRAG);
		if (!mouseDrags)
			return;
		preview.drag(x, y);
		mouseAt = point;
		drawPreview();
	}
	else if (message == WM_LBUTTONUP && mouseIsDown)
	{
		ReleaseCapture();
		mouseIsDown = false;
		if (!mouseDrags && preview.isPlaying())
			preview.continueText();
	}
}

// ---- Colors ----

bool AreaWindow::chooseColor(int& color)
{
	static COLORREF ownColors[16] = {};
	CHOOSECOLORW dialog{};
	dialog.lStructSize = sizeof(dialog);
	dialog.hwndOwner = window;
	dialog.rgbResult = windowsColor(color);
	dialog.lpCustColors = ownColors;
	dialog.Flags = CC_RGBINIT | CC_FULLOPEN;
	if (!ChooseColorW(&dialog))
		return false;
	color = GetRValue(dialog.rgbResult) << 16 | GetGValue(dialog.rgbResult) << 8 | GetBValue(dialog.rgbResult);
	return true;
}

void AreaWindow::drawColor(const DRAWITEMSTRUCT& item, int color)
{
	const bool on = !(item.itemState & ODS_DISABLED);
	const HBRUSH brush = CreateSolidBrush(on ? windowsColor(color) : GetSysColor(COLOR_BTNFACE));
	FillRect(item.hDC, &item.rcItem, brush);
	DeleteObject(brush);
	FrameRect(item.hDC, &item.rcItem, GetSysColorBrush(on ? COLOR_WINDOWFRAME : COLOR_GRAYTEXT));
	if (item.itemState & ODS_FOCUS)
	{
		RECT inside = item.rcItem;
		InflateRect(&inside, -3, -3);
		DrawFocusRect(item.hDC, &inside);
	}
}

// ---- Messages ----

void AreaWindow::onCommand(int id, int code)
{
	if (id >= FirstField)
	{
		const ShownField& shown = fields[static_cast<std::size_t>(id - FirstField)];
		const Field::Kind kind = shown.field->kind;
		const bool isNumber = kind == Field::Number || kind == Field::Hundredths;
		const bool isTyped = isNumber || kind == Field::Text || kind == Field::Lines;
		const int change = isTyped ? EN_CHANGE : kind == Field::Check || kind == Field::Color ? BN_CLICKED : CBN_SELCHANGE;
		if (code == change && !filling)
			readField(shown);
		else if (isNumber && code == EN_KILLFOCUS)
			showField(shown);       // the one that is used, if the typed one was not possible
		return;
	}
	auto& areas = project.areas;
	const auto position = areas.begin() + static_cast<std::ptrdiff_t>(current);
	const auto showSelected = [&](std::size_t select) { showAreas(select), showFields(); };
	switch (id)
	{
	case AreaBox:
		if (code == LBN_SELCHANGE)
			showSelected(static_cast<std::size_t>(SendMessageW(control(AreaBox), LB_GETCURSEL, 0, 0)));
		break;
	case Create:
		areas.push_back(newArea(areas));
		showSelected(areas.size() - 1);
		break;
	case Duplicate:
		areas.insert(position + 1, copyBelow(area(), areas));
		showSelected(current + 1);
		break;
	case Delete:
		areas.erase(position);
		showSelected(current);
		break;
	case MoveUp:
		std::iter_swap(position, position - 1);
		showSelected(current - 1);
		break;
	case MoveDown:
		std::iter_swap(position, position + 1);
		showSelected(current + 1);
		break;
	case FontBox:
		if (code == LBN_SELCHANGE)
			EnableWindow(control(RemoveFont), TRUE);
		break;
	case AddFont:
		addFonts();
		break;
	case RemoveFont:
		removeFont();
		break;
	case Zoom:
		if (code == CBN_SELCHANGE)
		{
			const int item = selected(control(Zoom));
			preview.zoom = item > 0 ? Preview::zooms[item - 1] : 0;
			drawPreview();
		}
		break;
	case Play:
		setPlaying(!preview.isPlaying());
		break;
	case InsertTag:
		insertTag();
		break;
	case Background:
		chooseColor(preview.background);
		InvalidateRect(control(Background), nullptr, TRUE);
		drawPreview();
		break;
	case IDOK:
		onOk();
		break;
	case IDCANCEL:
		EndDialog(window, IDCANCEL);
		break;
	}
}

void AreaWindow::onOk()
{
	std::size_t index = 0;
	const std::string problem = findProblem(project.areas, index);
	if (problem.empty())
	{
		EndDialog(window, IDOK);
		return;
	}
	showAreas(index);
	showFields();
	SetFocus(shownField(positionAndSizeGroup.fields[0]).control);   // the name
	MessageBoxW(window, wide(problem).c_str(), L"Pixel Text", MB_OK | MB_ICONWARNING);
}

bool AreaWindow::onMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_INITDIALOG:
		makeControls();
		showAreas(0);
		showFonts();
		showFields();
		SetFocus(control(AreaBox));
		return false;                   // the focus was set here
	case WM_COMMAND:
		onCommand(LOWORD(wParam), HIWORD(wParam));
		return true;
	case WM_TIMER:
		playFrames();
		return true;
	case WM_LBUTTONDOWN: case WM_MOUSEMOVE: case WM_LBUTTONUP:
		onMouse(message, { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) });
		return true;
	case WM_DRAWITEM:
	{
		const DRAWITEMSTRUCT& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
		const int id = static_cast<int>(item.CtlID);
		if (id == PreviewBox)
		{
			const Image image = preview.draw(item.rcItem.right, item.rcItem.bottom);
			BITMAPINFO format{};
			format.bmiHeader = { sizeof(BITMAPINFOHEADER), image.width, -image.height, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
			SetDIBitsToDevice(item.hDC, 0, 0, static_cast<DWORD>(image.width), static_cast<DWORD>(image.height), 0, 0, 0,
				static_cast<UINT>(image.height), image.pixels.data(), &format, DIB_RGB_COLORS);
		}
		else
			drawColor(item, id == Background ? preview.background : std::get<int>(fields[static_cast<std::size_t>(id - FirstField)].field->get(area())));
		return true;
	}
	}
	return false;
}

INT_PTR CALLBACK AreaWindow::receive(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	if (message == WM_INITDIALOG)
	{
		SetWindowLongPtrW(window, DWLP_USER, lParam);
		reinterpret_cast<AreaWindow*>(lParam)->window = window;
	}
	auto* const self = reinterpret_cast<AreaWindow*>(GetWindowLongPtrW(window, DWLP_USER));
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

bool AreaWindow::open(HWND parent)
{
	const ModernLook look;

	// An empty window with the font Segoe UI 9; makeControls() fills it
	struct
	{
		DLGTEMPLATE dialog{ DS_SETFONT | DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU, 0, 0, 0, 0, windowWidth, windowHeight };
		WORD menu = 0, type = 0;
		wchar_t title[23] = L"Pixel Text: Text areas";
		WORD fontSize = 9;
		wchar_t font[9] = L"Segoe UI";
	} const description;
	HINSTANCE module = nullptr;
	GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&receive), &module);
	return DialogBoxIndirectParamW(module, &description.dialog, parent, &receive, reinterpret_cast<LPARAM>(this)) == IDOK;
}

}

bool showAreaWindow(void* parent, Project& project)
{
	AreaWindow window(project);
	if (!window.open(static_cast<HWND>(parent)))
		return false;
	project = std::move(window.project);
	return true;
}

}
