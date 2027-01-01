// What buttons are called. The same button has two names: what is printed on it, such as "cross" or "esc", and a standard name,
// which is the same on all controllers, such as "bottom" or "escape".

const gamepadNames = ["bottom", "right", "left", "top", "start", "back", "dpad_up", "dpad_down", "dpad_left", "dpad_right", "left_shoulder", "right_shoulder", "left_trigger", "right_trigger",
	"left_stick_up", "left_stick_down", "left_stick_left", "left_stick_right", "left_stick_click", "right_stick_up", "right_stick_down", "right_stick_left", "right_stick_right", "right_stick_click"];
const keyboardNames = ["arrow_up", "arrow_down", "arrow_left", "arrow_right", "space", "enter", "shift", "ctrl", "alt", "tab", "backspace", "insert", "delete", "escape", "mouse_left", "mouse_right", "mouse_middle",
	..."abcdefghijklmnopqrstuvwxyz0123456789", ...[..."0123456789"].map(digit => "numpad_" + digit)];

// The standard names of what is printed. What is not here keeps its name.
const sharedStandard = {
	l1: "left_shoulder", lb: "left_shoulder", r1: "right_shoulder", rb: "right_shoulder", l2: "left_trigger", lt: "left_trigger", zl: "left_trigger",
	r2: "right_trigger", rt: "right_trigger", zr: "right_trigger", l3: "left_stick_click", ls: "left_stick_click", r3: "right_stick_click", rs: "right_stick_click",
	back: "back", select: "back", view: "back", create: "back", minus: "back", start: "start", options: "start", menu: "start", plus: "start", ps: "home",
	"dpad top": "dpad_up", "dpad bottom": "dpad_down",
};
const arrowNames = start => ({ up: start + "_up", down: start + "_down", left: start + "_left", right: start + "_right" });
const keyboardStandard = { ...arrowNames("arrow"), esc: "escape", ins: "insert", del: "delete", return: "enter", control: "ctrl", back: "backspace", lmb: "mouse_left", rmb: "mouse_right", mmb: "mouse_middle" };
const pads = {
	xbox: { title: "Xbox", standard: { ...sharedStandard, a: "bottom", b: "right", x: "left", y: "top" }, signs: ["lb", "rb", "lt", "rt"], examples: ["a", "y", "lb", "lt"] },
	playstation: { title: "PlayStation", standard: { ...sharedStandard, cross: "bottom", circle: "right", square: "left", triangle: "top", share: "back" }, signs: ["l1", "r1", "l2", "r2", "l3", "r3", "triangle", "square"], examples: ["cross", "triangle", "l1", "l2"] },
	nintendo: { title: "Nintendo", standard: { ...sharedStandard, b: "bottom", a: "right", y: "left", x: "top", l: "left_shoulder", r: "right_shoulder" }, signs: ["zl", "zr", "sl", "sr"], examples: ["b", "x", "l", "zl"] },
	keyboard: { title: "Keyboard and mouse", standard: keyboardStandard, signs: [], examples: ["a", "esc", "mouse left"] },
};
const descriptions = {
	lt: "Left trigger", rt: "Right trigger", lb: "Left button", rb: "Right button", zl: "Left trigger", zr: "Right trigger",
	l1: "Left button", r1: "Right button", l2: "Left trigger", r2: "Right trigger", l3: "Left stick", r3: "Right stick", ls: "Left stick", rs: "Right stick",
};
const mouseSigns = ["mouse", "mouse left", "mouse right", "mouse middle"], dpadSigns = ["dpad", "dpad none", "dpad all", "dpad top", "dpad bottom", "dpad left", "dpad right"];

// The name of a sign. naming is "printed" or "standard". On a sheet that is not from one controller, only signs that mean the same
// on all of them get their standard name. hasLitDpad: the sheet also has a dpad with lit parts, so the arrows are something else.
function nameFor(sign, naming, pad, hasLitDpad) {
	if (naming !== "standard") return sign;
	const standard = pads[pad] ? pads[pad].standard : { ...keyboardStandard, ...sharedStandard };
	const arrows = arrowNames(pad === "keyboard" || pad === "mixed" || hasLitDpad ? "arrow" : "dpad");
	const isKnown = /^(dpad|mouse|numpad|left stick|right stick)\b/.test(sign);
	return arrows[sign.toLowerCase()] || standard[sign.toLowerCase()] || (isKnown ? sign.replaceAll(" ", "_") : sign);
}

