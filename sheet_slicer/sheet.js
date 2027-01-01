// Reads a sheet: cleans it, finds its grid, and suggests what each picture is. Nothing here knows about the page.
// A sheet and a picture are { width, height, pixels }, with one number for each pixel: 0 is empty, the rest is 0xAABBGGRR.

const isInk = color => color >>> 24 >= 128;
const red = color => color & 255, green = color => color >> 8 & 255, blue = color => color >> 16 & 255;
const brightness = color => red(color) * .3 + green(color) * .59 + blue(color) * .11;
// Colors that look the same get the same number
const similar = color => isInk(color) ? 1 + (red(color) >> 4) + (green(color) >> 4 << 4) + (blue(color) >> 4 << 8) : 0;
const average = list => list.length ? list.reduce((sum, value) => sum + value, 0) / list.length : 0;
const most = list => {   // the value that is there most often
	const counts = new Map();
	for (const value of list) counts.set(value, (counts.get(value) || 0) + 1);
	return [...counts].reduce((best, entry) => entry[1] > best[1] ? entry : best, [undefined, 0])[0];
};
const numbered = (name, taken) => {   // "dark", "dark 2", "dark 3" ...
	let result = name;
	for (let i = 2; taken.has(result.toLowerCase()); ++i) result = (name + " " + i).trim();
	taken.add(result.toLowerCase());
	return result;
};

// ---- Cleaning ----

// Sheets are often sold enlarged: 4 x 4 equal pixels for each real one
function enlargement({ width, height, pixels }) {
	const divide = (a, b) => b ? divide(b, a % b) : a;
	let size = divide(width, height);
	for (let y = 0; y < height && size > 1; ++y)
		for (let x = 0; x < width; ++x) {
			const color = pixels[y * width + x];
			if (x && color !== pixels[y * width + x - 1]) size = divide(size, x);
			if (y && color !== pixels[(y - 1) * width + x]) size = divide(size, y);
		}
	return size;
}

function shrink({ width, height, pixels }, size) {
	const small = { width: width / size, height: height / size, pixels: new Uint32Array(width * height / size / size) };
	small.pixels.forEach((_, i) => small.pixels[i] = pixels[Math.floor(i / small.width) * size * width + i % small.width * size]);
	return small;
}

// A sheet without empty pixels has a background color. It goes from the edges inwards, so the same color inside a button stays, unless the user wants that to go too. The result is
// the color, such as "#00ff00", or an empty text.
function removeBackground(sheet, inside) {
	const { width, height, pixels } = sheet;
	if (pixels.some(color => !isInk(color))) return "";
	const edge = [];
	for (let x = 0; x < width; ++x) edge.push(x, (height - 1) * width + x);
	for (let y = 0; y < height; ++y) edge.push(y * width, y * width + width - 1);
	const background = most(edge.map(i => pixels[i])), name = "#" + [red, green, blue].map(part => part(background).toString(16).padStart(2, "0")).join("");
	if (inside) {
		pixels.forEach((color, i) => { if (color === background) pixels[i] = 0; });
		return name;
	}
	const open = edge.filter(i => pixels[i] === background);
	while (open.length) {
		const i = open.pop();
		if (pixels[i] !== background) continue;
		pixels[i] = 0;
		if (i % width) open.push(i - 1);
		if ((i + 1) % width) open.push(i + 1);
		if (i >= width) open.push(i - width);
		if (i < width * (height - 1)) open.push(i + width);
	}
	return name;
}

function clean(sheet, inside) {
	const size = enlargement(sheet);
	const result = shrink(sheet, size);
	return { sheet: result, enlarged: size, background: removeBackground(result, inside) };
}

// ---- The grid ----

