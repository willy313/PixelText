// The Text areas window for Windows. Its controls are made from the tables in AreaFields.hpp, and it works on a copy of the
// project until the user clicks OK.
#include "Files.hpp"
#include "../AreaFields.hpp"
#include "../EditorWindows.hpp"
#include "../KitEditing.hpp"
#include "../Preview.hpp"
#include <commdlg.h>

namespace pixeltext
{

namespace
{

constexpr int titleHeight = 11, labelWidth = 66, margin = 6, gap = 3;

enum Id : int
{
	AreaBox = 100, AddArea, Duplicate, RemoveArea, MoveUp, MoveDown, FontBox, AddFont, RemoveFont, IconBox, AddIcon, RemoveIcon,
	PreviewBox, Zoom, Play, Background, InsertTag, Message,
	FirstField = 1000,
};

class AreaWindow : public Window
{
public:
	explicit AreaWindow(Project project) : project(std::move(project)) {}
	Project project;

private:
	void makeControls() override;
	void onCommand(int id, int code) override;
	void onDraw(const DRAWITEMSTRUCT& item) override;
	LRESULT onNotify(NMHDR& message) override;
	void onMouse(UINT message, POINT point) override;
	void onTimer() override;
	void onFieldCommand(int index, int code);
	void onOk();

	// ---- Making the controls ----
	void makeGroup(const FieldGroup& group, Place place);
	void makeField(const Field& field, Place place);

	// ---- The lists ----
	AreaSettings& area() { return project.areas[current]; }
	void showAreas(std::size_t select);
	void showFonts();
	void addFonts();
	void removeFont();
	void showIcons();
	void removeIcon();

	// ---- The settings of the selected text area ----
	struct ShownField
	{
		const Field* field;
		HWND control, label, note;   // label and note: null when it has none
	};
	const ShownField& shownField(const Field& field) const;
	void showFields();
	void showField(const ShownField& shown);
	void readField(const ShownField& shown);
	void afterChange();         // grays out fields and draws the preview

	void chooseTag();
	void insertTag(const std::string& start, const std::string& end);   // around the selected words

	// ---- The preview ----
	void drawPreview();
	void setPlaying(bool on);
	bool isInPreview(POINT point) const;

	bool chooseColor(int& color);   // false: the user clicked Cancel
	static void drawColor(const DRAWITEMSTRUCT& item, int color);

	std::vector<ShownField> fields;     // the id of a control is FirstField + its index
	std::size_t current = 0;            // the selected text area

	int tagColor = 0xFFD040;            // the last one that the user chose for a [color] tag