// The sign for a name that the user typed: "bottom" is "a" on an Xbox controller. Other names stay as they are.
function signFor(name, naming, pad, hasLitDpad) {
	const all = [...pads[pad]?.signs || [], ...Object.keys(arrowNames("")), ...Object.keys(pads[pad]?.standard || sharedStandard), ...dpadSigns, ...mouseSigns];
	return naming === "standard" && all.find(sign => nameFor(sign, naming, pad, hasLitDpad) === name.toLowerCase()) || name;
}

// The names to choose from in the fields
function namesToChoose(naming, pad) {
	const isKeyboard = pad === "keyboard";
	if (naming === "standard") return isKeyboard ? keyboardNames : pads[pad] ? gamepadNames : [...gamepadNames, ...keyboardNames];
	if (isKeyboard) return [...letters.map(letter => letter.toLowerCase()), ...keyboardWords, ...mouseSigns, ...[..."0123456789"].map(digit => "numpad " + digit)];
	const all = pads[pad] ? pads[pad].standard : { ...pads.xbox.standard, ...pads.playstation.standard, ...pads.nintendo.standard };
	return [...new Set([...Object.keys(all), "up", "down", "left", "right", "home", ...dpadSigns])];
}

// ---- The order in a style ----

const sides = ["up", "down", "left", "right"];
const gamepadSections = [
	["D-pad", ["dpad", "dpad_none", "dpad_all", ...sides.map(side => "dpad_" + side), "dpad_middle"]],
	["Buttons on the right", ["top", "left", "right", "bottom"]],
	["Shoulders and triggers", ["left_shoulder", "right_shoulder", "left_trigger", "right_trigger", "sl", "sr"]],
	["Sticks", ["left_stick", "right_stick"].flatMap(stick => [stick, ...[...sides, "click"].map(what => stick + "_" + what)])],
	["Menu buttons", ["back", "start", "home", "capture"]],
];
const keyboardSections = [
	["Letters", [..."abcdefghijklmnopqrstuvwxyz"]],
	["Numbers", [..."0123456789"]],
	["Numpad", [..."0123456789"].map(digit => "numpad_" + digit)],
	["Arrows", sides.map(side => "arrow_" + side)],
	["Special keys", ["escape", "tab", "caps", "shift", "ctrl", "alt", "option", "cmd", "win", "fn", "menu", "space", "enter", "backspace", "insert", "delete", "home", "end", "pgup", "pgdn", "print", "prtsc", "scroll", "pause", "break", "num"]],
	["Function keys", Array.from({ length: 12 }, (_, i) => "f" + (i + 1))],
	["Mouse", ["mouse", "mouse_left", "mouse_middle", "mouse_right"]],
];

// Puts things with a name in their sections: [{ title, items }], without the empty ones. Unknown names come last, by the alphabet.
function sortInSections(items, naming, pad, hasLitDpad) {
	const sections = pad === "keyboard" ? [...keyboardSections, ...gamepadSections] : [...gamepadSections, ...keyboardSections];
	const placeOf = name => {
		const standard = naming === "standard" ? name : nameFor(name, "standard", pad, hasLitDpad);
		for (const key of [standard.toLowerCase(), standard.toLowerCase().replace(/ \d+$/, "")]) {      // "a 2" is next to "a"
			const section = sections.findIndex(([, names]) => names.includes(key));
			if (section >= 0) return [section, sections[section][1].indexOf(key)];
		}
		return [sections.length, 0];
	};
	const places = new Map(items.map(item => [item, placeOf(item.name)]));
	const sorted = [...items].sort((a, b) => places.get(a)[1] - places.get(b)[1] || a.name.localeCompare(b.name, "en", { numeric: true }));
	return [...sections, ["Others"]].map(([title], i) => ({ title, items: sorted.filter(item => places.get(item)[0] === i) })).filter(({ items }) => items.length);
}