// Lines between the cells cut through few pictures. The smallest cell for which that is true is the right one.
function findGrid({ width, height, pixels }) {
	const cellSize = (length, cut, used) => {
		const cuts = Array.from({ length }, (_, at) => at ? cut(at) : 0), usual = average(cuts.slice(1)) || 1;
		const margin = Array.from({ length }, (_, at) => at).findIndex(used);           // where the first picture starts
		const fits = (size, start) => size <= length && start <= margin && ((length - start) % size === 0 || (length - start) % size > size * .7);
		const score = (size, start) => {
			const lines = [];
			for (let at = start || size; at < length; at += size) lines.push(cuts[at]);
			return average(lines) / usual;
		};
		const sizes = Array.from({ length: Math.max(1, Math.min(length, 128) - 7) }, (_, i) => Math.min(length, i + 8));
		for (const size of sizes) {
			if (length % size === 0 && score(size, 0) < .35) return [size, 0];
			for (let start = 0; start < (length > size * 3 ? size : 1); ++start)
				if (fits(size, start) && score(size, start) < .08) return [size, start];
		}
		return [length, 0];
	};
	const ink = (x, y) => isInk(pixels[y * width + x]);
	const count = (length, test) => { let sum = 0; for (let i = 0; i < length; ++i) sum += test(i); return sum; };
	const [cellWidth, x] = cellSize(width, at => count(height, y => ink(at - 1, y) && ink(at, y)), at => count(height, y => ink(at, y)));
	const [cellHeight, y] = cellSize(height, at => count(width, x => ink(x, at - 1) && ink(x, at)), at => count(width, x => ink(x, at)));
	return { width: cellWidth, height: cellHeight, x, y };
}

function cutOut({ width, height, pixels }, left, top, cutWidth, cutHeight) {
	const picture = { width: cutWidth, height: cutHeight, pixels: new Uint32Array(cutWidth * cutHeight) };
	for (let y = 0; y < cutHeight; ++y)
		for (let x = 0; x < cutWidth; ++x)
			if (left + x < width && top + y < height) picture.pixels[y * cutWidth + x] = pixels[(top + y) * width + left + x];
	return picture;
}

// A long key, such as space, goes on in the next cell: the pixels on both sides of the line are the same
function goesOn(left, right) {
	const { width, height } = left, colors = new Set();
	let same = 0, both = 0;
	for (let y = 0; y < height; ++y) {
		const a = left.pixels[y * width + width - 1], b = right.pixels[y * right.width];
		if (!isInk(a) || !isInk(b)) continue;
		++both;
		if (a === b) { ++same; colors.add(a); }
	}
	return both >= height * .4 && same >= both * .9 && colors.size > 1;
}

// The table of pictures: { x, y, cells, width, height, pixels }, or nothing where the sheet is empty. If it is turned, the
// columns of the sheet are the rows. joined tells by "row,column" if a picture goes on in the next cell, where the user chose it.
function slice(sheet, grid, turned = false, joined = {}) {
	const across = Math.ceil((sheet.width - grid.x) / grid.width), down = Math.ceil((sheet.height - grid.y) / grid.height);
	const table = Array.from({ length: turned ? across : down }, () => []);
	for (let row = 0; row < down; ++row)
		for (let column = 0; column < across; ++column) {
			const x = grid.x + column * grid.width, y = grid.y + row * grid.height;
			const place = turned ? [column, row] : [row, column], choice = joined[place];
			const cut = cells => cutOut(sheet, x, y, grid.width * cells, grid.height);
			const part = at => cutOut(sheet, x + at * grid.width, y, grid.width, grid.height);
			let cells = 1;
			while (!turned && choice !== false && column + cells < across && (choice > cells || choice === undefined && goesOn(part(cells - 1), part(cells)))) ++cells;
			const picture = cut(cells);
			if (picture.pixels.some(isInk)) table[place[0]][place[1]] = { x, y, cells, ...picture };
			column += cells - 1;
		}
	return table;
}

// ---- Suggestions for the whole table ----

const amounts = picture => {
	const counts = new Map();
	for (const color of picture.pixels) if (isInk(color)) counts.set(similar(color), (counts.get(similar(color)) || 0) + 1);
	return counts;
};
const symbolKey = picture => findSymbol(picture).symbol?.key;
const inkOf = picture => picture.pixels.reduce((sum, color) => sum + isInk(color), 0);

const sameShape = (a, b) => a.pixels.length === b.pixels.length && a.pixels.every((color, i) => isInk(color) === isInk(b.pixels[i]));

const samePicture = (a, b) => a.pixels.length === b.pixels.length && a.pixels.every((color, i) => color === b.pixels[i]);

