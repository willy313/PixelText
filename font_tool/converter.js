// Turns a font file into a .pixelfont file (docs/font-format.md). This part has no page code, so that it can be tested on its own.
'use strict';

const PixelFont = (() => {
	const magic = 'PXF1';
	const largestLetter = 256;      // pixels; the extension refuses larger letters
	const smallestSize = 4, largestSize = 100;

	// ---- What is in the font ----

	function nameEntry(font, key) {
		for (const platform of [font.names.windows, font.names.unicode, font.names.macintosh]) {
			const entry = platform && platform[key];
			if (entry) return entry.en || Object.values(entry)[0] || '';
		}
		return '';
	}

	function describe(font) {
		return {
			name: nameEntry(font, 'fullName') || nameEntry(font, 'fontFamily') || 'Font',
			copyright: nameEntry(font, 'copyright'),
			license: [nameEntry(font, 'license'), nameEntry(font, 'licenseURL')].filter(Boolean).join('\n'),
		};
	}

	const charactersOf = font => Object.keys(font.tables.cmap.glyphIndexMap).map(Number).filter(c => c >= 32).sort((a, b) => a - b);
	const glyphOf = (font, character) => font.glyphs.get(font.tables.cmap.glyphIndexMap[character]);

	// A pixel font is drawn on a grid. The pixel size is right when the corners of its letters lie on that grid.
	// `clean` is false when no size fits, so when it is not a pixel font.
	function findPixelSize(font) {
		const characters = charactersOf(font);
		const step = Math.max(1, Math.floor(characters.length / 400));
		const positions = [];
		for (let i = 0; i < characters.length; i += step)
			for (const point of glyphOf(font, characters[i]).path.commands)
				if (point.type !== 'Z') positions.push(point.x, point.y);

		for (let size = smallestSize; size <= largestSize && positions.length > 0; ++size) {
			const pixel = font.unitsPerEm / size;
			const tolerance = Number.isInteger(pixel) ? 0.01 : 1;     // fonts store whole numbers, so 62.5 becomes 62 or 63
			if (tolerance > pixel / 8) break;
			const onGrid = positions.filter(p => Math.abs(p - Math.round(p / pixel) * pixel) <= tolerance).length;
			if (onGrid >= positions.length * 0.99) return { size, clean: true };
		}
		return { size: 16, clean: false };
	}

	// ---- Outlines to pixels ----

	// The outline as straight edges, measured in pixels with y going up
	function edgesOf(path, pixel) {
		const edges = [];
		let start = null, last = null;
		const lineTo = (x, y) => {
			if (last[1] !== y) edges.push([last[0], last[1], x, y]);
			last = [x, y];
		};
		const curveTo = at => {
			const steps = 16;
			for (let i = 1; i <= steps; ++i) lineTo(...at(i / steps));
		};
		for (const c of path.commands) {
			const x = c.x / pixel, y = c.y / pixel, x1 = c.x1 / pixel, y1 = c.y1 / pixel, x2 = c.x2 / pixel, y2 = c.y2 / pixel;
			if ((c.type === 'M' || c.type === 'Z') && start) lineTo(...start);
			if (c.type === 'M') start = last = [x, y];
			if (c.type === 'L') lineTo(x, y);
			if (c.type === 'Q') {
				const [x0, y0] = last;
				curveTo(t => [
					(1 - t) ** 2 * x0 + 2 * t * (1 - t) * x1 + t * t * x,
					(1 - t) ** 2 * y0 + 2 * t * (1 - t) * y1 + t * t * y]);
			}
			if (c.type === 'C') {
				const [x0, y0] = last;
				curveTo(t => [
					(1 - t) ** 3 * x0 + 3 * t * (1 - t) ** 2 * x1 + 3 * t * t * (1 - t) * x2 + t ** 3 * x,
					(1 - t) ** 3 * y0 + 3 * t * (1 - t) ** 2 * y1 + 3 * t * t * (1 - t) * y2 + t ** 3 * y]);
			}
		}
		if (start) lineTo(...start);
		return edges;
	}

	// A pixel is on when its center is inside the outline. Returns the columns that are on for each row, from the top.
	function inkOf(path, pixel) {
		const edges = edgesOf(path, pixel);
		const rows = new Map();
		if (edges.length === 0) return rows;
		const ys = edges.flatMap(e => [e[1], e[3]]);
		for (let row = Math.ceil(Math.max(...ys)) - 1; row >= Math.floor(Math.min(...ys)); --row) {
			const center = row + 0.5;
			const crossings = edges
				.filter(([, y0, , y1]) => (y0 <= center) !== (y1 <= center))
				.map(([x0, y0, x1, y1]) => ({ x: x0 + (center - y0) / (y1 - y0) * (x1 - x0), turn: y1 > y0 ? 1 : -1 }))
				.sort((a, b) => a.x - b.x);
			const columns = [];
			let winding = 0;
			for (let i = 0; i + 1 < crossings.length; ++i) {
				winding += crossings[i].turn;
				if (winding === 0) continue;
				for (let column = Math.ceil(crossings[i].x - 0.5); column + 0.5 < crossings[i + 1].x; ++column) columns.push(column);
			}
			if (columns.length > 0) rows.set(row, columns);
		}
		return rows;
	}

	function convertGlyph(glyph, character, pixel, ascent) {
		const rows = inkOf(glyph.path, pixel);
		const result = { character, width: 0, height: 0, offsetX: 0, offsetY: 0, advance: Math.max(0, Math.round((glyph.advanceWidth || 0) / pixel)), bits: new Uint8Array(0) };
		if (rows.size === 0) return result;
		const columns = [...rows.values()].flat();
		const left = Math.min(...columns), right = Math.max(...columns) + 1;
		const top = Math.max(...rows.keys()), bottom = Math.min(...rows.keys());
		result.width = right - left;
		result.height = top - bottom + 1;
		result.offsetX = left;
		result.offsetY = ascent - 1 - top;
		const bytesPerRow = Math.ceil(result.width / 8);
		result.bits = new Uint8Array(bytesPerRow * result.height);
		for (const [row, on] of rows)
			for (const column of on)
				result.bits[(top - row) * bytesPerRow + ((column - left) >> 3)] |= 0x80 >> ((column - left) & 7);
		return result;
	}

	// `characters` are the code points to include. Letters that are too large are left out and listed in `leftOut`.
	function convert(font, { size, characters = charactersOf(font), name, copyright, license }) {
		const pixel = font.unitsPerEm / size;
		const { ascender, descender, lineGap } = font.tables.hhea;
		const ascent = Math.round(ascender / pixel);
		const result = {
			name, copyright, license, size, ascent,
			lineHeight: Math.max(1, ascent + Math.round((lineGap - descender) / pixel)),
			glyphs: [], leftOut: [],
		};
		for (const character of characters) {
			const glyph = convertGlyph(glyphOf(font, character), character, pixel, ascent);
			const fits = Math.max(glyph.width, glyph.height, glyph.advance, Math.abs(glyph.offsetX), Math.abs(glyph.offsetY)) <= largestLetter;
			if (fits) result.glyphs.push(glyph);
			else result.leftOut.push(character);
		}
		return result;
	}

	// ---- The file ----

	const fields = [['character', 4], ['bitmap', 4], ['width', 2], ['height', 2], ['offsetX', 2], ['offsetY', 2], ['advance', 2]];
	const glyphBytes = fields.reduce((sum, [, size]) => sum + size, 0);

	function write(pixelFont) {
		const texts = [pixelFont.name, pixelFont.copyright, pixelFont.license].map(text => {
			const bytes = new TextEncoder().encode(text);
			if (bytes.length > 0xFFFF) throw new Error('The copyright or license text is too long.');
			return bytes;
		});
		const bitmapBytes = pixelFont.glyphs.reduce((sum, glyph) => sum + glyph.bits.length, 0);
		const textBytes = texts.reduce((sum, text) => sum + 2 + text.length, 0);
		const file = new Uint8Array(18 + textBytes + pixelFont.glyphs.length * glyphBytes + bitmapBytes);
		const view = new DataView(file.buffer);
		let at = 0;
		const number = (value, size) => {
			size === 4 ? view.setUint32(at, value, true) : view.setUint16(at, value & 0xFFFF, true);
			at += size;
		};
		const bytes = value => {
			file.set(value, at);
			at += value.length;
		};
		bytes(new TextEncoder().encode(magic));
		number(pixelFont.size, 2);
		number(pixelFont.lineHeight, 2);
		number(pixelFont.ascent, 2);
		number(pixelFont.glyphs.length, 4);
		number(bitmapBytes, 4);
		for (const text of texts) {
			number(text.length, 2);
			bytes(text);
		}
		let bitmap = 0;
		for (const glyph of pixelFont.glyphs) {
			for (const [field, size] of fields) number(field === 'bitmap' ? bitmap : glyph[field], size);
			bitmap += glyph.bits.length;
		}
		for (const glyph of pixelFont.glyphs) bytes(glyph.bits);
		return file;
	}

	// ---- Groups of characters ----

	const between = (...ranges) => c => ranges.some(([first, last]) => c >= first && c <= last);
	const isHan = between([0x2E80, 0x2FDF], [0x3400, 0x4DBF], [0x4E00, 0x9FFF], [0xF900, 0xFAFF], [0x20000, 0x3FFFF]);

	// The characters of the Japanese standard JIS X 0208, from the table that every browser has for old Japanese texts
	const japaneseStandard = (() => {
		let characters = null;
		const isStandardRow = row => row <= 8 || (row >= 16 && row <= 84);
		return () => {
			if (characters) return characters;
			const decoder = new TextDecoder('euc-jp');
			characters = new Set();
			for (let row = 1; row <= 94; ++row)
				for (let cell = 1; cell <= 94 && isStandardRow(row); ++cell) {
					const text = decoder.decode(new Uint8Array([0xA0 + row, 0xA0 + cell]));
					if (text.length === 1 && text !== '\uFFFD') characters.add(text.codePointAt(0));
				}
			return characters;
		};
	})();

	// Every character belongs to the first group that takes it
	const groups = [
		{ key: 'greek', label: 'Greek', has: between([0x370, 0x3FF], [0x1F00, 0x1FFF]) },
		{ key: 'cyrillic', label: 'Cyrillic', has: between([0x400, 0x52F], [0x1C80, 0x1C8F], [0x2DE0, 0x2DFF], [0xA640, 0xA69F]) },
		{ key: 'kana', label: 'Kana and Japanese punctuation', has: between([0x3000, 0x30FF], [0x31F0, 0x31FF], [0xFF00, 0xFFEF]) },
		{ key: 'kanji', label: 'Kanji of the Japanese standard (JIS X 0208)', has: c => isHan(c) && japaneseStandard().has(c) },
		{ key: 'han', label: 'Other Chinese characters', has: isHan },
		{ key: 'korean', label: 'Korean', has: between([0x1100, 0x11FF], [0x3130, 0x318F], [0xA960, 0xA97F], [0xAC00, 0xD7FF]) },
		{ key: 'latin', label: 'Latin letters, digits, punctuation and symbols', has: () => true, always: true },
	];
	const groupOf = character => groups.find(group => group.has(character));

	// `chosen` holds the keys of groups. With `usedText`, only characters of that text are kept, and always Latin and kana.
	function choose(characters, chosen, usedText = null) {
		const used = usedText === null ? null : new Set(Array.from(usedText, c => c.codePointAt(0)));
		return characters.filter(character => {
			const group = groupOf(character);
			if (!group.always && !chosen.has(group.key)) return false;
			return !used || group.always || group.key === 'kana' || used.has(character);
		});
	}

	function missingJapanese(characters) {
		const present = new Set(characters);
		return [...japaneseStandard()].filter(character => !present.has(character));
	}

	return { smallestSize, largestSize, groups, groupOf, describe, charactersOf, findPixelSize, convert, write, choose, missingJapanese };
})();

if (typeof module !== 'undefined') module.exports = PixelFont;
