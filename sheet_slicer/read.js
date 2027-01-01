// Reads what stands on a button: a letter, a word such as LB or Esc, or a sign such as an arrow. It tries several ways to tell the
// letters from the button, compares each with the shapes in letters.js, and takes the one that looks most like something known.

// ---- Finding the letters or the sign ----

// A symbol is { width, height, rows, key }: rows has a "#" for each pixel of the letters, without empty edges
function asSymbol(points) {
	let left = Infinity, top = Infinity, right = -1, bottom = -1;
	for (const [x, y] of points) { left = Math.min(left, x); right = Math.max(right, x); top = Math.min(top, y); bottom = Math.max(bottom, y); }
	const dots = Array.from({ length: bottom - top + 1 }, () => Array(right - left + 1).fill("."));
	for (const [x, y] of points) dots[y - top][x - left] = "#";
	const rows = dots.map(row => row.join(""));
	return { width: right - left + 1, height: bottom - top + 1, rows, key: rows.join("/") };
}
const isBlock = ({ rows }) => rows.every(row => !row.includes("."));

// For each pixel of a picture, the ones next to it: { sides, around }, around also has the diagonal ones
const neighbors = new Map();
function neighborsFor(width, height) {
	const id = width + "x" + height;
	if (!neighbors.has(id)) {
		const steps = [[-1, 0], [1, 0], [0, -1], [0, 1], [-1, -1], [1, -1], [-1, 1], [1, 1]];
		const around = Array.from({ length: width * height }, (_, i) => {
			const x = i % width, y = Math.floor(i / width);
			return steps.map(([dx, dy]) => x + dx >= 0 && x + dx < width && y + dy >= 0 && y + dy < height ? i + dx + dy * width : -1);
		});
		const inside = list => list.filter(i => i >= 0);
		neighbors.set(id, { sides: around.map(list => inside(list.slice(0, 4))), around: around.map(inside) });
	}
	return neighbors.get(id);
}

// All pixels that are connected with the first one, by the lists of neighbors
function spread(start, near, belongs) {
	const found = new Set([start]);
	for (const i of found)                                         // the loop also goes over what is added here
		for (const next of near[i]) if (!found.has(next) && belongs(next)) found.add(next);
	return found;
}

// The pixels of a picture with an empty edge around them, so that the outside is one area
function withEdge(picture) {
	const width = picture.width + 2, height = picture.height + 2, pixels = new Uint32Array(width * height);
	for (let y = 0; y < picture.height; ++y) pixels.set(picture.pixels.subarray(y * picture.width, (y + 1) * picture.width), (y + 1) * width + 1);
	return { pixels, ...neighborsFor(width, height), toSymbol: list => asSymbol(list.map(i => [i % width, Math.floor(i / width)])) };
}

// What the color of the button encloses, for each of its largest areas
function enclosedSymbols({ pixels, sides, around, toSymbol }) {
	const colors = Array.from(pixels, similar), done = new Set(), areas = [], symbols = [];
	colors.forEach((color, i) => {
		if (done.has(i)) return;
		const area = spread(i, sides, n => colors[n] === color);
		for (const n of area) done.add(n);
		areas.push({ area, color });
	});
	for (const { area, color } of areas.slice(1).sort((a, b) => b.area.size - a.area.size).slice(0, 6)) {
		const outside = spread(0, around, n => !area.has(n));
		const inside = [...colors.keys()].filter(i => !outside.has(i) && !area.has(i) && colors[i] !== color);
		const isHole = color && inside.every(i => !colors[i]);
		if (inside.length < 2 || inside.length > area.size * (isHole ? .5 : 1.6)) continue;
		const symbol = toSymbol(inside);
		if (inside.length <= area.size || symbol.width === symbol.height && isBlock(symbol)) symbols.push(symbol);
	}
	return symbols;
}