// The same colors, but not the same picture: something moves. If only colors change, it is another version. If the sign on it
// changes, it is another button.
function isNextFrame(before, picture) {
	if (samePicture(before, picture) || symbolKey(before) !== symbolKey(picture)) return false;
	const a = amounts(before), b = amounts(picture);
	let shared = 0, fresh = 0;
	for (const [color, count] of a) shared += Math.min(count, b.get(color) || 0);
	for (const [color, count] of b) if (!a.has(color)) fresh += count;
	return !(fresh && sameShape(before, picture)) && shared >= Math.max(inkOf(before), inkOf(picture)) * .75;
}

const edgeAndBody = picture => {                              // the colors of the outermost pixels, and the others
	const { width, height, pixels } = picture, edge = [], body = [];
	const empty = (x, y) => x < 0 || y < 0 || x >= width || y >= height || !isInk(pixels[y * width + x]);
	pixels.forEach((color, i) => {
		const x = i % width, y = Math.floor(i / width);
		if (isInk(color)) (empty(x - 1, y) || empty(x + 1, y) || empty(x, y - 1) || empty(x, y + 1) ? edge : body).push(color);
	});
	return { edge: similar(most(edge)), body };
};

// { name, sure } from the options of a button
function choose(options) {
	const [[name, score] = ["", 0], [, next] = ["", 0]] = options;
	return score < .84 ? { name: "", sure: false } : { name, sure: score > .945 && score - next > .025 };
}

// The name that is there most often. A letter can be missed, so "lb" is right where some pictures say "b".
function longest(names) {
	const usual = most(names) || "", count = name => names.filter(other => other === name).length;
	return names.find(name => name.length === 2 && usual.length === 1 && name.includes(usual) && count(name) >= count(usual) / 3) || usual;
}

// known: signs by key, that the user gave. groups: signs by picture, of those that belong together
const readOrKnown = (picture, known, groups) => {
	const sign = groups?.get(picture);
	if (sign) return { key: "whole " + sign, options: [[sign, 2]] };
	const { key, options } = readButton(picture);
	return { key, options: known[key] ? [[known[key], 2]] : options };
};
const noName = { key: "", name: "", sure: false };
// { key, name, sure, options } for one picture
function nameButton(picture, known, pad, groups) {
	if (pad === "icons") return noName;
	const { key, options } = readOrKnown(picture, known, groups), fitting = fitToPad(options, pad);
	return { key, options: fitting, ...choose(fitting) };
}

