// The page: three steps with one question each, and a table with everything for when something is mixed up.
"use strict";
{
const $ = id => document.getElementById(id);
const escape = text => String(text).replace(/[&<>"']/g, sign => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[sign]));
const stored = (key, value) => { try { return value === undefined ? JSON.parse(localStorage.getItem(key)) : localStorage.setItem(key, JSON.stringify(value)); } catch { return null; } };

// What is saved and can be undone. rows, columns and cells: see suggest() and planStyles(). edited: the styles that the user
// changed by hand. wanted: the base of each chosen style, or null as long as the user has not chosen
let work = null;
let image = null;                   // the opened picture: { name, url }
let sheet = null, table = [], facts = {};
let chosen = "";                    // the picture that was clicked, as "row,column"
let styles = [];
let step = "sheet", stepBefore = "buttons";
let editing = "";                   // the base of the style that the user edits
let picking = null;                 // while the user picks pictures from the sheet: { places, index }, index is that of a button that changes
let learned = stored("button-signs") || oldNames();      // what the user said that letters and signs are
const steps = [];

const isIcons = () => work.pad === "icons";
const word = (count = 1) => (isIcons() ? "icon" : "button") + (count === 1 ? "" : "s");

// Every button has a sign, what is printed on it such as "a", and a name, such as "a" or "bottom". See names.js
const thingsOf = ({ rows, cells }) => [...rows, ...Object.values(cells)].filter(Boolean);
const hasLitDpad = () => thingsOf(work).some(({ sign }) => /^dpad (all|top|bottom|left|right)$/.test(sign));

function nameAll() {
	const isLit = hasLitDpad(), changes = new Map();
	for (const thing of thingsOf(work)) {
		if (!thing.sign) continue;
		const name = nameFor(thing.sign, work.naming, work.pad, isLit);
		changes.set(thing.name, name);
		thing.name = name;
	}
	for (const style of work.edited) for (const picture of style.pictures) picture.name = changes.get(picture.name) || picture.name;
}

// An earlier version of this page had other standard names, by the place of a button
const namingFrom = value => value === "place" || value === "standard" ? "standard" : "printed";

// An earlier version of this page only kept names. Those of places are no signs.
function oldNames() {
	return Object.fromEntries(Object.entries(stored("button-names") || {}).filter(([, name]) => !/^(top|bottom|left|right)$|_/.test(name)));
}

// ---- Opening ----

async function open(url, name, saved) {
	const picture = new Image();
	picture.src = url;
	try { await picture.decode(); } catch { $("about").textContent = "This file can't be read as a picture."; return; }
	const canvas = Object.assign(document.createElement("canvas"), { width: picture.width, height: picture.height });
	const context = canvas.getContext("2d");
	context.drawImage(picture, 0, 0);
	image = { name, example: name === "Example sheet", url: canvas.toDataURL(), pixels: context.getImageData(0, 0, canvas.width, canvas.height) };
	steps.length = 0;
	chosen = "";
	work = saved || { inside: true, animations: true, time: .4, trim: true, controller: "", naming: namingFrom(stored("button-naming")), pad: "", wanted: null, edited: [], joined: {} };
	readSheet();
	if (!saved) {
		if (/^#(0{6}|f{6})$/.test(facts.background)) { work.inside = false; readSheet(); }      // buttons are often black or white too
		work.grid = findGrid(sheet);
		work.turned = isTurned(sheet, work.grid);
		suggestAll(true);
	} else nameAll();
	render();
	save();
}

function readSheet() {
	const { width, height, data } = image.pixels;
	const result = clean({ width, height, pixels: new Uint32Array(data.slice().buffer) }, work.inside);
	sheet = result.sheet;
	facts = { ...result, width, height };
	document.documentElement.style.setProperty("--sheet", `url(${toCanvas(sheet).toDataURL()})`);
}

// findPad: find out which controller it is. Otherwise it stays as it is.
function suggestAll(findPad) {
	table = slice(sheet, work.grid, work.turned, work.joined);
	Object.assign(work, suggest(table, learned, findPad ? "" : work.pad), { wanted: null, edited: [] });
	for (const thing of thingsOf(work)) thing.sign = thing.name;
	nameAll();
}

function toCanvas({ width, height, pixels }) {
	const canvas = Object.assign(document.createElement("canvas"), { width, height });
	canvas.getContext("2d").putImageData(new ImageData(new Uint8ClampedArray(pixels.slice().buffer), width, height), 0, 0);
	return canvas;
}

const openFile = file => {
	if (!file) return;
	const reader = new FileReader();
	step = "sheet";
	reader.onload = () => open(reader.result, file.name);
	reader.readAsDataURL(file);
};

// ---- Changes ----

const save = () => stored("button-sheet", { name: image.name, url: image.url, step, work });

function change(edit) {
	steps.push(JSON.stringify([work, learned]));
	if (steps.length > 200) steps.shift();
	edit();
	save();
	setTimeout(render);               // after the focus has moved on
}

function undo() {
	if (!steps.length) return;
	[work, learned] = JSON.parse(steps.pop());
	stored("button-signs", learned);
	readSheet();
	save();
	render();
}

// A name goes to all pictures with the same letter or sign that the user has not named, and is remembered for other sheets
function rename(thing, name) {
	if (!name.trim()) return;                                      // it keeps the old one; Leave out is for buttons that must go
	thing.name = name.trim();
	thing.sign = isIcons() ? "" : signFor(thing.name, work.naming, work.pad, hasLitDpad());
	thing.sure = thing.byHand = true;
	if (!thing.key || thing.key.startsWith("whole ")) return;
	learned[thing.key] = thing.sign;
	stored("button-signs", learned);
	for (const other of thingsOf(work))
		if (other.key === thing.key && !other.byHand) Object.assign(other, { name: thing.name, sign: thing.sign, sure: true });
}

function readOne(picture) {
	const { key, name, sure } = nameButton(picture, learned, work.pad);
	return isIcons() ? { key, name, sure } : { key, name: nameFor(name, work.naming, work.pad, hasLitDpad()), sign: name, sure };
}

function setKind(row, r, kind) {
	row.skip = kind === "skip";
	row.frame = kind === "frame";
	row.byHand = true;
	if (kind !== "one" && kind !== "many" || kind === row.kind) return;
	row.kind = kind;
	table[r].forEach((picture, c) => {
		if (!picture) return;
		if (kind === "many") work.cells[r + "," + c] = readOne(picture);
		else delete work.cells[r + "," + c];
	});
	if (kind === "one") Object.assign(row, readOne(table[r].find(Boolean)));
}

const cellOf = place => work.cells[place] ||= {};

// What a field in the table changes, by its data-set: "row 3 name", "column 2 kind", "cell 3,2"
function setField(field) {
	const [what, place, part] = field.dataset.set.split(" "), value = field.value;
	const row = work.rows[place], column = work.columns[place];
	if (what === "cell") rename(cellOf(place), value);
	else if (what === "row" && part === "name") rename(row, value);
	else if (what === "row" && part === "kind") setKind(row, +place, value);
	else if (part === "kind") Object.assign(column, { skip: value === "skip", frame: value === "frame", byHand: true });
	else (row && what === "row" ? row : column).version = value.trim();
}

// ---- Drawing ----

// frames: pictures of the table. More than one are played.
function cut(frames, zoom) {
	const [first] = frames, at = frames.map(({ x, y }) => `${-x * zoom}px ${-y * zoom}px`);
	return `<span class="cut" style="width:${first.width * zoom}px;height:${first.height * zoom}px;background-size:${sheet.width * zoom}px ${sheet.height * zoom}px;background-position:${at[0]}"`
		+ (frames.length > 1 ? ` data-frames="${at.join("|")}"` : "") + "></span>";
}
const zoomTo = (size, largest) => Math.max(1, Math.min(largest, Math.floor(size / Math.max(work.grid.width, work.grid.height))));
const options = (list, chosen) => Object.entries(list).map(([value, text]) => `<option value="${value}"${value === chosen ? " selected" : ""}>${text}</option>`).join("");
const kindOf = thing => thing.skip ? "skip" : thing.frame && work.animations ? "frame" : thing.kind || "version";

const button = (text, what, more = "") => `<button type="button" ${what} ${more}>${text}</button>`;

function render() {
	document.body.classList.toggle("icons", isIcons());
	table = slice(sheet, work.grid, work.turned, work.joined);
	styles = planStyles(table, work, work.animations);
	if (step === "edit" && !styles.some(style => style.base === editing)) step = "styles";
	for (const section of document.querySelectorAll("main > section")) section.hidden = section.id !== step;
	for (const tab of document.querySelectorAll("nav button")) tab.toggleAttribute("aria-current", tab.dataset.go === (step === "edit" ? "styles" : step));
	const focused = document.activeElement?.id;
	({ sheet: renderSheet, buttons: renderButtons, styles: renderStyles, edit: renderEdit, everything: renderTable })[step]();
	if (focused && document.activeElement === document.body) $(focused)?.focus({ preventScroll: true });
	const unsure = listButtons().filter(needsLook).length;
	$("toCheck").textContent = unsure && !isIcons() ? unsure + " to check" : "";
	$("undo").disabled = !steps.length;
	$("another").hidden = step === "sheet";
	for (const id of ["animations", "trim", "turned", "inside"]) $(id).checked = work[id];
	startPlaying();
}

function go(where) {
	if (where === "everything") stepBefore = step;
	step = where;
	chosen = "";
	save();
	render();
	scrollTo(0, 0);
}

// ---- Step 1: the sheet ----

function renderSheet() {
	const { grid } = work, zoom = Math.max(1, Math.min(4, Math.floor(820 / sheet.width))), count = table.flat().filter(Boolean).length;
	$("about").textContent = `I found ${count} pictures.` + (facts.enlarged > 1 ? ` The sheet was enlarged ${facts.enlarged} times, so I made it as small as it was drawn.` : "")
		+ (facts.background ? " I removed the background color." : "");
	$("openText").textContent = image.example ? "This is an example. Open your own sheet" : "Open another sheet";
	const px = value => value * zoom + "px";
	$("whole").style.cssText = `width:${px(sheet.width)};height:${px(sheet.height)};background-size:100% 100%;--x:${px(grid.x)};--y:${px(grid.y)};--w:${px(grid.width)};--h:${px(grid.height)}`;
	for (const part of ["width", "height", "x", "y"]) $("grid-" + part).value = grid[part];
	$("insideLabel").hidden = !facts.background;
	$("pad").innerHTML = options({ ...Object.fromEntries(Object.entries(pads).map(([pad, { title }]) => [pad, title])), mixed: "Several controllers", other: "Another controller", icons: "Icons" }, work.pad);
	const examples = [...(pads[work.pad] || pads.xbox).examples, "left"];
	$("printedNames").textContent = examples.join(", ");
	$("standardNames").textContent = pads[work.pad] ? examples.map(sign => nameFor(sign, "standard", work.pad, false)).join(", ") : "Choose the type first, because the place of A is not the same on all.";
	for (const choice of document.querySelectorAll("[name=naming]")) choice.checked = choice.value === work.naming;
}

// ---- Step 2: the names ----

// The buttons: { name, sure, skip, things, picture }. things are the rows and cells with that name. Without a name, each is alone.
function listButtons() {
	const buttons = new Map();
	const add = (thing, name, place) => {
		const key = (thing.skip ? "out " : "") + (name ? name.toLowerCase() : "? " + place);
		if (!buttons.has(key)) buttons.set(key, { name, sure: false, skip: thing.skip, things: [], place });
		const button = buttons.get(key);
		button.sure ||= thing.sure;
		button.things.push(thing);
	};
	work.rows.forEach((row, r) => {
		if (!row || row.frame && !row.skip) return;
		table[r].forEach((picture, c) => {
			const cell = picture && work.cells[r + "," + c];
			if (cell && !row.skip && (row.kind === "many" || cell.name)) add(cell, cell.name || "", r + "," + c);
		});
		if (row.kind === "one") add(row, row.name, r + "," + table[r].findIndex(Boolean));
	});
	return [...buttons.values()];
}
const needsLook = button => !button.skip && (!button.name || !button.sure);

function noteFor(name, sign) {
	if (isIcons()) return "";
	if (work.naming === "printed") return descriptions[name.toLowerCase()] || "";
	if (name && !gamepadNames.includes(name) && !keyboardNames.includes(name)) return "Not one of the standard names";
	return sign && !sign.startsWith("dpad") && sign !== name && sign.replace(" ", "_") !== name ? "Printed: " + sign : "";
}

function renderButtons() {
	const buttons = listButtons(), open = $("cards").querySelector("details")?.open;
	$("names").innerHTML = (isIcons() ? [] : namesToChoose(work.naming, work.pad)).map(name => `<option value="${escape(name)}">${descriptions[name] || ""}</option>`).join("");
	const card = ({ name, skip, place, things: [{ sign }] }) => {
		const [r, c] = place.split(","), picture = table[r][c], id = place.replace(",", "-");
		return `<div class="card ${skip ? "out" : ""}"><div class="stage">${cut([picture], Math.max(1, Math.floor(Math.min(80 / picture.height, 130 / picture.width))))}</div><div>
			<input type="text" id="b${id}" data-button="${place}" list="names" class="${name ? "" : "look"}" value="${escape(name)}" placeholder="Name?" autocomplete="off" aria-label="Name of this ${word()}">
			<small>${escape(noteFor(name, sign))}</small>
			${button(skip ? "Put back" : "Leave out", `data-skip="${place}"`, 'class="link"')}</div></div>`;
	};
	const group = (title, list, more = "", kind = "") => list.length ? `<div class="group ${kind}"><div class="bar"><h3>${title}</h3>${more}</div><div class="cards">${list.map(card).join("")}</div></div>` : "";
	const look = buttons.filter(needsLook), out = buttons.filter(button => button.skip), known = buttons.filter(button => !button.skip && !needsLook(button));
	const guesses = look.filter(button => button.name).length;
	const active = buttons.filter(button => !button.skip);
	$("cards").innerHTML = (isIcons() ? group(`${active.length} icons`, active) : group("Please check these", look, guesses ? button(guesses > 1 ? "All these names are right" : "This name is right", 'id="allSure"') : "", "unsure")
		+ group(look.length ? "These I could read" : "All buttons have a name", known))
		+ (out.length ? `<details ${open ? "open" : ""}><summary>Left out (${out.length})</summary><div class="cards">${out.map(card).join("")}</div></details>` : "");
	const unnamed = look.length - guesses;
	$("unnamed").textContent = unnamed ? `${unnamed} without a name will be left out.` : "";
}

const buttonAt = place => listButtons().find(button => button.place === place);

// ---- Step 3: the styles ----

const wantedStyles = () => work.wanted ? styles.filter(style => work.wanted.includes(style.base)) : styles.slice(0, 1);
const folderOf = (style, all) => {
	const folder = work.controller || (isIcons() ? "icons" : "");
	return fileName([folder, all.length > 1 || !folder ? style.name : ""].filter(Boolean).join(" "));
};

const inSections = items => isIcons() ? [{ title: "Icons", items }] : sortInSections(items, work.naming, work.pad, hasLitDpad());
const titleOf = style => style.name[0].toUpperCase() + style.name.slice(1);

function renderStyles() {
	const wanted = wantedStyles(), names = new Set(styles.flatMap(style => style.pictures.map(picture => picture.name)));
	const most = styles[0]?.pictures.length || 0, open = $("styleCards").querySelector("details")?.open, zoom = zoomTo(36, 4);
	const size = Math.max(work.grid.width, work.grid.height) * zoom;
	const card = (style, showMissing) => {                         // a button that only other styles have leaves an empty place
		const missing = inSections([...names].filter(name => !style.pictures.some(picture => picture.name === name)).map(name => ({ name }))).flatMap(({ items }) => items.map(({ name }) => name));
		const all = [...style.pictures, ...showMissing ? missing.map(name => ({ name })) : []];
		return `<label class="style"><span class="check"><input type="checkbox" id="s-${escape(style.base)}" data-style="${escape(style.base)}" ${wanted.includes(style) ? "checked" : ""}>${escape(titleOf(style))}${wanted.includes(style) ? button("Edit", `data-edit="${escape(style.base)}"`, `aria-label="Edit ${escape(style.name)}"`) : ""}</span>
			<span class="stage">${inSections(all).map(({ title, items }) => `<span class="section" title="${title}">${items.map(({ name, frames }) => frames ? `<span title="${escape(name)}">${cut(frames.map(pictureAt), zoom)}</span>` : `<span class="missing" style="width:${size}px;height:${size}px" title="Missing: ${escape(name)}"></span>`).join("")}</span>`).join("")}</span>
			<small title="${missing.length ? "Missing: " + missing.map(escape).join(", ") : ""}">${missing.length ? `${style.pictures.length} of ${names.size} ${word(2)}${missing.length < 4 ? ". Missing: " + missing.map(escape).join(", ") : ""}` : `All ${names.size} ${word(names.size)}`}</small></label>`;
	};
	const large = styles.filter(style => style.pictures.length >= most / 2), small = styles.filter(style => !large.includes(style));
	const openSmall = open || small.some(style => wanted.includes(style));
	$("styleCards").innerHTML = `<div class="styles">${large.map(style => card(style, true)).join("")}</div>`
		+ (small.length ? `<details ${openSmall ? "open" : ""}><summary>Styles with only a few ${word(2)} (${small.length})</summary><div class="styles">${small.map(style => card(style, false)).join("")}</div></details>` : "");
	const animated = planStyles(table, { ...work, edited: [] }, true).flatMap(style => style.pictures).find(picture => picture.frames.length > 1);
	$("animationsLabel").hidden = !animated;
	if (animated) {
		const frames = animated.frames.map(frame => table[frame.row][frame.column]);
		$("animated").innerHTML = `<span class="stage" style="padding:6px;margin:0 4px">${work.animations ? cut(frames, 2) : frames.map(frame => cut([frame], 2)).join(" ")}</span> `
			+ (work.animations ? "Pictures that belong together play one after the other." : "Off: these pictures are now different styles.");
	}
	$("time").value = work.time;
	$("controller").value = work.controller;
	$("download").disabled = !wanted.length;
	$("result").textContent = wanted.length ? `${wanted.length} ${wanted.length > 1 ? "folders" : "folder"}: ${wanted.slice(0, 3).map(style => folderOf(style, wanted)).join(", ")}${wanted.length > 3 ? " ..." : ""}` : "Choose at least one style.";
}

// ---- Editing a style ----

const editedStyle = () => styles.find(style => style.base === editing);
const pictureAt = ({ row, column }) => table[row][column];

// The first change makes a copy of the style, and that is what the user edits
function editStyle(edit) {
	change(() => {
		let style = work.edited.find(style => style.base === editing);
		if (!style) {
			work.wanted = wantedStyles().map(style => style.base);
			work.edited.push(style = structuredClone(editedStyle()));
		}
		edit(style);
	});
}

// Each file in a folder needs a name of its own: "a", "a 2" ...
const freeName = (name, others) => numbered(fileName(name) || word(), new Set(others.map(other => other.name.toLowerCase())));
const renamePicture = (style, picture, name) => { if (fileName(name)) picture.name = freeName(name, style.pictures.filter(other => other !== picture)); };

function renderEdit() {
	const style = editedStyle();
	$("editAbout").textContent = `${titleOf(style)} has ${style.pictures.length} ${word(style.pictures.length)}. What you change here only changes this style.`;
	$("styleName").value = style.name;
	$("resetStyle").hidden = !work.edited.includes(style);
	$("editCards").innerHTML = button(`<b>+</b> Add ${word(2)}`, 'id="addButtons"', 'class="add"') + inSections(style.pictures).map(({ title, items }) => `<h3>${title}</h3>` + items.map(picture => {
		const { name, frames } = picture, i = style.pictures.indexOf(picture);
		const pictures = frames.map(pictureAt), [first] = pictures;
		return `<div class="card"><div class="stage">${cut(pictures, Math.max(1, Math.floor(Math.min(80 / first.height, 130 / first.width))))}</div><div>
			<input type="text" id="e${i}" data-index="${i}" list="names" value="${escape(name)}" autocomplete="off" aria-label="Name of this ${word()}">
			<small>${frames.length > 1 ? `Animation of ${frames.length} pictures` : "One picture"}</small>
			<div class="links">${button(frames.length > 1 ? "Change" : "Change or animate", `data-change="${i}"`, 'class="link"')}
			${frames.length > 1 ? button("Don't animate", `data-still="${i}"`, 'class="link"') : ""}
			${button("Remove", `data-remove="${i}"`, 'class="link"')}</div></div></div>`;
	}).join("")).join("");
}

// The whole sheet, to pick one or more pictures. The order of the clicks is the order in the animation.
function openPicker(index = -1) {
	const picture = editedStyle().pictures[index], used = new Set(editedStyle().pictures.flatMap(({ frames }) => frames.map(({ row, column }) => row + "," + column)));
	picking = { index, places: picture ? picture.frames.map(({ row, column }) => row + "," + column) : [] };
	$("pickerTitle").textContent = picture ? `Pictures of "${picture.name}"` : `Add ${word(2)}`;
	$("pickerHelp").textContent = "Click the pictures you want, anywhere in the sheet. For an animation, click them in the order in which they play."
		+ (picture ? "" : " Faded pictures are already in this style.");
	const zoom = Math.max(2, Math.min(4, Math.floor(900 / sheet.width)));
	$("pickerSheet").style.cssText = `width:${sheet.width * zoom}px;height:${sheet.height * zoom}px`;
	$("pickerSheet").innerHTML = table.flatMap((row, r) => row.map((picture, c) => {
		const place = r + "," + c;
		return picture ? `<button type="button" data-place="${place}" class="${index < 0 && used.has(place) ? "used" : ""}" title="${escape(nameAt(r, c))}" aria-label="${escape(nameAt(r, c) || "No name")}, row ${r + 1}, column ${c + 1}"
			style="left:${picture.x * zoom}px;top:${picture.y * zoom}px;width:${picture.width * zoom}px;height:${picture.height * zoom}px"></button>` : "";
	})).join("");
	renderPicked();
	$("picker").showModal();
	$("pickerSheet").querySelector(`[data-place="${picking.places[0]}"]`)?.scrollIntoView({ block: "center", inline: "center" });
}

const nameAt = (r, c) => work.cells[r + "," + c]?.name || (work.rows[r].kind === "one" ? work.rows[r].name : "");
const pickedFrames = () => picking.places.map(place => { const [row, column] = place.split(",").map(Number); return { row, column }; });

function renderPicked() {
	const { places, index } = picking, count = places.length;
	for (const item of $("pickerSheet").children) {
		const at = places.indexOf(item.dataset.place);
		item.setAttribute("aria-pressed", at >= 0);
		if (at >= 0 && count > 1) item.dataset.number = at + 1; else delete item.dataset.number;
	}
	const preview = count ? `<span class="stage">${cut(pickedFrames().map(pictureAt), zoomTo(48, 4))}</span>` : "<span>Nothing picked yet.</span>";
	const actions = !count ? "" : index >= 0 ? button(count > 1 ? `Use these ${count} as the animation` : "Use this picture", 'data-use="animation"', 'class="main"')
		: count === 1 ? button(`Add this ${word()}`, 'data-use="buttons"', 'class="main"')
		: button(`Add ${count} ${word(2)}`, 'data-use="buttons"', 'class="main"') + button("Add as one animation", 'data-use="animation"', 'class="main"');
	$("pickerFoot").innerHTML = preview + actions + button("Cancel", 'data-use="cancel"');
	startPlaying();
}

function usePicked(how) {
	const { index } = picking, frames = pickedFrames();
	$("picker").close();
	if (how === "cancel") return;
	const first = index < 0 ? editedStyle().pictures.length : index;
	editStyle(style => {
		if (index >= 0) { style.pictures[index].frames = frames; return; }
		for (const group of how === "animation" ? [frames] : frames.map(frame => [frame]))
			style.pictures.push({ name: freeName(nameAt(group[0].row, group[0].column), style.pictures), frames: group });
	});
	setTimeout(() => { $("e" + first).focus(); $("e" + first).select(); });       // after the change is drawn
}

// ---- The table with everything ----

function renderTable() {
	const zoom = zoomTo(48, 6), { rows, columns, cells } = work;
	const playing = new Map();                                  // the last frame of each animation: what it plays
	const inAnimation = new Set();
	for (const { frames } of styles.flatMap(style => style.pictures))
		if (frames.length > 1) {
			playing.set(frames.filter(frame => frame.row === frames[0].row).map(frame => frame.row + "," + frame.column).at(-1), frames);
			for (const { row, column } of frames) inAnimation.add(row + "," + column);
		}
	const covers = (row, c) => row.some((picture, at) => picture && at <= c && c < at + picture.cells);
	const shown = columns.map((_, c) => table.some(row => covers(row, c)));
	const used = columns.map((_, c) => rows.some((row, r) => row?.kind === "one" && table[r][c]));
	const head = columns.map((column, c) => {
		if (!shown[c]) return "";
		const frame = kindOf(column) === "frame";
		return `<th>${c + 1}${used[c] ? `
			<input type="text" id="c${c}v" data-set="column ${c} version" value="${escape(frame ? "" : column.version)}" placeholder="${frame ? "same" : "Style"}" ${frame ? "disabled" : ""} aria-label="Style in column ${c + 1}">
			<select id="c${c}k" data-set="column ${c} kind" aria-label="What column ${c + 1} is">${options(work.animations && c ? { version: "Style", frame: "Animation", skip: "Leave out" } : { version: "Style", skip: "Leave out" }, kindOf(column))}</select>` : ""}</th>`;
	}).join("");
	const body = rows.map((row, r) => {
		if (!row) return "";
		const kind = kindOf(row);
		const quiet = kind === "skip" || kind === "frame";
		const name = quiet ? `<span class="same">${kind === "frame" ? "same button" : ""}</span>` : row.kind === "one"
			? `<input type="text" id="r${r}n" data-set="row ${r} name" class="${row.name ? "" : "look"}" value="${escape(row.name)}" placeholder="Name?" autocomplete="off" aria-label="Button in row ${r + 1}">`
			: `<span class="same">names on the right</span>`;
		const version = quiet ? "<span></span>" : `<input type="text" id="r${r}v" data-set="row ${r} version" value="${escape(row.version)}" placeholder="Style" autocomplete="off" aria-label="Style in row ${r + 1}">`;
		const kinds = { one: `One ${word()}`, many: `Different ${word(2)}`, ...work.animations && r ? { frame: "Animation" } : {}, skip: "Leave out" };
		return `<tr id="r${r}"><th><div class="row"><small>${r + 1}</small>${name}${version}<select id="r${r}k" data-set="row ${r} kind" aria-label="What row ${r + 1} is">${options(kinds, kind)}</select></div></th>`
			+ columns.map((column, c) => {
				const picture = table[r][c], place = r + "," + c;
				if (!picture) return !shown[c] || covers(table[r], c) ? "" : "<td></td>";
				const cell = cells[place], out = kind === "skip" || cell?.skip || row.kind === "one" && column.skip;
				const frames = playing.get(place)?.map(frame => table[frame.row][frame.column]);
				return `<td colspan="${picture.cells}" class="${inAnimation.has(place) ? "frame" : ""}"><button type="button" data-picture="${place}" class="${out ? "out" : ""} ${place === chosen ? "chosen" : ""}" aria-label="Row ${r + 1}, column ${c + 1}">${cut([picture], zoom)}</button>`
					+ (frames ? `<span class="plays">${cut(frames, zoom)}</span>` : "")
					+ (row.kind === "many" && !quiet && !cell?.skip ? `<input type="text" id="p${place}" data-set="cell ${place}" class="${cell?.name ? "" : "look"}" value="${escape(cell?.name || "")}" placeholder="Name?" autocomplete="off" aria-label="Button in row ${r + 1}, column ${c + 1}">` : "") + "</td>";
			}).join("") + "</tr>";
	}).join("");
	$("table").innerHTML = `<thead><tr><th><div class="row"><span></span><span>Button</span><span>Style</span><span>This row has</span></div></th>${head}</tr></thead><tbody>${body}</tbody>`;
	renderPicture();
}

function renderPicture() {
	const [r, c] = chosen.split(",").map(Number), picture = chosen && table[r]?.[c], panel = $("picture");
	panel.hidden = !picture;
	if (!picture) return;
	const cell = work.cells[chosen] || {}, row = work.rows[r];
	panel.innerHTML = `<span class="stage">${cut([picture], zoomTo(96, 8))}</span><b>Row ${r + 1}, column ${c + 1}</b>
		<label>Name <input type="text" id="picture-name" data-set="cell ${chosen}" value="${escape(cell.name || "")}" placeholder="${escape(row.name || "Name?")}" autocomplete="off"></label>
		<button type="button" data-do="skip">${cell.skip ? "Put back" : "Leave out"}</button>
		${work.turned ? "" : `<button type="button" data-do="join">Join with the next picture</button>`}
		${picture.cells > 1 ? `<button type="button" data-do="split">Split</button>` : ""}
		<button type="button" data-do="close">Close</button>`;
}

// ---- Animations ----

let player = 0;
function startPlaying() {
	clearInterval(player);
	let tick = 0;
	const pictures = [...document.querySelectorAll("[data-frames]")].map(element => [element, element.dataset.frames.split("|")]);
	player = setInterval(() => {
		++tick;
		for (const [element, frames] of pictures) element.style.backgroundPosition = frames[tick % frames.length];
	}, work.time * 1000);
}

// ---- Saving ----

async function download() {
	const files = [];
	const all = wantedStyles();
	for (const style of all)
		for (const picture of style.pictures) {
			const frames = framesOf(picture, table, work.trim), name = folderOf(style, all) + "/" + picture.name;
			if (frames.length > 1) files.push({ name: name + ".gif", bytes: gif(frames, Math.round(work.time * 100)) });
			else {
				const blob = await new Promise(done => toCanvas(frames[0]).toBlob(done));
				files.push({ name: name + ".png", bytes: new Uint8Array(await blob.arrayBuffer()) });
			}
		}
	const data = new Blob([zip(files)], { type: "application/zip" }), filename = (fileName(work.controller) || word(2)) + ".zip";
	const downloads = await window.claude?.use?.("downloads");
	if (downloads) await downloads.save({ filename, data });
	else {
		const link = Object.assign(document.createElement("a"), { href: URL.createObjectURL(data), download: filename });
		link.click();
		setTimeout(() => URL.revokeObjectURL(link.href), 10000);
	}
	return `Saved ${filename} with ${files.length} pictures.`;
}

// ---- Events ----

$("undo").addEventListener("click", undo);
$("another").addEventListener("click", () => $("file").click());
$("file").addEventListener("change", event => { openFile(event.target.files[0]); event.target.value = ""; });
addEventListener("paste", event => openFile([...event.clipboardData.files][0]));
addEventListener("dragover", event => { event.preventDefault(); document.body.classList.add("over"); });
addEventListener("dragleave", event => { if (!event.relatedTarget) document.body.classList.remove("over"); });
addEventListener("drop", event => { event.preventDefault(); document.body.classList.remove("over"); openFile(event.dataTransfer.files[0]); });
addEventListener("keydown", event => {
	if ((event.ctrlKey || event.metaKey) && event.key === "z" && !$("picker").open && !event.target.matches("input[type=text], input[type=number]")) { event.preventDefault(); undo(); }
});

for (const part of ["width", "height", "x", "y"])
	$("grid-" + part).addEventListener("change", event => change(() => {
		const least = part === "width" || part === "height" ? 4 : 0;
		work.grid[part] = Math.max(least, Math.min(1024, Math.round(+event.target.value) || 0));
		work.joined = {};
		chosen = "";
		suggestAll();
	}));
$("turned").addEventListener("change", event => change(() => { work.turned = event.target.checked; work.joined = {}; chosen = ""; suggestAll(); }));
$("inside").addEventListener("change", event => change(() => { work.inside = event.target.checked; readSheet(); suggestAll(); }));
$("again").addEventListener("click", () => change(() => suggestAll()));
$("pad").addEventListener("change", event => change(() => {
	const wereIcons = isIcons();
	work.pad = event.target.value;
	if (isIcons()) work.turned = false;                           // icons have no styles that could stand below each other
	else if (wereIcons) work.turned = isTurned(sheet, work.grid);
	suggestAll();
}));
$("naming").addEventListener("change", event => change(() => { work.naming = event.target.value; stored("button-naming", work.naming); nameAll(); }));
for (const id of ["animations", "trim"]) $(id).addEventListener("change", event => change(() => work[id] = event.target.checked));
$("time").addEventListener("change", event => change(() => work.time = Math.max(.02, Math.min(60, +event.target.value || .4))));
$("controller").addEventListener("input", event => { work.controller = event.target.value.trim(); renderStyles(); });
$("controller").addEventListener("change", save);
document.addEventListener("change", event => { if (event.target.dataset.set) change(() => setField(event.target)); });

$("table").addEventListener("click", event => {
	const picture = event.target.closest("[data-picture]");
	if (picture) { chosen = chosen === picture.dataset.picture ? "" : picture.dataset.picture; render(); }
});
$("table").addEventListener("keydown", event => { if (event.key === "Enter" && event.target.matches("input")) event.target.blur(); });
$("picture").addEventListener("submit", event => event.preventDefault());
$("picture").addEventListener("click", event => {
	const what = event.target.dataset.do;
	if (!what) return;
	if (what === "close") { chosen = ""; render(); return; }
	const [r, c] = chosen.split(",").map(Number);
	change(() => {
		if (what === "skip") cellOf(chosen).skip = !cellOf(chosen).skip;
		if (what === "join") work.joined[chosen] = table[r][c].cells + 1;
		if (what === "split") work.joined[chosen] = false;
		if (what === "split") for (let i = 1; i < table[r][c].cells; ++i) work.joined[r + "," + (c + i)] = false;
		if (work.rows[r].kind === "many" && what !== "skip")
			slice(sheet, work.grid, work.turned, work.joined)[r].forEach((picture, column) => { work.cells[r + "," + column] ||= readOne(picture); });
	});
});

document.addEventListener("click", event => {
	const where = event.target.closest("[data-go]")?.dataset.go;
	if (where) go(where);
});
$("done").addEventListener("click", () => go(stepBefore));
$("adjust").addEventListener("click", () => {
	$("grid").hidden = !$("grid").hidden;
	$("adjust").setAttribute("aria-expanded", !$("grid").hidden);
});

$("cards").addEventListener("change", event => {
	const { things, name } = buttonAt(event.target.dataset.button), next = event.target.value;
	change(() => {
		things.forEach(thing => rename(thing, next));
		for (const style of work.edited) for (const picture of style.pictures) if (name && picture.name === name) renamePicture(style, picture, next);
	});
});
$("cards").addEventListener("keydown", event => {              // Enter goes to the next name
	if (event.key !== "Enter" || !event.target.matches("input")) return;
	const fields = [...$("cards").querySelectorAll("input")];
	(fields[fields.indexOf(event.target) + 1] || document.querySelector("#buttons footer .main")).focus();
	event.preventDefault();
});
$("cards").addEventListener("click", event => {
	const { skip } = event.target.dataset, button = skip && buttonAt(skip);
	if (button) change(() => button.things.forEach(thing => thing.skip = !thing.skip));
	if (event.target.id === "allSure") change(() => listButtons().filter(button => button.name).forEach(button => button.things.forEach(thing => thing.sure = true)));
});
$("styleCards").addEventListener("change", event => {
	const base = event.target.dataset.style, others = wantedStyles().map(style => style.base).filter(other => other !== base);
	change(() => work.wanted = event.target.checked ? [...others, base] : others);
});
$("styleCards").addEventListener("click", event => {
	const base = event.target.dataset.edit;
	if (base) { editing = base; go("edit"); }
});

$("styleName").addEventListener("change", event => editStyle(style => {
	if (fileName(event.target.value)) style.name = freeName(event.target.value, styles.filter(other => other.base !== editing));
}));
$("resetStyle").addEventListener("click", () => change(() => work.edited = work.edited.filter(style => style.base !== editing)));
$("editCards").addEventListener("change", event => editStyle(style => renamePicture(style, style.pictures[event.target.dataset.index], event.target.value)));
$("editCards").addEventListener("keydown", event => { if (event.key === "Enter" && event.target.matches("input")) event.target.blur(); });
$("editCards").addEventListener("click", event => {
	const { change, still, remove } = event.target.dataset;
	if (event.target.closest("#addButtons")) openPicker();
	if (change) openPicker(+change);
	if (still) editStyle(style => style.pictures[still].frames.length = 1);
	if (remove) editStyle(style => style.pictures.splice(remove, 1));
});
$("pickerSheet").addEventListener("click", event => {
	const { place } = event.target.dataset;
	if (!place) return;
	picking.places = picking.places.includes(place) ? picking.places.filter(other => other !== place) : [...picking.places, place];
	renderPicked();
});
$("pickerFoot").addEventListener("click", event => { if (event.target.dataset.use) usePicked(event.target.dataset.use); });

$("download").addEventListener("click", async () => {
	$("result").textContent = "Making the pictures...";
	try { $("result").textContent = await download(); }
	catch (error) { $("result").textContent = error.code === "declined" ? "Not saved." : "The file could not be saved here. Try again, or open this page in a browser on a computer."; }
});

const last = stored("button-sheet");
if (last?.work?.rows) {
	const { work } = last;
	if (!work.edited) {                                           // from an earlier version of this page, which had other names for the dpad
		Object.assign(work, { edited: [], wanted: null });
		for (const thing of [...work.rows, ...Object.values(work.cells)]) {
			if (!thing?.name || thing.byHand) continue;
			if (thing.name === "plus" && thing.key.startsWith("whole ")) thing.name = "dpad";
			thing.name = thing.name.replace(/^buttons (?=none|all|top|bottom|left|right|middle)/, "dpad ");
		}
	}
	if (!work.naming) {                                           // from before there was a choice of names
		Object.assign(work, { naming: "printed", pad: "other" });
		for (const thing of thingsOf(work)) thing.sign = thing.name;
	}
	work.naming = namingFrom(work.naming);
	step = last.step === "edit" ? "styles" : last.step || "sheet";
	open(last.url, last.name, last.work);
} else open(exampleSheet, "Example sheet");
}
