#!/usr/bin/env python3
"""The actions, conditions and expressions of Pixel Text (docs/spec.md, 4.4 to 4.6).

This is the one place where they are listed. Run it after a change:

    python3 extension/menus.py            writes DarkExt.json, MenuIds.hpp and the links in Extension.cpp
    python3 extension/menus.py --check    only checks that these files are up to date
    python3 extension/menus.py --release  freezes the numbers, when a version is published

The events in a Fusion project refer to actions, conditions and expressions by number. released_ids.json therefore
keeps the numbers of a published version, and new entries get the next ones, wherever they stand in the menu.
"""
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).parent
RELEASED = HERE / "released_ids.json"

# Fusion has shown very long texts as blank
LONGEST_PROMPT = 70
LONGEST_EVENT_TEXT = 90

SEPARATOR = "---"


def menu(name, *entries):
	return {"menu": name, "entries": entries}


def entry(function, label, title, *parameters, **more):
	return {"function": function, "label": label, "title": title, "parameters": parameters, **more}


def text(prompt): return ["Text", prompt]
def integer(prompt): return ["Integer", prompt]
def decimal(prompt): return ["Float", prompt]
def color(prompt): return ["Color", prompt]
def game_object(prompt): return ["Object", prompt]


AREA = text("Text area name (empty = the first one)")
ANY_AREA = text("Text area name (empty = any text area)")
X, Y = integer("X position"), integer("Y position")

# The submenus have the names and the order of the groups in the Text areas window. The last one is for the Buttons window

ACTIONS = [
	SEPARATOR,
	menu("Text areas",
		entry("CreateTextArea", "Create text area", "Create text area %0 like %1 at (%2, %3)",
			text("Name of the new text area"),
			text("Text area to copy size and look from (empty = the first one)"), X, Y),
		entry("DeleteTextArea", "Delete text area", "Delete text area %0", AREA),
		SEPARATOR,
		entry("ShowTextArea", "Show text area", "Show text area %0", AREA),
		entry("HideTextArea", "Hide text area", "Hide text area %0", AREA)),
	menu("Text",
		entry("SetText", "Set text", "Set text of %0 to %1",
			AREA, text("Text to show (tags allowed)"))),
	menu("Typing and pages",
		entry("ContinueText", "Continue (finish typing or next page)", "Continue text in %0", AREA),
		entry("PauseTyping", "Pause typing", "Pause typing in %0", AREA),
		entry("ResumeTyping", "Resume typing", "Resume typing in %0", AREA),
		SEPARATOR,
		entry("SetTypingSpeed", "Set typing speed",
			"Set typing speed of %0 to %1 frames per letter (0 = all at once)",
			AREA, decimal("Frames per letter (0 = all at once, 0.5 = two letters per frame)")),
		entry("SetPageScroll", "Set page scroll", "Set page scroll of %0 to %1 frames (0 = no scroll)",
			AREA, integer("Frames the scroll takes (0 = the new page appears at once)")),
		entry("SetWaitingSymbol", "Set waiting symbol", "Set waiting symbol of %0 to %1",
			AREA, text("Symbol shown while waiting for Continue (empty = none)")),
		entry("SetWaitingSymbolPosition", "Set waiting symbol position",
			"Set waiting symbol position of %0 to %1, offset (%2, %3)",
			AREA, integer("0 = bottom left, 1 = bottom center, 2 = bottom right, 3 = after text"),
			integer("Offset X, in pixels"),
			integer("Offset Y, in pixels (negative = up)")),
		entry("SetEndPagesAtSentences", "End pages at sentences (on or off)",
			"End pages at sentences in %0: %1 (1 = on, 0 = off)",
			AREA, integer("End pages at sentences (1 = on, 0 = off)"))),
	menu("Position and size",
		entry("SetPosition", "Set position", "Set position of %0 to (%1, %2)", AREA, X, Y),
		entry("SetSize", "Set size", "Set size of %0 to %1 x %2",
			AREA, integer("Width in pixels (with auto size: the smallest width)"),
			integer("Height in pixels (with auto size: the smallest height)")),
		entry("SetAutoSize", "Set auto size", "Set auto size of %0 to %1 (0 = off, 1 = width, 2 = height)",
			AREA, integer("Auto size (0 = off, use pages, 1 = width, 2 = height)")),
		SEPARATOR,
		entry("AttachToObject", "Attach to object", "Attach %0 to %1, offset (%2, %3)",
			AREA, game_object("Object to follow"),
			integer("Offset X from the object, in pixels"),
			integer("Offset Y from the object, in pixels (negative = above)")),
		entry("DetachFromObject", "Detach from object", "Detach %0 from its object", AREA)),
	menu("Style",
		entry("SetFont", "Set font", "Set font of %0 to %1",
			AREA, text("Font in the object, or a .pixelfont file (empty = built-in)")),
		entry("SetRubyFont", "Set ruby font", "Set ruby font of %0 to %1",
			AREA, text("Font for the small text above kanji (empty = no ruby text)")),
		entry("SetTextSize", "Set text size", "Set text size of %0 to %1",
			AREA, decimal("Text size (1 = normal, 2 = double, decimals such as 1.5 work)")),
		entry("SetTextColor", "Set text color", "Set text color of %0 to %1",
			AREA, color("Text color")),
		SEPARATOR,
		entry("SetAlignment", "Set alignment",
			"Set alignment of %0 to %1 (0 = left, 1 = center, 2 = right)",
			AREA, integer("Alignment (0 = left, 1 = center, 2 = right)")),
		entry("SetVerticalAlignment", "Set vertical alignment",
			"Set vertical alignment of %0 to %1 (0 = top, 1 = middle, 2 = bottom)",
			AREA, integer("Vertical alignment (0 = top, 1 = middle, 2 = bottom)")),
		entry("SetLineSpacing", "Set line spacing", "Set line spacing of %0 to %1 px",
			AREA, integer("Extra pixels between lines (can be negative)")),
		entry("SetPadding", "Set padding", "Set padding of %0 to %1 px",
			AREA, integer("Pixels between the edge and the text, on all sides")),
		SEPARATOR,
		entry("SetOutline", "Set outline", "Set outline of %0 to %1 (1 = on, 0 = off), color %2",
			AREA, integer("Outline (1 = on, 0 = off)"), color("Outline color")),
		entry("SetShadow", "Set shadow", "Set shadow of %0 to color %1, offset (%2, %3)",
			AREA, color("Shadow color"),
			integer("Offset to the right (both offsets 0 = no shadow)"),
			integer("Offset down (both offsets 0 = no shadow)"))),
	menu("Buttons",
		entry("SetController", "Set controller", "Set controller to %0",
			text("Controller, by its name in the Buttons window, such as xbox")),
		entry("SetButton", "Set button", "Set button %0 on controller %1 to picture %2",
			text("Button, by what it is used for, such as jump"),
			text("Controller (empty = the one that is shown)"),
			text("Picture of that controller, by its name, such as space")),
		entry("ResetButtons", "Reset buttons", "Reset all buttons to the pictures from the Buttons window")),
	SEPARATOR,
]