	Preview preview;
	ULONGLONG playedSince = 0;          // milliseconds
	int playedFrames = 0;
	bool mouseIsDown = false, mouseDrags = false;
	POINT mouseAt{};
};

// ---- Making the controls ----

void AreaWindow::makeControls()
{
	// Left: the lists
	make(0, L"STATIC", "Text areas", 0, { 8, 6, 88, 9 });
	make(AreaBox, L"LISTBOX", "", listBox, { 8, 16, 88, 74 }, "The last one in the list is drawn on top.");
	make(AddArea, L"BUTTON", "&Add", pushButton, { 8, 93, 42, buttonHeight }, "Adds a text area with the standard settings, below the last one");
	make(Duplicate, L"BUTTON", "D&uplicate", pushButton, { 54, 93, 42, buttonHeight }, "Copies the selected text area and places the copy below it. menu1 becomes menu2");
	make(RemoveArea, L"BUTTON", "&Remove", pushButton, { 8, 109, 42, buttonHeight }, "Removes the selected text area. At least one must remain");
	make(MoveUp, L"BUTTON", "U&p", pushButton, { 54, 109, 18, buttonHeight }, "The last one in the list is drawn on top.");
	make(MoveDown, L"BUTTON", "D&own", pushButton, { 74, 109, 22, buttonHeight }, "The last one in the list is drawn on top.");

	make(0, L"STATIC", "Fonts in this object", 0, { 8, 131, 88, 9 });
	make(FontBox, L"LISTBOX", "", listBox, { 8, 141, 88, 38 }, "Text areas and events can use these fonts. They are part of your game, so players need no font files.");
	make(AddFont, L"BUTTON", "Add...", pushButton, { 8, 182, 42, buttonHeight }, "Adds .pixelfont files, made with the font tool");
	make(RemoveFont, L"BUTTON", "Remove", pushButton, { 54, 182, 42, buttonHeight }, "Removes the selected font from this object");

	make(0, L"STATIC", "Icons in this object", 0, { 8, 204, 88, 9 });
	makeTable(IconBox, LVS_REPORT | LVS_NOCOLUMNHEADER, { 8, 214, 88, 77 }, { { "", 76 } },
		"Pictures for your texts, such as a coin. [icon=coin] shows the one with the name coin. Pictures of keys and buttons belong in the window Buttons.");
	make(AddIcon, L"BUTTON", "Add...", pushButton, { 8, 294, 42, buttonHeight },
		"Adds .png pictures and animated .gif pictures. The name of the file is the name of the icon, and an icon with the same name is replaced.");
	make(RemoveIcon, L"BUTTON", "Remove", pushButton, { 54, 294, 42, buttonHeight }, "Removes the selected icon from this object");

	// Middle: the preview, the text and how it is typed
	make(PreviewBox, L"STATIC", "", SS_OWNERDRAW, { 102, 8, 318, 112 });
	make(0, L"STATIC", "Zoom", SS_CENTERIMAGE, { 102, 123, 22, buttonHeight });
	make(Zoom, L"COMBOBOX", "", dropDown, { 126, 124, 48, 120 }, "Fit shows the whole text area. Drag the preview to move it");
	make(Play, L"BUTTON", "Pla&y", pushButton, { 182, 123, 50, buttonHeight }, "Plays typing, effects and pages as in the game. Click the preview to continue");
	make(0, L"STATIC", "Preview background", SS_CENTERIMAGE | SS_RIGHT, { 312, 123, 76, buttonHeight });
	make(Background, L"BUTTON", "", BS_OWNERDRAW | WS_TABSTOP, { 392, 124, 28, controlHeight }, "Only for the preview, so that light and dark text can both be seen");

	make(0, L"BUTTON", textGroup.title, BS_GROUPBOX, { 102, 140, 318, 88 });
	makeField(textGroup.fields[0], { 108, 148, 100, controlHeight });
	make(InsertTag, L"BUTTON", "Insert &tag...", pushButton, { 356, 147, 58, buttonHeight }, "Puts a tag into the text, around the selected words");
	makeField(textGroup.fields[1], { 108, 164, 306, 59 });
	makeGroup(typingAndPagesGroup, { 102, 230, 318, 78 });

	// Right: the place and the look
	makeGroup(positionAndSizeGroup, { 426, 4, 146, 78 });
	makeGroup(styleGroup, { 426, 84, 146, 224 });

	make(Message, L"STATIC", "", SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS, { 8, 314, 440, 14 });
	make(IDOK, L"BUTTON", "OK", BS_DEFPUSHBUTTON | WS_TABSTOP, { 464, 314, 52, buttonHeight });
	make(IDCANCEL, L"BUTTON", "Cancel", pushButton, { 520, 314, 52, buttonHeight });

	addItem(control(Zoom), "Fit");
	for (int percent : Preview::zooms)
		addItem(control(Zoom), std::to_string(percent) + " %");
	select(control(Zoom), 0);

	showAreas(0);
	showFonts();
	showIcons();
	showFields();
	SetFocus(control(AreaBox));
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
		made = make(id, L"COMBOBOX", "", dropDown, place, field.help);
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
	EnableWindow(control(RemoveArea), project.areas.size() > 1);
	EnableWindow(control(MoveUp), current > 0);
	EnableWindow(control(MoveDown), current + 1 < project.areas.size());
}

void AreaWindow::showFonts()
{
	const HWND box = control(FontBox);
	SendMessageW(box, LB_RESETCONTENT, 0, 0);
	for (const auto& font : project.kit.fonts.all())
		SendMessageW(box, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide(font->name).c_str()));
	EnableWindow(control(RemoveFont), FALSE);   // until one is selected
}

void AreaWindow::addFonts()
{
	for (const Path& file : chooseFiles(window, L"Pixel fonts (*.pixelfont)\0*.pixelfont\0", true))
	{
		std::string error;
		if (const auto font = Font::read(readFile(file), error))
			project.kit.fonts.add(font);
		else
			showProblem(utf8(file.filename().wstring()) + "\n" + error);
	}
	showFonts();
	showFields();
}

void AreaWindow::removeFont()
{
	const int index = static_cast<int>(SendMessageW(control(FontBox), LB_GETCURSEL, 0, 0));
	if (index < 0)
		return;
	const std::string name = project.kit.fonts.all()[static_cast<std::size_t>(index)]->name;
	project.kit.fonts.remove(name);
	for (AreaSettings& each : project.areas)
		for (std::string* used : { &each.font, &each.rubyFont })
			if (sameName(*used, name))
				used->clear();
	showFonts();
	showFields();
}

void AreaWindow::showIcons()
{
	constexpr SIZE size{ 24, 18 };
	const HWND box = control(IconBox);
	const auto& icons = project.kit.icons.all();
	ListView_DeleteAllItems(box);
	setPictures(box, LVSIL_SMALL, icons, size);
	for (std::size_t i = 0; i < icons.size(); ++i)
		setCell(box, static_cast<int>(i), 0, icons[i]->name, static_cast<int>(i));
	EnableWindow(control(RemoveIcon), FALSE);   // until one is selected
}

void AreaWindow::removeIcon()
{
	const int row = selectedRow(control(IconBox));
	if (row < 0)
		return;
	project.kit.icons.remove(std::string(project.kit.icons.all()[static_cast<std::size_t>(row)]->name));
	showIcons();
	afterChange();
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
		showFontNames(shown.control, &field == &styleGroup.fields[0] ? "(Built-in)" : "(None)", project.kit.fonts, field.text(area()));
		break;
	}
	filling = false;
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
		field.set(area(), selectedFont(shown.control, project.kit.fonts));
		break;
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

// Icons and buttons are in menus of their own, with their pictures
void AreaWindow::chooseTag()
{
	struct Choice
	{
		std::string start, end;
		bool hasColor;
	};
	std::vector<Choice> choices;                // a menu gives back the number of the entry, from 1
	std::vector<HBITMAP> pictures;
	const auto add = [&](HMENU menu, const std::string& name, const Choice& choice)
	{
		choices.push_back(choice);
		AppendMenuW(menu, MF_STRING, choices.size(), wide(name + "\t" + choice.start + (choice.end.empty() ? "" : "..." + choice.end)).c_str());
	};
	const auto addPicture = [&](HMENU menu, const std::string& name, const std::string& tag, const std::shared_ptr<const Picture>& picture)
	{
		const int size = GetSystemMetrics(SM_CXSMICON);
		add(menu, name, { tag, "", false });
		if (!picture)
			return;
		MENUITEMINFOW item{};
		item.cbSize = sizeof(item);
		item.fMask = MIIM_BITMAP;
		item.hbmpItem = pictures.emplace_back(makeBitmap(thumbnail(*picture, size, size), true));
		SetMenuItemInfoW(menu, static_cast<UINT>(choices.size()), FALSE, &item);
	};

	const Kit& kit = project.kit;
	const HMENU menu = CreatePopupMenu();
	for (const Tag& tag : tagMenu)
	{
		const HMENU names = tag.choice == Tag::AButton || tag.choice == Tag::AnIcon ? CreatePopupMenu() : nullptr;
		if (tag.choice == Tag::AButton)
			for (const Button& button : kit.buttons.buttons)
				addPicture(names, button.name, tag.start + button.name + tag.end, kit.picture({ PictureTag::Button, button.name }));
		if (tag.choice == Tag::AnIcon)
			for (const auto& icon : kit.icons.all())
				addPicture(names, icon->name, tag.start + icon->name + tag.end, icon);
		if (names)
			AppendMenuW(menu, MF_POPUP | (GetMenuItemCount(names) > 0 ? MF_ENABLED : MF_GRAYED), reinterpret_cast<UINT_PTR>(names), wide(tag.name).c_str());
		else if (*tag.name)
			add(menu, tag.name, { tag.start, tag.end, tag.choice == Tag::AColor });
		else
			AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
	}
	RECT button;
	GetWindowRect(control(InsertTag), &button);
	const int chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN, button.right, button.bottom, 0, window, nullptr);
	DestroyMenu(menu);
	for (const HBITMAP picture : pictures)
		DeleteObject(picture);
	if (chosen == 0)
		return;

