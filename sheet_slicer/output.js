// Turns the choices of the user into folders with pictures, and writes .gif and .zip files.

const fileName = text => text.replace(/[\\/:*?"<>|\x00-\x1f]/g, "-").replace(/[. ]+$/, "").trim();

// The styles, such as "dark": { name, pictures: { name, frames } }, where each frame is a place { row, column }.
// The one with the most buttons comes first. Pictures without a name are left out. edited has the styles that the user changed
// by hand: { base, name, pictures }. They take the place of the style with the name in base.
function planStyles(table, { rows, columns, cells, edited = [] }, animations) {
	const styles = new Map();
	const isUsed = (r, c) => table[r][c] && !cells[r + "," + c]?.skip;
	const add = (words, name, frames) => {
		name = fileName(name);
		if (!frames.length || !name) return;
		const style = fileName(words.filter(Boolean).join(" ")) || "standard";
		for (let i = 1; ; ++i) {                                 // the same button twice: the second one gets a style of its own
			const place = i === 1 ? style : style + " " + i, key = place.toLowerCase();
			if (!styles.has(key)) styles.set(key, { name: place, pictures: [] });
			const { pictures } = styles.get(key);
			if (pictures.some(picture => picture.name.toLowerCase() === name.toLowerCase())) continue;
			pictures.push({ name, frames });
			return;
		}
	};
	const groups = [];                                         // the columns of each version
	columns.forEach((column, c) => {
		if (column.skip) return;
		if (animations && column.frame && groups.length) groups.at(-1).push(c); else groups.push([c]);
	});
	const parents = rows.map((row, r) => row && !row.skip && animations && row.frame ? rowBefore(rows, r, table, cells) : -1);
	rows.forEach((row, r) => {
		if (!row || row.skip || parents[r] >= 0) return;
		const rowGroup = [r, ...parents.flatMap((parent, other) => parent === r ? [other] : [])];
		const framesOf = group => rowGroup.flatMap(row => group.filter(c => isUsed(row, c)).map(column => ({ row, column })));
		if (row.kind === "many")
			table[r].forEach((picture, c) => { if (picture) add([row.version], cells[r + "," + c]?.name || "", framesOf([c])); });
		else
			for (const group of groups) {
				const places = framesOf(group), own = places.length && cells[places[0].row + "," + places[0].column]?.name;
				const frames = [], others = [];                   // others: in the place of a next picture, but for this button it is not one
				for (const place of places) {
					const before = frames.at(-1), picture = table[place.row][place.column], last = before && table[before.row][before.column];
					if (!before || columns[place.column].byHand || rows[place.row].byHand || isNextFrame(last, picture)) frames.push(place);
					else if (!samePicture(last, picture)) others.push(place);
				}
				add([row.version, columns[group[0]].version], own || row.name, frames);
				for (const { row: r, column } of others) add([rows[r].version, columns[column].version], own || row.name, [{ row: r, column }]);
			}
	});
	const found = [...styles.values()].sort((a, b) => b.pictures.length - a.pictures.length || a.name.split(" ").length - b.name.split(" ").length);
	const all = found.map(style => edited.find(own => own.base === style.name) || { ...style, base: style.name });
	return [...all, ...edited.filter(own => !all.includes(own))];
}

// The pixels of a picture. Its empty edges go, by the same amount in all its frames, so that nothing jumps.
function framesOf(picture, table, trim) {
	const frames = picture.frames.map(({ row, column }) => table[row][column]);
	const width = Math.max(...frames.map(frame => frame.width)), height = Math.max(...frames.map(frame => frame.height));
	let left = trim ? width : 0, top = trim ? height : 0, right = trim ? 0 : width, bottom = trim ? 0 : height;
	if (trim)
		for (const frame of frames)
			frame.pixels.forEach((color, i) => {
				if (!(color >>> 24)) return;
				const x = i % frame.width, y = Math.floor(i / frame.width);
				left = Math.min(left, x); right = Math.max(right, x + 1);
				top = Math.min(top, y); bottom = Math.max(bottom, y + 1);
			});
	return frames.map(frame => cutOut(frame, left, top, right - left, bottom - top));
}

// ---- Files ----

const joinBytes = parts => {
	const all = new Uint8Array(parts.reduce((sum, part) => sum + part.length, 0));
	let at = 0;
	for (const part of parts) { all.set(part, at); at += part.length; }
	return all;
};
const short = value => [value & 255, value >> 8 & 255], long = value => [...short(value), ...short(value >>> 16)];

// An animated picture that repeats for ever. duration is in hundredths of a second.
function gif(frames, duration) {
	const { width, height } = frames[0];
	let numbers, colors, cut = 0;
	do {                                                       // number 0 is empty; 255 colors at most
		const mask = 0xff << cut++ & 0xff, all = mask | mask << 8 | mask << 16;
		numbers = new Map();
		colors = [0];
		for (const frame of frames)
			for (const color of frame.pixels)
				if (isInk(color) && !numbers.has(color & all)) { numbers.set(color & all, colors.length); colors.push(color); }
		numbers.of = color => isInk(color) ? numbers.get(color & all) : 0;
	} while (colors.length > 256);
	const bits = Math.max(2, Math.ceil(Math.log2(colors.length)));
	const palette = Array.from({ length: 1 << bits }, (_, i) => [red(colors[i]), green(colors[i]), blue(colors[i])]).flat();
	const parts = [[...new TextEncoder().encode("GIF89a"), ...short(width), ...short(height), 0xf0 | bits - 1, 0, 0], palette,
		[0x21, 0xff, 11, ...new TextEncoder().encode("NETSCAPE2.0"), 3, 1, 0, 0, 0]];
	for (const frame of frames) {
		parts.push([0x21, 0xf9, 4, 2 << 2 | 1, ...short(duration), 0, 0]);      // cleared before the next one
		parts.push([0x2c, 0, 0, 0, 0, ...short(width), ...short(height), 0, bits]);
		const data = pack(Array.from(frame.pixels, numbers.of), bits);
		for (let at = 0; at < data.length; at += 255) { const block = data.slice(at, at + 255); parts.push([block.length], block); }
		parts.push([0]);
	}
	return joinBytes([...parts, [0x3b]]);
}

// The compression of GIF files (LZW)
function pack(numbers, bits) {
	const clear = 1 << bits, end = clear + 1, bytes = [];
	let words, size, buffer = 0, used = 0;
	const write = code => {
		buffer |= code << used;
		used += size;
		while (used >= 8) { bytes.push(buffer & 255); buffer >>>= 8; used -= 8; }
	};
	const restart = () => { words = new Map(); size = bits + 1; };
	restart();
	write(clear);
	let word = numbers[0];
	for (const number of numbers.slice(1)) {
		const longer = word << 8 | number;                       // a known word and one more number
		if (words.has(longer)) { word = words.get(longer); continue; }
		write(word);
		const next = end + 1 + words.size;
		if (next < 4096) {
			words.set(longer, next);
			if (next === 1 << size) ++size;
		} else { write(clear); restart(); }
		word = number;
	}
	write(word);
	write(end);
	if (used) bytes.push(buffer & 255);
	return bytes;
}

const checkTable = Uint32Array.from({ length: 256 }, (_, value) => {
	for (let i = 0; i < 8; ++i) value = value & 1 ? value >>> 1 ^ 0xedb88320 : value >>> 1;
	return value;
});
const checkSum = bytes => ~bytes.reduce((sum, byte) => sum >>> 8 ^ checkTable[(sum ^ byte) & 255], ~0) >>> 0;

// files: { name, bytes }. The pictures are small and already compressed, so they are only stored.
function zip(files) {
	const parts = [], list = [];
	let at = 0;
	for (const { name, bytes } of files) {
		const path = new TextEncoder().encode(name), sum = checkSum(bytes);
		const facts = [20, 0, 0, 8, 0, 0, 0, 0, 0x21, 0, ...long(sum), ...long(bytes.length), ...long(bytes.length), ...short(path.length), 0, 0];
		const head = joinBytes([[0x50, 0x4b, 3, 4], facts, path]);
		list.push(joinBytes([[0x50, 0x4b, 1, 2, 20, 0], facts, [0, 0, 0, 0, 0, 0, 0, 0, 0, 0], long(at), path]));
		parts.push(head, bytes);
		at += head.length + bytes.length;
	}
	const directory = joinBytes(list);
	return joinBytes([...parts, directory, [0x50, 0x4b, 5, 6, 0, 0, 0, 0, ...short(files.length), ...short(files.length), ...long(directory.length), ...long(at), 0, 0]]);
}

if (typeof module !== "undefined") Object.assign(module.exports, { planStyles, framesOf, gif, zip });