CONDITIONS = [
	SEPARATOR,
	menu("Text areas",
		entry("IsShown", "Text area is shown", "%o : Text area %0 is shown", AREA)),
	menu("Typing and pages",
		entry("OnTypingStarted", "On typing started", "%o : On typing started in %0", ANY_AREA, event=True),
		entry("OnLetterTyped", "On letter typed", "%o : On letter typed in %0", ANY_AREA, event=True),
		entry("OnCallTagReached", "On [call] tag reached", "%o : On [call] tag %1 reached in %0",
			ANY_AREA, text("Name in the tag, such as door in [call=door] (empty = any)"), event=True),
		entry("OnWaitingForContinue", "On waiting for Continue", "%o : On %0 waiting for Continue", ANY_AREA, event=True),
		entry("OnDialogEnded", "On dialog ended", "%o : On dialog ended in %0", ANY_AREA, event=True),
		SEPARATOR,
		entry("IsTyping", "Text is being typed", "%o : Text in %0 is being typed", AREA),
		entry("IsWaitingForContinue", "Text is waiting for Continue", "%o : Text in %0 is waiting for Continue", AREA),
		entry("IsOnLastPage", "Text area is on the last page", "%o : Text area %0 is on the last page", AREA)),
	menu("Position and size",
		entry("IsMouseOver", "Mouse pointer is over text area", "%o : Mouse pointer is over text area %0", AREA),
		entry("ObjectOverlaps", "Object overlaps text area", "%o : %0 overlaps text area %1",
			game_object("Object"), AREA)),
	SEPARATOR,
]