// ---- Which controller it is ----

const isLetter = name => /^[a-z0-9]$/.test(name);
const keyboardOnly = name => isLetter(name) && !"abxylroz01".includes(name) || /^f\d+$|^(esc|tab|caps|shift|ctrl|alt|enter|space|del|pgup|pgdn|ins|lmb|rmb|mmb)$/.test(name);

// readings: the options of each picture. The result is a key of pads, "mixed" for a sheet with several controllers, or "other".
function findPad(readings) {
	const names = new Set(readings.flatMap(({ options }) => options.filter(([, score]) => score > .93 && score > options[0][1] - .005).map(([name]) => name)));
	const count = test => [...names].filter(test).length;
	const counts = { keyboard: count(keyboardOnly) / 3 + count(name => mouseSigns.includes(name)) };
	for (const pad of ["xbox", "playstation", "nintendo"]) counts[pad] = count(name => pads[pad].signs.includes(name));
	const [first, second] = Object.entries(counts).sort((a, b) => b[1] - a[1]);
	if (second[1] >= 3) return "mixed";
	if (first[1] >= 1) return first[0];
	return ["a", "b", "x", "y"].every(name => names.has(name)) ? "xbox" : "other";
}

const dpadKeys = ["up", "down", "left", "right", "dpad", "home"];

// What can't be on this controller is less likely, and what looks the same gets the name that it has there
function fitToPad(options, pad) {
	const known = new Set([...dpadKeys, ...pad === "keyboard" ? [...letters.map(letter => letter.toLowerCase()), ...keyboardWords, ...Object.keys(keyboardStandard)] : pads[pad] ? [...Object.keys(pads[pad].standard), ...pads[pad].signs, "share", "capture"] : []]);
	if (options[0]?.[1] > 1) return pad === "playstation" ? options.map(([name, score]) => [{ x: "cross", o: "circle" }[name] || name, score]) : options;      // the user named it
	const scores = new Map(options), alike = { cross: "x", x: "cross", circle: "o", triangle: "up" };
	for (const [name, score] of options) if (alike[name] && !(scores.get(alike[name]) > score - .01)) scores.set(alike[name], score - .01);
	for (const [name, score] of scores) {
		const fits = pads[pad] ? known.has(name) : name !== "cross" && name !== "circle";
		scores.set(name, score - (fits ? 0 : .08));
	}
	return [...scores].sort((a, b) => b[1] - a[1]);
}

// ---- What the neighbors tell ----

const sequences = ["abcdefghijklmnopqrstuvwxyz", "1234567890", "0123456789", "qwertyuiop", "asdfghjkl", "zxcvbnm", "qwertzuiop", "yxcvbnm", "azertyuiop", "qsdfghjklm", "wxcvbn"].map(text => [...text]);
sequences.push(Array.from({ length: 12 }, (_, i) => "f" + (i + 1)));

// On a keyboard, 8 and 0 with something round between them mean 9. list: the buttons in their order, { name, sure, options }
function useSequences(list) {
	const at = (i, steps) => list[i + steps]?.name;
	list.forEach((button, i) => {
		const votes = new Map();
		for (const sequence of sequences) {
			const index = name => name ? sequence.indexOf(name) : -1;
			for (const [one, two, step] of [[-1, 1, 0], [-1, -2, 0], [1, 2, 0]]) {
				const a = index(at(i, one)), b = index(at(i, two));
				if (a >= 0 && b >= 0 && b - a === two - one && sequence[a - one]) votes.set(sequence[a - one], (votes.get(sequence[a - one]) || 0) + (one * two < 0 ? 2 : 1));
			}
		}
		for (const [name, count] of [...votes].sort((a, b) => b[1] - a[1])) {
			const score = button.options.find(option => option[0] === name)?.[1] || 0, best = button.options[0]?.[1] || .84;
			if (best > 1 || score < best - .12 && (count < 2 || button.name)) continue;
			button.name = name;
			button.sure = score > .84;
			return;
		}
	});
}
