// Finds pictures that only make sense together: a dpad with another part lit up each time, a stick that points to all sides, the
// mouse with one of its buttons lit up, and the numbers of the numpad.

// Where some pixels are in a picture: "left", "right", "top", "bottom" or "middle"
function sideOf(pixels, { width, height }) {
	const x = average(pixels.map(i => i % width)) - (width - 1) / 2, y = average(pixels.map(i => Math.floor(i / width))) - (height - 1) / 2;
	if (Math.max(Math.abs(x), Math.abs(y)) < width / 12) return "middle";
	return Math.abs(x) > Math.abs(y) ? x < 0 ? "left" : "right" : y < 0 ? "top" : "bottom";
}

// What pictures of the same size have in common, and the pixels in which each is different
function compareAll(pictures) {
	const base = { ...pictures[0], pixels: pictures[0].pixels.map((_, i) => most(pictures.map(picture => picture.pixels[i]))) };
	return { base, parts: pictures.map(({ pixels }) => [...pixels.keys()].filter(i => pixels[i] !== base.pixels[i])) };
}

// Pictures of the same shape in which each time another part has other colors, such as four buttons with one lit up.
// The result has a name for each picture, such as "dpad left".
function findLitParts(pictures) {
	const [first] = pictures;
	if (pictures.length < 3 || !pictures.every(picture => sameShape(picture, first))) return null;
	const { parts } = compareAll(pictures);
	const separate = (a, b) => a.length && b.length && !a.some(i => b.includes(i));
	if (!parts.some(a => parts.some(b => parts.some(c => separate(a, b) && separate(b, c) && separate(a, c))))) return null;
	const names = parts.map(part => {
		if (!part.length) return "none";
		const side = sideOf(part, first);
		return side === "middle" && part.length > inkOf(first) / 4 ? "all" : side;
	});
	return new Set(names.filter(name => /left|right|top|bottom/.test(name))).size > 2 ? names.map(name => "dpad " + name) : null;
}

// ---- Sticks ----

const stickLetters = { l: "left stick", ls: "left stick", l3: "left stick", r: "right stick", rs: "right stick", r3: "right stick" };
const stickSides = { left: "left", right: "right", top: "up", bottom: "down" };

// Four pictures next to or below each other with the same L or R, and an arrow or light on another side each time.
// The result has the sign of each picture, by picture.
function findSticks(table) {
	const found = new Map(), all = table.flat().filter(Boolean);
	const columns = Array.from({ length: Math.max(0, ...table.map(row => row.length)) }, (_, c) => table.map(row => row[c]));
	for (const line of [...table, ...columns])
		for (let i = 0; i + 4 <= line.length; ++i) {
			const pictures = [0, 1, 2, 3].map(n => line[i + n]);
			if (!pictures.every(picture => picture?.cells === 1)) continue;
			const { base, parts } = compareAll(pictures), ink = inkOf(base);
			if (parts.some(part => !part.length || part.length > ink / 3)) continue;
			const sides = parts.map(part => sideOf(part, base));
			if (new Set(sides).size < 4 || sides.includes("middle")) continue;
			const stick = stickLetters[readButton(base).options[0]?.[0]];
			if (!stick) continue;
			pictures.forEach((picture, n) => found.set(picture, stick + " " + stickSides[sides[n]]));
			for (const picture of all) if (!found.has(picture) && samePicture(picture, base)) found.set(picture, stick);
		}
	return found;
}

// ---- The mouse ----