# The name of an expression has the words of its menu entry, in the same order: NumberOfLines for "Number of lines on this page"
EXPRESSIONS = [
	SEPARATOR,
	menu("Text areas",
		entry("TextAreaOfEvent", "Text area of this event", "TextAreaOfEvent$(", returns="Text")),
	menu("Text",
		entry("TextWidth", "Text width", "TextWidth(", AREA, returns="Integer"),
		entry("TextHeight", "Text height", "TextHeight(", AREA, returns="Integer"),
		SEPARATOR,
		entry("NumberOfLines", "Number of lines on this page", "NumberOfLines(", AREA, returns="Integer"),
		entry("LineY", "Line Y position", "LineY(",
			AREA, integer("Line on the current page (1 = first)"), returns="Integer"),
		SEPARATOR,
		entry("IgnoreTags", "Ignore tags in text", "IgnoreTags$(",
			text("Text in which [ ] are normal letters, such as a player's name"), returns="Text")),
	menu("Typing and pages",
		entry("NumberOfLettersShown", "Number of letters shown so far", "NumberOfLettersShown(", AREA, returns="Integer"),
		entry("LastTypedLetter", "Last typed letter", "LastTypedLetter$(", AREA, returns="Text"),
		SEPARATOR,
		entry("CurrentPage", "Current page", "CurrentPage(", AREA, returns="Integer"),
		entry("NumberOfPages", "Number of pages", "NumberOfPages(", AREA, returns="Integer"),
		SEPARATOR,
		entry("NameInCallTag", "Name in the [call] tag", "NameInCallTag$(", returns="Text")),
	menu("Position and size",
		entry("TextAreaX", "Text area X position", "TextAreaX(", AREA, returns="Integer"),
		entry("TextAreaY", "Text area Y position", "TextAreaY(", AREA, returns="Integer"),
		entry("TextAreaWidth", "Text area width", "TextAreaWidth(", AREA, returns="Integer"),
		entry("TextAreaHeight", "Text area height", "TextAreaHeight(", AREA, returns="Integer")),
	SEPARATOR,
]

# Each change of this list needs a higher Extension::Version, or the objects in older projects break (docs/building.md). The code
# knows the properties by their titles: Editor.cpp opens the window for a button, and Extension.cpp reads the check box.
PROPERTIES = [
	{
		"Title": "Text areas",
		"Type": "Edit button",
		"Info": "Opens the window where you add text areas and choose how their text looks",
		"DefaultState": "Edit text areas",
	},
	{
		"Title": "Buttons",
		"Type": "Edit button",
		"Info": "Opens the window where you choose which picture shows each button on each controller",
		"DefaultState": "Edit buttons",
	},
	{
		"Title": "Import/Export",
		"Type": "Edit button",
		"Info": "Opens the window that takes fonts, icons and buttons to another object, or gets them from a file",
		"DefaultState": "Import or export",
	},
	{
		"Title": "Send errors to output window",
		"Type": "Checkbox",
		"Info": "Writes what goes wrong, with the number of the event, to the output window of Fusion's debugger",
		"DefaultState": True,
	},
]


def all_entries(entries):
	for item in entries:
		if item != SEPARATOR:
			yield from all_entries(item["entries"]) if "menu" in item else [item]


def numbered(kind, menus):
	"""The entries in the order of their numbers"""
	entries = {item["function"]: item for item in all_entries(menus)}
	released = json.loads(RELEASED.read_text())[kind] if RELEASED.exists() else []
	missing = [function for function in released if function not in entries]
	if missing:
		sys.exit(f"{kind}: {', '.join(missing)} was published and must stay")
	return [entries[function] for function in released + [f for f in entries if f not in released]]


NUMBERED = {kind: numbered(kind, menus)
	for kind, menus in (("Actions", ACTIONS), ("Conditions", CONDITIONS), ("Expressions", EXPRESSIONS))}


def check_lengths():
	for item in (item for entries in NUMBERED.values() for item in entries):
		if len(item["title"]) >= LONGEST_EVENT_TEXT:
			sys.exit(f"This event text is too long: {item['title']}")
		for _, prompt in item["parameters"]:
			if len(prompt) >= LONGEST_PROMPT:
				sys.exit(f"This prompt is too long: {prompt}")