// What a table holds. rows: { kind, frame, name, version, sure, key }, columns: { frame, version }, cells: names by "row,column".
// The kind of a row is "one" (one button) or "many" (another button in each picture). A row or column with frame has the next
// pictures of an animation: a column those of the one before, a row those of the last row above with the same buttons.
// The names are what is printed on the buttons. known: names that the user gave to shapes, by key. pad: the controller, or "icons", if the user chose it.
function suggest(table, known = {}, pad = "") {
	const columnCount = Math.max(0, ...table.flatMap(row => row.map((picture, c) => c + picture.cells))), cells = {};
	if (pad === "icons") return suggestIcons(table, columnCount);
	const groups = new Map([...findSticks(table), ...findMouse(table)]);
	pad ||= findPad(table.flatMap(row => row.map(picture => readOrKnown(picture, known, groups))));
	const buttons = table.map(row => row.map(picture => nameButton(picture, known, pad, groups)));
	const toCell = ({ key, name, sure }) => ({ key, name, sure });
	const rows = table.map((row, r) => {
		const pictures = row.filter(Boolean), all = buttons[r].filter(Boolean);
		if (!pictures.length) return null;
		const names = all.map(button => button.name).filter(Boolean), likely = longest(names);
		const canBe = button => button.options.some(([name, score]) => name === likely && score > button.options[0][1] - .06);
		const same = all.filter(button => button.name && canBe(button)).length;
		const isArrows = new Set(names.filter(name => /^(up|down|left|right)$/.test(name))).size > 2;
		const lit = !isArrows && !pictures.some(picture => groups.has(picture)) && findLitParts(pictures);
		const signs = pictures.map(symbolKey).filter(Boolean);
		const allDifferent = signs.length > 1 && new Set(signs).size > signs.length * .6 && same < all.length * .6;
		if (lit || allDifferent || names.length > 1 && same <= names.length * .6) {
			let i = 0;
			buttons[r].forEach((button, c) => cells[r + "," + c] = lit ? { key: button.key, name: lit[i++], sure: false } : toCell(button));
			return { kind: "many", name: "", sure: true, key: lit ? "lit parts" : "", version: "" };
		}
		const name = same >= pictures.length / 4 ? likely : "";      // one of many can be a mistake
		const best = all.filter(button => name && canBe(button));
		return { kind: "one", name, sure: best.some(button => button.name === name && button.sure), key: most((best.length ? best : all).map(button => button.key)), version: "", options: best[0]?.options || [] };
	});
	const found = rows.filter(Boolean), manyCount = found.filter(row => row.kind === "many").length;
	rows.forEach((row, r) => {                                 // in a sheet full of different buttons, an unclear row is one more
		if (!row || row.kind === "many" || row.name || manyCount <= found.length / 2) return;
		row.kind = "many";
		buttons[r].forEach((button, c) => cells[r + "," + c] = toCell(button));
	});
	if (pad === "keyboard" || pad === "mixed") {
		const inOrder = buttons.flatMap((row, r) => rows[r]?.kind === "many" && rows[r].key !== "lit parts" ? row : []).filter(Boolean);
		useSequences(inOrder);
		useSequences(rows.filter(row => row?.kind === "one"));
		nameArrowKeys(inOrder);
		doubtDoubles(inOrder);
		nameNumpad((r, c) => rows[r]?.kind === "many" ? buttons[r][c] : null, table.length, columnCount);
		buttons.forEach((row, r) => row.forEach((button, c) => { if (inOrder.includes(button)) cells[r + "," + c] = toCell(button); }));
	}
	useContext(rows, cells, pad);
	findRowFrames(rows, table, cells);
	nameRowVersions(rows, table, cells);
	rows.forEach((row, r) => {
		if (row) delete row.options;
		if (!row?.frame) return;
		const first = rows[rowBefore(rows, r, table, cells)].version;
		row.version = numbered((first + " pressed").trim(), new Set(rows.filter(other => other && other !== row && namesOf(other, rows.indexOf(other), table, cells) === namesOf(row, r, table, cells)).map(other => other.version)));
	});
	return { rows, columns: suggestColumns(table.filter((_, r) => rows[r]?.kind === "one"), columnCount), cells, pad };
}

// Every picture is another icon, and only the user knows what it is
function suggestIcons(table, columnCount) {
	const cells = {};
	table.forEach((row, r) => row.forEach((_, c) => cells[r + "," + c] = { ...noName }));
	const rows = table.map(row => row.some(Boolean) ? { kind: "many", name: "", sure: true, key: "", version: "" } : null);
	return { rows, columns: Array.from({ length: columnCount }, () => ({ frame: false, version: "" })), cells, pad: "icons" };
}

// Two keys that look different can't both be F3
function doubtDoubles(buttons) {
	for (const button of buttons)
		if (buttons.some(other => other.name === button.name && other.key !== button.key && other.options[0]?.[1] >= button.options[0]?.[1])) button.sure = false;
}

// Some signs only make sense together with the others
function useContext(rows, cells, pad) {
	const things = [...rows.filter(row => row?.kind === "one"), ...Object.values(cells)], names = new Set(things.map(thing => thing.name));
	const replace = (name, other) => { for (const thing of things) if (thing.name === name) Object.assign(thing, { name: other, sure: false }); };
	if (names.has("up") && !names.has("down") && (names.has("square") || names.has("circle"))) replace("up", "triangle");
	if (pad === "nintendo") replace("square", "capture");
	if (!names.has("dpad")) replace("dpad none", "dpad");
}

// The names on a row, to find the rows with the same buttons
const namesOf = (row, r, table, cells) => row.kind === "one" ? row.name : table[r].map((_, c) => cells[r + "," + c]?.name || "").join("\n").trim();

function rowBefore(rows, r, table, cells) {
	const names = namesOf(rows[r], r, table, cells);
	for (let above = r - 1; names && above >= 0; --above)
		if (rows[above] && !rows[above].frame && namesOf(rows[above], above, table, cells) === names) return above;
	return -1;
}

