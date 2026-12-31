// The Import/Export window for Windows: fonts, icons and buttons in one file, to use them in another object or game.
#include "Files.hpp"
#include "../EditorWindows.hpp"
#include "../KitEditing.hpp"
#include "core/saved_data.h"

namespace pixeltext
{

namespace
{

constexpr wchar_t kitFiles[] = L"Pixel Text kits (*.pixelkit)\0*.pixelkit\0";

enum Id : int { InObject = 100, Export, Choose, FileName, InFile, Message, Import };

class KitWindow : public Window
{
public:
	explicit KitWindow(Kit& kit) : kit(kit) {}
	bool imported = false;

private:
	void makeControls() override;
	void onCommand(int id, int code) override;
	static void fillTable(HWND table, const std::vector<KitSummary>& columns);
	void showKit();
	void showFile();
	void exportKit();
	void chooseFile();
	void importFile();

	Kit& kit;
	std::unique_ptr<Kit> file;      // the chosen one, until it is imported
};

void KitWindow::makeControls()
{
	constexpr DWORD table = LVS_REPORT | LVS_NOSORTHEADER;
	make(0, L"BUTTON", "Export", BS_GROUPBOX, { 8, 4, 320, 90 });
	make(0, L"STATIC", "Saves everything below in one file. The text areas are not part of it.", 0, { 14, 16, 308, 9 });
	makeTable(InObject, table, { 14, 28, 308, 44 }, { { "", 56 }, { "In this object", 246 } });
	make(Export, L"BUTTON", "&Export...", pushButton, { 14, 75, 56, buttonHeight });

	make(0, L"BUTTON", "Import", BS_GROUPBOX, { 8, 98, 320, 107 });
	make(Choose, L"BUTTON", "&Choose file...", pushButton, { 14, 110, 56, buttonHeight });
	make(FileName, L"EDIT", "", ES_READONLY | ES_AUTOHSCROLL, { 74, 111, 248, controlHeight });
	makeTable(InFile, table, { 14, 128, 308, 44 }, { { "", 56 }, { "In the file", 106 }, { "What will happen", 140 } });
	make(Message, L"STATIC", "", SS_NOPREFIX, { 14, 175, 308, 9 });
	make(Import, L"BUTTON", "&Import", pushButton, { 14, 187, 56, buttonHeight });

	make(IDCANCEL, L"BUTTON", "Close", pushButton, { 276, 210, 52, buttonHeight });
	showKit();
	showFile();
	SetFocus(control(Choose));
}

// A row for each kind of thing; the columns after its name come from the summaries
void KitWindow::fillTable(HWND table, const std::vector<KitSummary>& columns)
{
	ListView_DeleteAllItems(table);
	const char* const kinds[] = { "Fonts", "Icons", "Buttons" };
	std::string KitSummary::* const texts[] = { &KitSummary::fonts, &KitSummary::icons, &KitSummary::buttons };
	for (int row = 0; row < 3; ++row)
	{
		setCell(table, row, 0, kinds[row]);
		for (std::size_t i = 0; i < columns.size(); ++i)
			setCell(table, row, static_cast<int>(i) + 1, columns[i].*texts[row]);
	}
}

void KitWindow::showKit()
{
	fillTable(control(InObject), { contents(kit) });
	EnableWindow(control(Export), !isEmpty(kit));
}

void KitWindow::showFile()
{
	fillTable(control(InFile), file ? std::vector<KitSummary>{ contents(*file), changesFrom(*file, kit) } : std::vector<KitSummary>{});
	writeText(control(Message), file ? "Everything else in this object stays as it is." : "");
	EnableWindow(control(Import), file != nullptr);
}

void KitWindow::exportKit()
{
	const Path path = chooseFileToSave(window, kitFiles, L"pixelkit");
	if (!path.empty() && !writeFile(path, saveKit(kit)))
		showProblem("The file could not be saved. Is there room for it, and may you write in this folder?");
}

void KitWindow::chooseFile()
{
	const std::vector<Path> chosen = chooseFiles(window, kitFiles, false);
	if (chosen.empty())
		return;
	std::string error;
	file = readKit(readFile(chosen.front()), error);
	writeText(control(FileName), utf8(chosen.front().filename().wstring()));
	showFile();
	if (!file)
		showProblem(error);
}

void KitWindow::importFile()
{
	kit.add(*file);
	file.reset();
	imported = true;
	showKit();
	showFile();
	writeText(control(FileName), "");
	writeText(control(Message), "The file was imported.");
	SetFocus(control(IDCANCEL));
}

void KitWindow::onCommand(int id, int)
{
	switch (id)
	{
	case Export:
		exportKit();
		break;
	case Choose:
		chooseFile();
		break;
	case Import:
		importFile();
		break;
	case IDCANCEL:
		close(IDCANCEL);
		break;
	}
}

}

bool showKitWindow(void* parent, Kit& kit)
{
	constexpr int width = 336, height = 230;
	KitWindow window(kit);
	window.open(static_cast<HWND>(parent), L"Pixel Text: Import/Export", width, height);
	return window.imported;
}

}