// What has another color than most of the button. Lines along its edge are light and shadow, and not letters.
function coloredSymbols({ pixels, sides, around, toSymbol }) {
	const ink = [...pixels.keys()].filter(i => isInk(pixels[i])), outside = spread(0, sides, i => !isInk(pixels[i]));
	const edge = new Set(ink.filter(i => sides[i].some(n => outside.has(n)))), inner = ink.filter(i => !edge.has(i)), symbols = [];
	const add = test => {
		const all = new Set(inner.filter(test)), letters = [];
		while (all.size) {
			const [first] = all, part = spread(first, around, i => all.has(i));
			let atEdge = 0;
			for (const i of part) { all.delete(i); atEdge += sides[i].some(n => edge.has(n)); }
			if (atEdge < part.size / 2) letters.push(...part);
		}
		if (letters.length > 3) symbols.push(toSymbol(letters));
	};
	if (inner.length > 12) {
		const body = most(inner.map(i => pixels[i])), counts = new Map(), differences = new Map();
		for (const i of inner) {                                     // below 0 for a darker color
			const color = pixels[i], [r, g, b] = [red, green, blue].map(part => Math.abs(part(color) - part(body)));
			differences.set(i, (r + g + b) * (brightness(color) > brightness(body) ? 1 : -1));
		}
		for (const least of [30, 90, 200]) {
			add(i => Math.abs(differences.get(i)) > least);
			add(i => differences.get(i) > least);
			add(i => differences.get(i) < -least);
		}
		for (const i of inner) counts.set(similar(pixels[i]), (counts.get(similar(pixels[i])) || 0) + 1);
		for (const [color] of [...counts].sort((a, b) => b[1] - a[1]).slice(1, 6)) add(i => similar(pixels[i]) === color);
	}
	const whole = ink.length > 3 && toSymbol(ink);                 // letters without a button around them
	if (whole && ink.length < whole.width * whole.height * .8) symbols.push(whole);
	return symbols;
}

// ---- Comparing with known shapes ----

const countBits = number => { let count = 0; for (; number; number &= number - 1) ++count; return count; };
const columnsOf = rows => Array.from(rows[0], (_, x) => rows.reduce((bits, row, y) => row[x] === "#" ? bits | 1 << y : bits, 0));
const stretch = (rows, width, height) => Array.from({ length: height }, (_, y) =>
	Array.from({ length: width }, (_, x) => rows[Math.floor((y + .5) * rows.length / height)][Math.floor((x + .5) * rows[0].length / width)]).join(""));

// Bold letters: each line one pixel thicker, as long as the gaps stay open
const parts = rows => rows.map(row => row.split(/\.+/).filter(Boolean).length).join();
const bold = rows => rows.map(row => [...row + "."].map((dot, x) => dot === "#" || row[x - 1] === "#" ? "#" : ".").join(""));

// The shapes of each letter for a height: { columns, ink }. Letters of about the same height are stretched, but count a little less.
const shapesForHeight = new Map();
function shapesFor(height, below) {
	const id = height + " " + below;
	if (shapesForHeight.has(id)) return shapesForHeight.get(id);
	const found = {}, known = new Set();
	const add = (letter, rows, less) => {
		const key = letter + rows.join("/");
		if (rows.length > height + below || known.has(key)) return;
		known.add(key);
		const columns = columnsOf(rows);
		(found[letter] ||= []).push({ columns, ink: columns.reduce((sum, bits) => sum + countBits(bits), 0), less });
	};
	const others = height > 10 ? [height - 1, height + 1, 13, 10, 9, 7] : height > 5 ? [height - 1, height + 1] : [];
	for (const from of [height, ...others])
		for (const [letter, shapes] of Object.entries(letterShapes[from] || {}))
			for (const shape of shapes) {
				const rows = shape.split("/");
				if (from === height) {
					add(letter, rows, 0);
					if (height > 4 && letter < "a" && parts(bold(rows)) === parts(rows)) add(letter, bold(rows), .5);
				}
				else if (rows.length === from) add(letter, stretch(rows, Math.max(1, Math.round(rows[0].length * (height > 10 ? height / from : 1))), height), 1);
			}
	shapesForHeight.set(id, found);
	return found;
}

// How much the symbol looks like the word, from 0 to 1. Each letter may have any of its shapes, with up to 3 empty columns after it.
function compareWord(word, columns, ink, shapes, least) {
	const most = (1 - least) * ink * 2 + 1, width = columns.length;      // more wrong pixels than this are too many
	let ends = new Map([[0, { wrong: 0, ink: 0 }]]);                      // by the column where the next letter starts
	for (let i = 0; i < word.length; ++i) {
		const next = new Map(), isLast = i === word.length - 1;
		for (const [start, before] of ends)
			for (const shape of shapes[word[i]] || []) {
				const end = start + shape.columns.length;
				if (end > width || isLast && end !== width) continue;
				let wrong = before.wrong + shape.less * .5;
				for (let x = start; x < end && wrong <= most; ++x) wrong += countBits(columns[x] ^ shape.columns[x - start]);
				for (let gap = 0; gap < 4 && wrong <= most; ++gap) {
					const old = next.get(end + gap);
					if (!old || wrong < old.wrong) next.set(end + gap, { wrong, ink: before.ink + shape.ink });
					if (isLast || end + gap >= width) break;
					wrong += countBits(columns[end + gap]);
				}
			}
		ends = next;
		if (!ends.size) return 0;
	}
	const end = ends.get(width);
	return end ? Math.max(0, 1 - end.wrong / (end.ink + ink)) : 0;
}