// The left and the right button of a mouse are mirrored: the upper left part of one looks like the upper right part of the other.
// Pictures of the same mouse with something else in the middle of the upper part have the wheel lit up.
function findMouse(table) {
	const found = new Map();
	const mice = table.flat().filter(picture => picture && picture.cells === 1).map(asMouse).filter(Boolean);
	const countDifferent = (a, b, places) => places.filter(([x, y]) => a.at(x, y) !== b.at(x, y)).length;
	for (const left of mice)
		for (const right of mice) {
			const { width, height } = left, half = Math.floor(width / 2), top = Math.floor(height * .6);
			if (left === right || width !== right.width || height !== right.height) continue;
			const mirrored = { at: (x, y) => right.at(width - 1 - x, y) }, places = [];
			for (let y = 0; y < height; ++y) for (let x = 0; x < width; ++x) places.push([x, y]);
			const upper = places.filter(([x, y]) => x < half && y < top), lit = upper.filter(([x, y]) => left.at(x, y) !== right.at(x, y));
			const below = places.filter(([x, y]) => y >= top && left.at(x, y) !== right.at(x, y));
			if (lit.length < upper.length * .3 || Math.max(below.length, countDifferent(left, mirrored, places)) > lit.length / 3) continue;
			// the lit button has a color that the lower part doesn't have
			const lower = new Set(places.filter(([, y]) => y >= top + 1).map(([x, y]) => left.at(x, y))), isLit = mouse => lit.filter(([x, y]) => !lower.has(mouse.at(x, y))).length;
			if (isLit(left) <= isLit(right)) continue;
			found.set(left.picture, "mouse left").set(right.picture, "mouse right");
			const dark = { at: (x, y) => x < half ? right.at(x, y) : left.at(x, y) };
			const outer = places.filter(([x]) => Math.abs(x - (width - 1) / 2) > width / 5), inner = places.filter(([x, y]) => y < top && Math.abs(x - (width - 1) / 2) <= width / 5);
			for (const mouse of mice) {
				if (found.has(mouse.picture) || mouse.width !== width || mouse.height !== height || countDifferent(mouse, dark, outer) > lit.length / 3) continue;
				const changed = inner.filter(([x, y]) => mouse.at(x, y) !== dark.at(x, y)).length;
				found.set(mouse.picture, changed > 1 ? "mouse middle" : "mouse");
			}
		}
	return found;
}

// A picture without its empty edges, if it can be a mouse: higher than wide, with round corners and the same shape on both sides
function asMouse(picture) {
	const ink = outlineOf(picture), { width, height, rows } = ink;
	if (width < 6 || height < width * 1.1 || height > width * 2.2 || rows[0][0] === "#" || rows[height - 1][0] === "#") return null;
	if (rows.some(row => [...row].reverse().join("") !== row)) return null;
	const first = picture.pixels.findIndex(isInk), top = Math.floor(first / picture.width);
	let left = picture.width;
	picture.pixels.forEach((color, i) => { if (isInk(color)) left = Math.min(left, i % picture.width); });
	return { picture, width, height, at: (x, y) => picture.pixels[(top + y) * picture.width + left + x] };
}

// ---- Keys with an arrow ----

// Backspace, Shift and Tab are often drawn as an arrow. When there are two arrows to the same side, the one that is farther from the
// other arrow keys is such a key. buttons: all of them, in their order
function nameArrowKeys(buttons) {
	const at = name => buttons.flatMap((button, i) => button.name === name ? [i] : []);
	for (const [arrow, key] of [["left", "backspace"], ["up", "shift"], ["right", "tab"]]) {
		const places = at(arrow), others = ["up", "down", "left", "right"].filter(name => name !== arrow).map(at);
		if (places.length !== 2 || others.some(list => !list.length) || at(key).length) continue;
		const distance = i => others.reduce((sum, list) => sum + Math.min(...list.map(other => Math.abs(other - i))), 0);
		const [first, second] = places;
		Object.assign(buttons[distance(first) > distance(second) ? first : second], { name: key, sure: false });
	}
}

// ---- The numpad ----

// 7 8 9 above 4 5 6 above 1 2 3, on a sheet that has the numbers in another place too. at(row, column) is the button there.
function nameNumpad(at, rowCount, columnCount) {
	const layout = ["789", "456", "123"].map(row => [...row]);
	for (let r = 0; r + 3 <= rowCount; ++r)
		for (let c = 0; c + 3 <= columnCount; ++c) {
			const keys = layout.flatMap((row, y) => row.map((digit, x) => ({ digit, button: at(r + y, c + x) })));
			const right = keys.filter(({ digit, button }) => button?.name === digit);
			if (right.length < 7 || keys.some(({ digit, button }) => !button || button.sure && button.name !== digit)) continue;
			const own = new Set(keys.map(({ button }) => button));
			let isElsewhere = false;
			for (let y = 0; y < rowCount; ++y) for (let x = 0; x < columnCount; ++x) isElsewhere ||= !own.has(at(y, x)) && /^[2-9]$/.test(at(y, x)?.name);
			if (!isElsewhere) continue;
			const zero = [0, 1, 2].map(x => at(r + 3, c + x)).find(button => button?.name === "0" || button?.name === "o");
			for (const { digit, button } of [...keys, ...zero ? [{ digit: "0", button: zero }] : []]) button.name = "numpad " + digit;
		}
}