def check_expression_names():
	for item in NUMBERED["Expressions"]:
		words = re.findall("[A-Z][a-z]*", item["function"])
		if not re.search(r"\b.*\b".join(words), item["label"], re.IGNORECASE):
			sys.exit(f"The name {item['function']} does not have the words of its menu entry: {item['label']}")
		if not re.fullmatch(re.escape(item["function"]) + (r"\$\(" if item["returns"] == "Text" else r"\("), item["title"]):
			sys.exit(f"The expression {item['function']} is shown with another name: {item['title']}")


def check_functions():
	"""The functions in Extension.hpp must take and return what the menus say: the SDK passes the values without a check"""
	types = {"Text": "const TCHAR*", "Integer": "int", "Float": "float", "Color": "int"}
	header = (HERE / "Extension.hpp").read_text()
	for kind, entries in NUMBERED.items():
		# An action runs for one object after the other. A condition gets the number of the whole object type.
		types["Object"] = "int" if kind == "Conditions" else "RunObject*"
		for item in entries:
			result = {"Actions": "void", "Conditions": "bool"}.get(kind) or types[item["returns"]]
			parameters = ", ".join(re.escape(types[type]) + r" \w+" for type, _ in item["parameters"])
			if not re.search(rf"\t{re.escape(result)} {item['function']}\({parameters}\);", header):
				sys.exit(f"Extension.hpp does not declare {item['function']} as the menus describe it")


def dark_ext():
	"""The description of the extension that the DarkEdif SDK reads"""
	def fusion_menu(kind, entries):
		return [item if item == SEPARATOR
			else [item["menu"], *fusion_menu(kind, item["entries"])] if "menu" in item
			else [NUMBERED[kind].index(item), item["label"]] for item in entries]

	def description(item):
		result = {"Title": item["title"]}
		if "returns" in item:
			result["Returns"] = item["returns"]
		if item["parameters"]:
			result["Parameters"] = list(item["parameters"])
		return result

	language = {
		"About": {
			"Name": "Pixel Text",
			"Author": "Pixel Text",
			"Comment": "Shows sharp pixel font text with typing, pages, colors and moving letters",
			"Copyright": "See https://github.com/willy313/PixelText",
			"Help": "",
			"URL": "https://github.com/willy313/PixelText",
		},
		"ActionMenu": fusion_menu("Actions", ACTIONS),
		"ConditionMenu": fusion_menu("Conditions", CONDITIONS),
		"ExpressionMenu": fusion_menu("Expressions", EXPRESSIONS),
		"Actions": [description(item) for item in NUMBERED["Actions"]],
		"Conditions": [{**description(item), "Triggered": item.get("event", False)} for item in NUMBERED["Conditions"]],
		"Expressions": [description(item) for item in NUMBERED["Expressions"]],
		"Properties": PROPERTIES,
	}
	return json.dumps({"Identifier": "PXTX", "Dependencies": [""], "UK English": language}, indent="\t") + "\n"


def menu_ids():
	events = [f"constexpr int {item['function']} = {number};"
		for number, item in enumerate(NUMBERED["Conditions"]) if item.get("event")]
	return "\n".join([
		"// Written by menus.py. The numbers of the \"On ...\" conditions, which the extension triggers itself.",
		"#pragma once", "", "namespace condition", "{", *events, "}", ""])


def linked_source():
	"""Extension.cpp with a link from every number to its function. The SDK's build tool looks for them in that file."""
	links = [f"\tLink{kind[:-1]}({number}, {item['function']});"
		for kind, entries in NUMBERED.items() for number, item in enumerate(entries)]
	source = (HERE / "Extension.cpp").read_text()
	start, end = "\t// Written by menus.py\n", "\t// End of the links\n"
	return re.sub(re.escape(start) + ".*?" + re.escape(end), lambda _: start + "\n".join(links) + "\n" + end, source, flags=re.S)


def main():
	check_lengths()
	check_expression_names()
	check_functions()
	files = {"DarkExt.json": dark_ext(), "MenuIds.hpp": menu_ids(), "Extension.cpp": linked_source()}
	if "--release" in sys.argv:
		files["released_ids.json"] = json.dumps(
			{kind: [item["function"] for item in entries] for kind, entries in NUMBERED.items()}, indent="\t") + "\n"
	for name, content in files.items():
		path = HERE / name
		if "--check" not in sys.argv:
			path.write_text(content)
		elif not path.exists() or path.read_text() != content:
			sys.exit(f"{name} is not up to date: run python3 extension/menus.py")
	print(", ".join(f"{len(entries)} {kind.lower()}" for kind, entries in NUMBERED.items()))


if __name__ == "__main__":
	main()