const letters = [..."ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"], capital = word => word[0].toUpperCase() + word.slice(1);
const wordForms = knownWords.flatMap(word => [[word.toUpperCase(), word], ...word.length > 2 ? [[capital(word), word]] : []]);

// [name, score] of all letters and words that look like the symbol
function readLetters({ rows, width, height }) {
	const found = new Map();
	const columns = columnsOf(rows), ink = columns.reduce((sum, bits) => sum + countBits(bits), 0);
	const compare = (word, name, below) => {
		const score = compareWord(word, columns, ink, shapesFor(height - below, below), .75) - (name === "ps" ? .05 : 0);
		if (score > (found.get(name) || 0)) found.set(name, score);
	};
	if (height < 3 || height > 30 || width > height * 12 || ink > width * height * .87 && ink > 20) return [];
	if (width <= height * 1.7) for (const letter of letters) compare(letter, letter.toLowerCase(), 0);
	if (width >= height * .6) {
		for (const [form, name] of wordForms) {
			if (width < (form.length - 1) * Math.max(2, height * .3)) continue;
			compare(form, name, 0);
			if (height > 6 && /[gpy]/.test(form)) for (const below of [1, 2, 3]) if (height - below > 4) compare(form, name, below);
		}
	}
	return [...found];
}

// ---- Signs ----

const turnLeft = rows => Array.from(rows[0], (_, x) => rows.map(row => row[row.length - 1 - x]).join(""));

function readArrow({ rows }) {
	for (const direction of ["up", "right", "down", "left"]) {
		const widths = rows.map(row => row.replace(/^\.+|\.+$/g, ""));
		const even = rows.every(row => row === [...row].reverse().join(""));
		const widest = Math.max(...widths.map(w => w.length)), at = widths.findIndex(w => w.length === widest);
		if (even && widest > 2 && widths[0].length <= 2 && !widths.some(w => w.includes("."))
			&& widths.slice(0, at + 1).every((w, i) => !i || w.length >= widths[i - 1].length) && new Set(widths.slice(0, at + 1).map(w => w.length)).size > at / 2 && widths.slice(at + 1).filter(w => w.length < widest).every((w, _, stem) => w.length === stem[0].length))
			return direction;
		rows = turnLeft(rows);
	}
	return "";
}

// The signs on a PlayStation controller, drawn with lines
function readPlaystationSign({ rows, width, height }) {
	if (Math.min(width, height) < 4) return "";
	const round = Math.abs(width - height) < 2;
	const flipX = rows.every(row => row === [...row].reverse().join("")), flipY = [...rows].reverse().join("/") === rows.join("/");
	const column = x => rows.map(row => row[x]).join("");
	const middle = text => text.slice(text.length - 1 >> 1, (text.length >> 1) + 1);
	const [top, left, bottom, center] = [rows[0], column(0), rows[height - 1], middle(rows[height >> 1])];
	const full = text => !text.includes("."), empty = text => !text.includes("#");
	if (!flipX) return "";
	if (round && flipY && full(top) && full(left) && empty(center)) return "square";
	if (round && flipY && top[0] === "." && full(middle(top)) && full(middle(left)) && empty(center)) return "circle";
	if (round && flipY && top[0] === "#" && empty(middle(top)) && empty(middle(left)) && full(center)) return "cross";
	const starts = rows.map(row => row.indexOf("#")), hollow = rows.slice(1, -1).some(row => empty(middle(row)));
	if (full(bottom) && width <= height * 2 && starts[0] >= (width - 1 >> 1) - 1 && hollow && starts.every((start, y) => !y || start <= starts[y - 1])) return "triangle";
	return "";
}

// Signs that look different on each sheet are compared with a few drawings
function similarSigns({ rows, width, height }) {
	const found = new Map();
	if (Math.min(width, height) < 3 || width * height < 15 || isBlock({ rows })) return [];
	for (const [name, shapes] of Object.entries(signShapes))
		for (const shape of shapes) {
			const other = shape.split("/");
			if (Math.abs(other.length - height) > Math.max(1, height * .3) || Math.abs(other[0].length - width) > Math.max(1, width * .3)) continue;
			const fitted = columnsOf(stretch(other, width, height)), columns = columnsOf(rows), exact = other.length === height && other[0].length === width;
			let wrong = exact ? 0 : 1, ink = 0;
			columns.forEach((bits, x) => { wrong += countBits(bits ^ fitted[x]); ink += countBits(bits) + countBits(fitted[x]); });
			const score = 1 - wrong / ink;
			if (score > .8 && score > (found.get(name) || 0)) found.set(name, score);
		}
	return [...found];
}

