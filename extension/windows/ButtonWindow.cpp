// The Buttons window for Windows: the pictures of each controller, and the table that says which one each button shows. It
// works on a copy of the kit until the user clicks OK.
#include "Files.hpp"
#include "../AreaFields.hpp"
#include "../EditorWindows.hpp"
#include "../KitEditing.hpp"

namespace pixeltext
{

namespace
{

constexpr SIZE cellPicture{ 60, 36 }, gridPicture{ 60, 36 };       // pixels
constexpr int sampleBackground = 0x506878;
constexpr COLORREF red = RGB(180, 32, 32), lightRed = RGB(255, 236, 234), lightBlue = RGB(222, 238, 252), blue = RGB(0, 103, 192);

enum Id : int
{
	ControllerBox = 100, AddFolder, RemoveController, AtStart,
	Table, AddButton, RenameButton, RemoveButton, InText, NameTyped,
	PictureGroup, Find, PictureBox,
	SampleText, SampleFont, SampleBox, Message,
};

class ButtonWindow : public Window
{
public:
	explicit ButtonWindow(Kit kit) : kit(std::move(kit)) {}
	Kit kit;

private:
	void makeControls() override;
	void onCommand(int id, int code) override;
	void onDraw(const DRAWITEMSTRUCT& item) override;
	LRESULT onNotify(NMHDR& message) override;

	// ---- Controllers ----
	void showControllers();
	void addFolder();
	void addController(const Path& folder, const std::vector<Path>& pictures);
	void removeController();

	// ---- The table: a row for each button, and a column for each controller ----
	ButtonTable& table() { return kit.buttons; }
	Button* currentButton() { return row < table().buttons.size() ? &table().buttons[row] : nullptr; }
	Controller* currentController() { return column < table().controllers.size() ? &table().controllers[column] : nullptr; }
	void showTable();
	void selectCell(std::size_t newRow, std::size_t newColumn);
	void drawRow(const NMLVCUSTOMDRAW& draw);
	void drawCell(HDC target, RECT place, const Button& button, const Controller& controller, bool chosen);
	void renameButton() { SetFocus(control(Table)); ListView_EditLabel(control(Table), static_cast<int>(row)); }
	void useNewName(std::size_t namedRow);

	// ---- The pictures for the selected cell ----
	void showPictures();
	void usePicture(int item);

	void afterChange();         // shows the sample and the missing pictures
	void drawSampleBox(const DRAWITEMSTRUCT& item);