function findRowFrames(rows, table, cells) {
	rows.forEach((row, r) => {
		const above = row ? rowBefore(rows, r, table, cells) : -1;
		if (above < 0) return;
		const pairs = table[r].map((picture, c) => [table[above][c], picture]).filter(([a, b]) => a && b && a.width === b.width);
		row.frame = pairs.filter(([a, b]) => isNextFrame(a, b)).length > pairs.length / 2;
	});
}

// Rows with the same button have other colors: "dark" and "light", and "dark 2" if there are more
function nameRowVersions(rows, table, cells) {
	const looks = rows.map((row, r) => {
		if (!row || row.frame) return null;
		const pictures = table[r].filter(Boolean).map(picture => edgeAndBody(picture).body);
		const lights = pictures.map(body => average(body.map(brightness)));
		const light = row.kind === "one" ? lights[0] : [...lights].sort((a, b) => a - b)[lights.length >> 1];
		const contrast = pictures[0].reduce((largest, color) => Math.max(largest, Math.abs(brightness(color) - light)), 0);
		return { row, light, contrast, name: row.key === "lit parts" ? row.key : namesOf(row, r, table, cells) };
	}).filter(Boolean);
	const groups = new Map();
	for (const look of looks) if (look.name) groups.set(look.name, [...groups.get(look.name) || [], look]);
	const twice = [...groups.values()].filter(group => group.length > 1);
	if (!twice.length) return;
	const spread = twice.map(group => group.map(look => look.light)).filter(lights => Math.max(...lights) - Math.min(...lights) > 60);
	const middle = average(spread.map(lights => (Math.max(...lights) + Math.min(...lights)) / 2));
	for (const look of looks) look.row.version = !spread.length ? "" : look.light < middle ? "dark" : "light";
	for (const group of twice) {
		const taken = new Set();
		for (const look of group.sort((a, b) => Math.abs(b.contrast - a.contrast) > 20 ? b.contrast - a.contrast : 0)) look.row.version = numbered(look.row.version, taken);
	}
}

function suggestColumns(table, count) {
	const columns = [], taken = new Set();
	const share = (c, other, test) => {
		const pairs = table.filter(row => row[c] && row[other]);
		return pairs.length ? pairs.filter(row => test(row[other], row[c])).length / pairs.length : 0;
	};
	const colors = picture => amounts(picture).size;
	const light = (picture, outlined) => {
		const { body } = edgeAndBody(picture);
		const dark = outlined ? body.filter(color => similar(color) !== similar(body[0])) : body;
		return average((dark.length ? dark : body).map(brightness));
	};
	for (let c = 0, run = 1; c < count; ++c) {
		const next = c > 0 && share(c, c - 1, isNextFrame) > .5;
		run = next ? run + 1 : 1;
		const words = [];
		if (c) {
			const flat = share(c, 0, (first, picture) => colors(picture) === 1 && colors(first) > 2) > .5;
			const outlined = !flat && share(c, 0, (first, picture) => inkOf(picture) > inkOf(first) && edgeAndBody(first).edge !== edgeAndBody(picture).edge) > .5;
			const before = outlined ? columns.findIndex(column => column.outlined) : 0;
			if (outlined) words.push("outline");
			if (flat) words.push("flat");
			else if (!next && before >= 0) {
				if (share(c, before, (first, picture) => light(picture, outlined) < light(first, outlined) - 6) > .5) words.push("dimmed");
				if (share(c, before, (first, picture) => light(picture, outlined) > light(first, outlined) + 6) > .5) words.push("bright");
			}
			if (next) words.push(run === 2 ? "pressed" : "frame " + run);
			columns.push({ frame: next, version: "", outlined });
		} else
			columns.push({ frame: false, version: "", outlined: false });
		if (!c || table.some(row => row[0] && row[c])) columns[c].version = numbered(words.join(" "), taken);
	}
	return columns.map(({ frame, version }) => ({ frame, version }));
}

// Buttons may stand in columns instead of rows. Then more columns than rows have one button in several pictures.
function isTurned(sheet, grid) {
	const [straight, turned] = [false, true].map(way => {
		const table = slice(sheet, grid, way);
		return suggest(table).rows.filter((row, r) => row?.kind === "one" && row.name && table[r].filter(Boolean).length > 1).length;
	});
	return turned > 1 && turned > straight * 1.5;
}

if (typeof module !== "undefined") module.exports = { clean, findGrid, slice, suggest, isTurned, rowBefore, numbered, isInk };