// The shape of the button itself, or of a large plain sign
function readShape({ rows, width, height }, { height: cellHeight, cells }) {
	const same = other => other.join("/") === rows.join("/"), even = same([...rows].reverse()) && same(rows.map(row => [...row].reverse().join(""))), dots = rows.join("").split("#").length - 1;
	const third = Math.max(1, Math.floor(Math.min(width, height) / 4));
	const corner = rows.slice(0, third).every(row => !row.slice(0, third).includes("#") && !row.slice(-third).includes("#"));
	const middle = rows[height >> 1], center = rows.map(row => row[width >> 1]).join("");
	if (cells > 1) return "space";
	if (width === height && width > 3 && isBlock({ rows })) return "square";
	if (width >= height * 2.2 && height <= cellHeight / 2 && dots >= width * height * .7) return "minus";
	if (even && corner && Math.abs(width - height) < 2 && width > 3 && dots < width * height * .8 && !middle.includes(".") && !center.includes(".")
		&& rows[0].replace(/\./g, "").length <= width / 2) return "plus";
	return "";
}

// ---- Everything together ----

const readSymbols = new Map();                                  // by key: many pictures have the same letters
function readSymbol(symbol) {
	if (readSymbols.has(symbol.key)) return readSymbols.get(symbol.key);
	const found = new Map();
	const add = (name, score) => { if (name && score > (found.get(name) || 0)) found.set(name, score); };
	const { width, height, rows } = symbol, half = (_, i) => i % 2 === 0;
	const isDouble = height > 5 && width % 2 === 0 && height % 2 === 0 && rows.every((row, y) => row === rows[y - y % 2] && [...row].every((dot, x) => dot === row[x - x % 2]));
	if (isDouble) for (const [name, score] of readSymbol(asRows(rows.filter(half).map(row => [...row].filter(half).join(""))))) add(name, score);
	else if (!isBlock(symbol)) for (const [name, score] of readLetters(symbol)) add(name, score);
	else if (width === 1 && height > 3) add("i", .9);
	add(readPlaystationSign(symbol), 1);
	add(readArrow(symbol), width * height > 11 ? .99 : .93);
	for (const [name, score] of similarSigns(symbol)) add(name, score);
	const list = [...found].sort((a, b) => b[1] - a[1]).slice(0, 12);
	readSymbols.set(symbol.key, list);
	return list;
}
const asRows = rows => ({ width: rows[0].length, height: rows.length, rows, key: rows.join("/") });

// { symbol, options, usual }: the symbol on a picture that looks most like something known. usual is what the button encloses. A part of a letter can look like another
// one, so a larger symbol counts more.
const foundSymbols = new WeakMap();                              // it is asked often for the same picture
function findSymbol(picture) {
	if (foundSymbols.has(picture)) return foundSymbols.get(picture);
	const area = withEdge(picture), usual = enclosedSymbols(area), symbols = new Map([...usual, ...coloredSymbols(area)].map(symbol => [symbol.key, symbol]));
	const size = ({ width, height }) => width * height, largest = Math.max(...[...symbols.values()].map(size));
	let best = { symbol: usual[0], usual: usual[0], options: [], value: .75 };
	for (const symbol of symbols.values()) {
		const options = readSymbol(symbol), value = options.length ? options[0][1] - .2 * (1 - size(symbol) / largest) + (symbol === usual[0] ? .02 : 0) : 0;
		if (value > best.value) best = { symbol, usual: usual[0], options, value };
	}
	foundSymbols.set(picture, best);
	return best;
}

const outlineOf = picture => {
	const points = [];
	picture.pixels.forEach((color, i) => isInk(color) && points.push([i % picture.width, Math.floor(i / picture.width)]));
	return asSymbol(points);
};

// { key, options }: what can stand on the button, with a score from 0 to 1, best first. key is the same for the same letters.
function readButton(picture) {
	const whole = outlineOf(picture), shape = readShape(whole, picture);
	const { symbol, usual, options } = findSymbol(picture), key = symbol ? symbol.key : "whole " + whole.key;
	if (shape === "plus") return { key: "whole " + whole.key, options: [["dpad", .92]] };
	if (usual && readShape(usual, picture) === "square") return { key: usual.key, options: [["square", .92]] };      // not the line around it
	const name = symbol && readShape(symbol, picture) || shape;
	return { key, options: options.length || !name ? options : [[name, .87]] };
}