	std::size_t row = 0, column = 0;                                // the selected cell
	std::vector<std::shared_ptr<const Picture>> shownPictures;      // the ones that match Find
	std::string newName;                                            // that the user has just typed
	bool ownSample = false;                                         // the user has typed a sample
};

// ---- Making the controls ----

void ButtonWindow::makeControls()
{
	make(0, L"STATIC", "Controllers", 0, { 8, 6, 100, 9 });
	makeTable(ControllerBox, LVS_REPORT | LVS_NOCOLUMNHEADER, { 8, 16, 100, 112 }, { { "", 72 }, { "", 24 } }, "The number is how many pictures it has.");
	make(AddFolder, L"BUTTON", "Add &folder...", pushButton, { 8, 132, 54, buttonHeight },
		"Adds a controller from a folder with .png and .gif pictures. The folder is the name of the controller, and each file the name of a picture. "
		"A folder with a folder for each controller adds them all.");
	make(RemoveController, L"BUTTON", "Remove", pushButton, { 66, 132, 42, buttonHeight }, "Removes the selected controller, with its pictures");
	make(0, L"STATIC", "Controller at start", 0, { 8, 190, 100, 9 });
	make(AtStart, L"COMBOBOX", "", dropDown, { 8, 200, 100, 120 }, "What the texts show until an event uses Set controller");

	make(0, L"BUTTON", "Buttons", BS_GROUPBOX, { 116, 4, 256, 214 });
	makeTable(Table, LVS_REPORT | LVS_EDITLABELS | LVS_NOSORTHEADER, { 122, 16, 244, 178 }, {}, "Click a cell, then a picture on the right.");
	make(AddButton, L"BUTTON", "&Add", pushButton, { 122, 199, 42, buttonHeight }, "Adds something that the player can do, such as jump");
	make(RenameButton, L"BUTTON", "Re&name", pushButton, { 168, 199, 42, buttonHeight });
	make(RemoveButton, L"BUTTON", "&Remove", pushButton, { 214, 199, 42, buttonHeight });
	make(InText, L"STATIC", "", SS_CENTERIMAGE | SS_ENDELLIPSIS | SS_NOPREFIX, { 262, 199, 104, buttonHeight });

	make(PictureGroup, L"BUTTON", "", BS_GROUPBOX, { 380, 4, 192, 214 });
	make(0, L"STATIC", "Find", SS_CENTERIMAGE, { 386, 16, 20, controlHeight });
	make(Find, L"EDIT", "", ES_AUTOHSCROLL | WS_TABSTOP, { 408, 16, 158, controlHeight });
	makeTable(PictureBox, LVS_ICON | LVS_AUTOARRANGE, { 386, 32, 180, 162 }, {});
	make(0, L"STATIC", "Click a picture to use it.", SS_CENTERIMAGE, { 386, 199, 180, buttonHeight });

	make(0, L"BUTTON", "Sample", BS_GROUPBOX, { 8, 222, 564, 87 });
	make(SampleText, L"EDIT", sampleText(table()), ES_AUTOHSCROLL | WS_TABSTOP, { 14, 233, 440, controlHeight }, "Try your buttons in a text. It is not saved.");
	make(0, L"STATIC", "Font", SS_CENTERIMAGE, { 462, 233, 20, controlHeight });
	make(SampleFont, L"COMBOBOX", "", dropDown, { 484, 233, 82, 120 }, "Only for this sample");
	make(SampleBox, L"STATIC", "", SS_OWNERDRAW, { 14, 249, 552, 55 });
	showFontNames(control(SampleFont), "(Built-in)", kit.fonts, "");

	make(Message, L"STATIC", "", SS_CENTERIMAGE | SS_ENDELLIPSIS | SS_NOPREFIX, { 8, 314, 446, buttonHeight });
	make(IDOK, L"BUTTON", "OK", BS_DEFPUSHBUTTON | WS_TABSTOP, { 464, 314, 52, buttonHeight });
	make(IDCANCEL, L"BUTTON", "Cancel", pushButton, { 520, 314, 52, buttonHeight });

	showControllers();
	showTable();
	SetFocus(control(Table));
}

// ---- Controllers ----

void ButtonWindow::showControllers()
{
	const HWND box = control(ControllerBox), atStart = control(AtStart);
	ListView_DeleteAllItems(box);
	SendMessageW(atStart, CB_RESETCONTENT, 0, 0);
	for (std::size_t i = 0; i < table().controllers.size(); ++i)
	{
		const Controller& controller = table().controllers[i];
		setCell(box, static_cast<int>(i), 0, controller.name);
		setCell(box, static_cast<int>(i), 1, std::to_string(controller.pictures.all().size()));
		addItem(atStart, controller.name);
		if (sameName(controller.name, table().controller))
			select(atStart, static_cast<int>(i));
	}
	EnableWindow(control(RemoveController), FALSE);     // until one is selected
	EnableWindow(atStart, !table().controllers.empty());
}

void ButtonWindow::addFolder()
{
	const Path folder = chooseFolder(window, L"A folder with the pictures of a controller, or with a folder for each controller");
	if (folder.empty())
		return;
	bool found = false;
	const auto addFrom = [&](const Path& from)
	{
		const std::vector<Path> pictures = picturesIn(from);
		if (!pictures.empty())
			addController(from, pictures);
		return found |= !pictures.empty();
	};
	if (!addFrom(folder))
		for (const Path& inside : foldersIn(folder))
			addFrom(inside);
	if (!found)
		showProblem("There are no .png or .gif pictures in this folder.");
	showControllers();
	showTable();
}

void ButtonWindow::addController(const Path& folder, const std::vector<Path>& files)
{
	PictureList pictures;
	addPictures(window, files, pictures);
	if (!pictures.all().empty())
		table().addController(nameOf(folder)).pictures.add(pictures);
}

void ButtonWindow::removeController()
{
	const int selectedController = selectedRow(control(ControllerBox));
	if (selectedController < 0)
		return;
	table().removeController(std::string(table().controllers[static_cast<std::size_t>(selectedController)].name));
	showControllers();
	showTable();
}

// ---- The table ----

void ButtonWindow::showTable()
{
	const HWND list = control(Table);
	filling = true;
	ListView_DeleteAllItems(list);
	while (ListView_DeleteColumn(list, 0)) {}
	addColumn(list, 0, "Used for", 66);
	for (std::size_t i = 0; i < table().controllers.size(); ++i)
		addColumn(list, static_cast<int>(i) + 1, table().controllers[i].name, 84);
	setPictures(list, LVSIL_SMALL, {}, { 1, cellPicture.cy + 6 });      // only makes the rows high enough
	for (std::size_t i = 0; i < table().buttons.size(); ++i)
		setCell(list, static_cast<int>(i), 0, table().buttons[i].name);
	filling = false;
	selectCell(std::min(row, std::max<std::size_t>(table().buttons.size(), 1) - 1), std::min(column, std::max<std::size_t>(table().controllers.size(), 1) - 1));
	afterChange();
}

void ButtonWindow::selectCell(std::size_t newRow, std::size_t newColumn)
{
	const bool isAnother = row != newRow || column != newColumn;
	row = newRow;
	column = newColumn;
	const Button* const button = currentButton();
	const Controller* const controller = currentController();
	filling = true;
	if (isAnother)
		writeText(control(Find), "");
	if (button)
		selectRow(control(Table), static_cast<int>(row));
	filling = false;
	InvalidateRect(control(Table), nullptr, FALSE);
	EnableWindow(control(RenameButton), button != nullptr);
	EnableWindow(control(RemoveButton), button != nullptr);
	writeText(control(InText), button ? "In text: [button=" + button->name + "]" : "");
	writeText(control(PictureGroup), button && controller ? "\"" + button->name + "\" on " + controller->name : controller ? controller->name : "Pictures");
	showPictures();
}

// The table is drawn here and not by Windows, because one cell is selected and not a whole row
void ButtonWindow::drawRow(const NMLVCUSTOMDRAW& draw)
{
	const HWND list = control(Table);
	const std::size_t drawnRow = draw.nmcd.dwItemSpec;
	if (drawnRow >= table().buttons.size())
		return;
	const Button& button = table().buttons[drawnRow];
	SetBkMode(draw.nmcd.hdc, TRANSPARENT);
	RECT name;
	ListView_GetItemRect(list, static_cast<int>(drawnRow), &name, LVIR_LABEL);
	FillRect(draw.nmcd.hdc, &name, GetSysColorBrush(COLOR_WINDOW));
	InflateRect(&name, -6, 0);
	SetTextColor(draw.nmcd.hdc, GetSysColor(COLOR_WINDOWTEXT));
	DrawTextW(draw.nmcd.hdc, wide(button.name).c_str(), -1, &name, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
	for (std::size_t i = 0; i < table().controllers.size(); ++i)
	{
		RECT place;
		ListView_GetSubItemRect(list, static_cast<int>(drawnRow), static_cast<int>(i) + 1, LVIR_BOUNDS, &place);
		drawCell(draw.nmcd.hdc, place, button, table().controllers[i], drawnRow == row && i == column);
	}
}

void ButtonWindow::drawCell(HDC target, RECT place, const Button& button, const Controller& controller, bool chosen)
{
	const auto picture = table().picture(button, controller);
	const HBRUSH background = CreateSolidBrush(!picture ? lightRed : chosen ? lightBlue : GetSysColor(COLOR_WINDOW)), frame = CreateSolidBrush(blue);
	FillRect(target, &place, background);
	if (chosen)
	{
		FrameRect(target, &place, frame);
		InflateRect(&place, -1, -1);
		FrameRect(target, &place, frame);
		InflateRect(&place, 1, 1);
	}
	DeleteObject(background);
	DeleteObject(frame);

	place.left += 6;
	place.right -= 4;
	if (picture)
	{
		const Image image = thumbnail(*picture, cellPicture.cx, cellPicture.cy);
		drawImage(target, image, place.left, (place.top + place.bottom - image.height) / 2);
		place.left += image.width + 6;
	}
	SetTextColor(target, picture ? GetSysColor(COLOR_WINDOWTEXT) : red);
	DrawTextW(target, picture ? wide(picture->name).c_str() : L"! missing", -1, &place, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}

// The name was typed in the table
void ButtonWindow::useNewName(std::size_t namedRow)
{
	if (namedRow >= table().buttons.size())
		return;
	Button& button = table().buttons[namedRow];
	const std::string problem = findProblem(table(), newName, button);
	if (problem.empty())
		button.name = newName;
	showTable();
	if (!problem.empty())
	{
		showProblem(problem);
		selectCell(namedRow, column);
		renameButton();
	}
}

// ---- The pictures ----

void ButtonWindow::showPictures()
{
	const HWND box = control(PictureBox);
	const std::string wanted = lowerCase(readText(control(Find)));
	const Controller* const controller = currentController();
	const auto used = currentButton() && controller ? table().picture(*currentButton(), *controller) : nullptr;

	filling = true;
	ListView_DeleteAllItems(box);
	shownPictures.clear();
	if (controller)
		for (const auto& picture : controller->pictures.all())
			if (lowerCase(picture->name).find(wanted) != std::string::npos)
				shownPictures.push_back(picture);
	setPictures(box, LVSIL_NORMAL, shownPictures, gridPicture);
	ListView_SetIconSpacing(box, gridPicture.cx + 12, gridPicture.cy + 40);      // room for a name of two lines
	for (std::size_t i = 0; i < shownPictures.size(); ++i)
	{
		setCell(box, static_cast<int>(i), 0, shownPictures[i]->name, static_cast<int>(i));
		if (shownPictures[i] == used)
			selectRow(box, static_cast<int>(i));
	}
	filling = false;
}

void ButtonWindow::usePicture(int item)
{
	Button* const button = currentButton();
	const Controller* const controller = currentController();
	if (!button || !controller)
		return;
	button->pictures[controller->name] = shownPictures[static_cast<std::size_t>(item)]->name;
	InvalidateRect(control(Table), nullptr, FALSE);
	afterChange();
}

// ---- The sample ----

void ButtonWindow::afterChange()
{
	if (!ownSample)
	{
		filling = true;
		writeText(control(SampleText), sampleText(table()));
		filling = false;
	}
	writeText(control(Message), table().controllers.empty() ? "Start with Add folder... and choose a folder with the pictures of a controller."
		: table().buttons.empty() ? "Now add what the player can do, such as jump." : missingPictures(table()));
	InvalidateRect(control(SampleBox), nullptr, FALSE);
}

void ButtonWindow::drawSampleBox(const DRAWITEMSTRUCT& item)
{
	constexpr int nameWidth = 90, space = 8;
	const RECT& all = item.rcItem;
	const HBRUSH background = CreateSolidBrush(windowsColor(sampleBackground));
	FillRect(item.hDC, &all, background);
	DeleteObject(background);
	const Sample sample = drawSample(kit, readText(control(SampleText)), selectedFont(control(SampleFont), kit.fonts), all.right - nameWidth, all.bottom, sampleBackground);
	drawImage(item.hDC, sample.image, nameWidth);
	SetBkMode(item.hDC, TRANSPARENT);
	SetTextColor(item.hDC, RGB(255, 255, 255));
	for (std::size_t i = 0; i < sample.lines.size(); ++i)
	{
		RECT place{ space, sample.lines[i] - space, nameWidth - space, sample.lines[i] + space };
		DrawTextW(item.hDC, wide(table().controllers[i].name).c_str(), -1, &place, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
	}
}

// ---- Messages ----

void ButtonWindow::onCommand(int id, int code)
{
	if (ListView_GetEditControl(control(Table)) && (id == IDOK || id == IDCANCEL))
	{
		// Enter and Escape end the renaming, and not the window
		if (id == IDCANCEL)
			ListView_CancelEditLabel(control(Table));
		else
			SetFocus(control(Table));
		return;
	}
	switch (id)
	{
	case AddFolder:
		addFolder();
		break;
	case RemoveController:
		removeController();
		break;
	case AtStart:
		if (code == CBN_SELCHANGE)
			table().controller = table().controllers[static_cast<std::size_t>(selected(control(AtStart)))].name;
		break;
	case AddButton:
		table().addButton(freeName("button", [&](const std::string& name) { return table().findButton(name) != nullptr; }));
		row = table().buttons.size() - 1;
		showTable();
		renameButton();
		break;
	case RenameButton:
		renameButton();
		break;
	case NameTyped:
		useNewName(static_cast<std::size_t>(code));
		break;
	case RemoveButton:
		if (currentButton())
			table().removeButton(std::string(currentButton()->name));
		showTable();
		break;
	case Find:
		if (code == EN_CHANGE && !filling)
			showPictures();
		break;
	case SampleText:
		if (code == EN_CHANGE && !filling)
		{
			ownSample = true;
			afterChange();
		}
		break;
	case SampleFont:
		if (code == CBN_SELCHANGE)
			afterChange();
		break;
	case IDOK:
	case IDCANCEL:
		close(id);
		break;
	}
}

LRESULT ButtonWindow::onNotify(NMHDR& message)
{
	const auto& change = reinterpret_cast<const NMLISTVIEW&>(message);
	const bool isSelected = message.code == LVN_ITEMCHANGED && !filling && (change.uNewState & LVIS_SELECTED);
	switch (message.idFrom)
	{
	case ControllerBox:
		if (message.code == LVN_ITEMCHANGED)
			EnableWindow(control(RemoveController), selectedRow(message.hwndFrom) >= 0);
		break;
	case PictureBox:
		if (isSelected)
			usePicture(change.iItem);
		break;
	case Table:
		switch (message.code)
		{
		case LVN_ITEMCHANGED:
			if (isSelected)
				selectCell(static_cast<std::size_t>(change.iItem), column);
			break;
		case NM_CLICK:
		{
			const auto& click = reinterpret_cast<const NMITEMACTIVATE&>(message);
			if (click.iItem >= 0 && click.iSubItem > 0)
				selectCell(static_cast<std::size_t>(click.iItem), static_cast<std::size_t>(click.iSubItem) - 1);
			break;
		}
		case LVN_KEYDOWN:
		{
			const WORD key = reinterpret_cast<const NMLVKEYDOWN&>(message).wVKey;
			if (key == VK_LEFT && column > 0)
				selectCell(row, column - 1);
			if (key == VK_RIGHT && column + 1 < table().controllers.size())
				selectCell(row, column + 1);
			break;
		}
		case LVN_ENDLABELEDITW:
		{
			const LVITEMW& typed = reinterpret_cast<const NMLVDISPINFOW&>(message).item;
			if (typed.pszText)                          // null after Escape
			{
				newName = utf8(typed.pszText);
				PostMessageW(window, WM_COMMAND, MAKEWPARAM(NameTyped, typed.iItem), 0);     // a message box would disturb Windows here
			}
			return FALSE;
		}
		case NM_CUSTOMDRAW:
		{
			const auto& draw = reinterpret_cast<const NMLVCUSTOMDRAW&>(message);
			if (draw.nmcd.dwDrawStage == CDDS_PREPAINT)
				return CDRF_NOTIFYITEMDRAW;
			if (draw.nmcd.dwDrawStage != CDDS_ITEMPREPAINT)
				return CDRF_DODEFAULT;
			drawRow(draw);
			return CDRF_SKIPDEFAULT;
		}
		}
		break;
	}
	return 0;
}

void ButtonWindow::onDraw(const DRAWITEMSTRUCT& item)
{
	if (item.CtlID == SampleBox)
		drawSampleBox(item);
}

}

bool showButtonWindow(void* parent, Kit& kit)
{
	constexpr int width = 580, height = 334;
	ButtonWindow window(kit);
	if (!window.open(static_cast<HWND>(parent), L"Pixel Text: Buttons", width, height))
		return false;
	kit = std::move(window.kit);
	return true;
}

}