	Choice& choice = choices[static_cast<std::size_t>(chosen) - 1];
	if (choice.hasColor)
	{
		if (!chooseColor(tagColor))
			return;
		char color[20];
		std::snprintf(color, sizeof(color), "[color=#%06X]", static_cast<unsigned>(tagColor));
		choice.start = color;
	}
	insertTag(choice.start, choice.end);
}

void AreaWindow::insertTag(const std::string& startTag, const std::string& endTag)
{
	const std::wstring start = wide(startTag);
	const HWND edit = shownField(textGroup.fields[1]).control;
	std::wstring text(static_cast<std::size_t>(GetWindowTextLengthW(edit)) + 1, L'\0');
	GetWindowTextW(edit, text.data(), static_cast<int>(text.size()));
	DWORD from = 0, to = 0;
	SendMessageW(edit, EM_GETSEL, reinterpret_cast<WPARAM>(&from), reinterpret_cast<LPARAM>(&to));
	const std::wstring words = text.substr(from, to - from);
	SendMessageW(edit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>((start + words + wide(endTag)).c_str()));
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
	preview.show(area(), project.kit);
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

void AreaWindow::onTimer()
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

void AreaWindow::onFieldCommand(int index, int code)
{
	const ShownField& shown = fields[static_cast<std::size_t>(index)];
	const Field::Kind kind = shown.field->kind;
	const bool isNumber = kind == Field::Number || kind == Field::Hundredths;
	const bool isTyped = isNumber || kind == Field::Text || kind == Field::Lines;
	const int change = isTyped ? EN_CHANGE : kind == Field::Check || kind == Field::Color ? BN_CLICKED : CBN_SELCHANGE;
	if (code == change && !filling)
		readField(shown);
	else if (isNumber && code == EN_KILLFOCUS)
		showField(shown);           // the one that is used, if the typed one was not possible
}

void AreaWindow::onCommand(int id, int code)
{
	if (id >= FirstField)
	{
		onFieldCommand(id - FirstField, code);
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
	case AddArea:
		areas.push_back(newArea(areas));
		showSelected(areas.size() - 1);
		break;
	case Duplicate:
		areas.insert(position + 1, copyBelow(area(), areas));
		showSelected(current + 1);
		break;
	case RemoveArea:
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
	case AddIcon:
		addPictures(window, chooseFiles(window, L"Pictures (*.png, *.gif)\0*.png;*.gif\0", true), project.kit.icons);
		showIcons();
		afterChange();
		break;
	case RemoveIcon:
		removeIcon();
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
		chooseTag();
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
		close(IDCANCEL);
		break;
	}
}

void AreaWindow::onOk()
{
	std::size_t index = 0;
	const std::string problem = findProblem(project.areas, index);
	if (problem.empty())
	{
		close(IDOK);
		return;
	}
	showAreas(index);
	showFields();
	SetFocus(shownField(positionAndSizeGroup.fields[0]).control);   // the name
	showProblem(problem);
}

LRESULT AreaWindow::onNotify(NMHDR& message)
{
	if (message.idFrom == IconBox && message.code == LVN_ITEMCHANGED)
		EnableWindow(control(RemoveIcon), selectedRow(message.hwndFrom) >= 0);
	return 0;
}

void AreaWindow::onDraw(const DRAWITEMSTRUCT& item)
{
	const int id = static_cast<int>(item.CtlID);
	if (id == PreviewBox)
		drawImage(item.hDC, preview.draw(item.rcItem.right, item.rcItem.bottom));
	else
		drawColor(item, id == Background ? preview.background : std::get<int>(fields[static_cast<std::size_t>(id - FirstField)].field->get(area())));
}

}

bool showAreaWindow(void* parent, Project& project)
{
	constexpr int width = 580, height = 334;
	AreaWindow window(project);
	if (!window.open(static_cast<HWND>(parent), L"Pixel Text: Text areas", width, height))
		return false;
	project = std::move(window.project);
	return true;
}

}
