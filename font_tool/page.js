// The page of the font tool. The work itself is done in converter.js.
'use strict';

const element = id => document.getElementById(id);
const plural = (count, word) => `${count.toLocaleString('en-US')} ${word}${count === 1 ? '' : 's'}`;

let font = null;          // as opentype.js reads it
let pixelFont = null;     // what will be exported
let usedText = null;      // the text of the chosen text files, or null

// ---- Loading a font ----

async function loadFont(file) {
	element('message').textContent = '';
	element('result').hidden = true;
	try {
		font = opentype.parse(await file.arrayBuffer());
		if (PixelFont.charactersOf(font).length === 0) throw new Error('no characters');
	} catch {
		element('message').textContent = `${file.name} could not be read. Please choose a .ttf or .otf font.`;
		return;
	}
	const { size, clean } = PixelFont.findPixelSize(font);
	if (!clean)
		element('message').textContent = 'This does not look like a pixel font, so its letters may come out uneven. Enter the size in pixels at which it looks best under “More settings”.';
	document.querySelector('details').open = !clean;
	element('size').value = size;
	const { name, copyright, license } = PixelFont.describe(font);
	element('fontName').textContent = name;
	element('copyright').value = copyright;
	element('license').value = license;
	showGroups();
	convert();
	element('result').hidden = false;
	drawPreview();
}

function showGroups() {
	const characters = PixelFont.charactersOf(font);
	element('groups').replaceChildren(...PixelFont.groups.toReversed().map(group => {
		const count = characters.filter(c => PixelFont.groupOf(c) === group).length;
		const box = Object.assign(document.createElement('input'), { type: 'checkbox', value: group.key, checked: count > 0, disabled: group.always || count === 0 });
		const label = document.createElement('label');
		const amount = Object.assign(document.createElement('span'), { className: 'count', textContent: count.toLocaleString('en-US') });
		label.append(box, group.label, amount);
		return label;
	}));
}

// ---- Converting ----

function convert() {
	const { smallestSize, largestSize } = PixelFont;
	const size = Math.min(largestSize, Math.max(smallestSize, Math.round(Number(element('size').value)) || smallestSize));
	const chosen = new Set([...document.querySelectorAll('#groups input:checked')].map(box => box.value));
	const characters = PixelFont.choose(PixelFont.charactersOf(font), chosen, usedText);
	pixelFont = PixelFont.convert(font, { size, characters, name: element('fontName').textContent });
	showFacts();
	drawPreview();
}

// The texts are read only here, because they may be changed without converting the font again
function fileContent() {
	return PixelFont.write({ ...pixelFont, copyright: element('copyright').value, license: element('license').value });
}

function showFacts() {
	const kilobytes = Math.ceil(fileContent().length / 1024).toLocaleString('en-US');
	element('facts').textContent = `${plural(pixelFont.glyphs.length, 'character')}, ${pixelFont.size} pixels, ${kilobytes} KB`
		+ (pixelFont.leftOut.length ? `. ${plural(pixelFont.leftOut.length, 'character')} left out because they are too large` : '');
	const characters = pixelFont.glyphs.map(glyph => glyph.character);
	const hasKanji = characters.some(c => PixelFont.groupOf(c).key === 'kanji');
	const missing = hasKanji ? PixelFont.missingJapanese(characters) : [];
	const examples = String.fromCodePoint(...missing.slice(0, 20));
	element('japanese').textContent = !hasKanji ? ''
		: missing.length === 0 ? 'All characters of the Japanese standard JIS X 0208 are there.'
		: `${plural(missing.length, 'character')} of the Japanese standard JIS X 0208 ${missing.length === 1 ? 'is' : 'are'} missing: ${examples}${missing.length > 20 ? ' …' : ''}`;
}

// ---- Drawing ----

function drawGlyph(image, glyph, x, y) {
	const bytesPerRow = Math.ceil(glyph.width / 8);
	for (let row = 0; row < glyph.height; ++row)
		for (let column = 0; column < glyph.width; ++column) {
			const px = x + glyph.offsetX + column, py = y + glyph.offsetY + row;
			if (glyph.bits[row * bytesPerRow + (column >> 3)] & (0x80 >> (column & 7)) && px >= 0 && py >= 0 && px < image.width && py < image.height)
				image.data.fill(255, (py * image.width + px) * 4, (py * image.width + px) * 4 + 4);
		}
}

function drawPreview() {
	if (!pixelFont || element('result').hidden) return;
	const canvas = element('preview'), margin = 8;
	const zoom = Math.max(1, Math.round(2 * devicePixelRatio));
	const letters = new Map(pixelFont.glyphs.map(glyph => [glyph.character, glyph]));
	canvas.width = Math.floor(canvas.clientWidth * devicePixelRatio / zoom);

	const placed = [];
	let x = margin, y = margin;
	for (const letter of element('sample').value) {
		const glyph = letters.get(letter.codePointAt(0));
		if (letter === '\n' || (glyph && x + glyph.advance > canvas.width - margin)) {
			x = margin;
			y += pixelFont.lineHeight;
		}
		if (!glyph) continue;
		placed.push([glyph, x, y]);
		x += glyph.advance;
	}
	canvas.height = y + pixelFont.lineHeight + margin;
	canvas.style.height = `${canvas.height * zoom / devicePixelRatio}px`;
	canvas.style.imageRendering = 'pixelated';
	const context = canvas.getContext('2d');
	const image = context.createImageData(canvas.width, canvas.height);
	for (const [glyph, left, top] of placed) drawGlyph(image, glyph, left, top);
	context.putImageData(image, 0, 0);
}

// ---- Saving ----

const fileName = () => pixelFont.name.replace(/[\\/:*?"<>|]/g, '').trim() || 'Font';

function save(name, content, type = 'application/octet-stream') {
	const link = Object.assign(document.createElement('a'), { href: URL.createObjectURL(new Blob([content], { type })), download: name });
	link.click();
	setTimeout(() => URL.revokeObjectURL(link.href), 10000);
}

function exportFont() {
	try {
		save(`${fileName()}.pixelfont`, fileContent());
	} catch (error) {
		element('message').textContent = error.message;
	}
}

// Pictures of 32 x 32 letters each, and a list that says where every letter is
async function exportPictures() {
	const perRow = 32, perPicture = perRow * perRow, cell = Math.max(pixelFont.size, pixelFont.lineHeight) + 4;
	const list = pixelFont.glyphs.map(({ bits, character, ...measures }, i) => ({
		character: String.fromCodePoint(character), code: character, ...measures,
		picture: Math.floor(i / perPicture) + 1, column: i % perRow, row: Math.floor(i % perPicture / perRow),
	}));
	save(`${fileName()}.json`, JSON.stringify({ name: pixelFont.name, size: pixelFont.size, lineHeight: pixelFont.lineHeight, ascent: pixelFont.ascent, cell, letters: list }, null, 1), 'application/json');
	for (let first = 0; first < pixelFont.glyphs.length; first += perPicture) {
		const canvas = Object.assign(document.createElement('canvas'), { width: perRow * cell, height: perRow * cell });
		const context = canvas.getContext('2d');
		const image = context.createImageData(canvas.width, canvas.height);
		pixelFont.glyphs.slice(first, first + perPicture).forEach((glyph, i) => drawGlyph(image, glyph, i % perRow * cell + 2, Math.floor(i / perRow) * cell + 2));
		context.putImageData(image, 0, 0);
		save(`${fileName()} ${first / perPicture + 1}.png`, await new Promise(done => canvas.toBlob(done)), 'image/png');
	}
}

// ---- Controls ----

const drop = element('drop');
for (const type of ['dragenter', 'dragover', 'dragleave', 'drop'])
	addEventListener(type, event => {
		event.preventDefault();
		drop.classList.toggle('over', type === 'dragenter' || type === 'dragover');
		if (type === 'drop' && event.dataTransfer.files[0]) loadFont(event.dataTransfer.files[0]);
	});
element('fontFile').addEventListener('change', event => event.target.files[0] && loadFont(event.target.files[0]));
element('textFiles').addEventListener('change', async event => {
	const texts = await Promise.all([...event.target.files].map(file => file.text()));
	usedText = texts.length ? texts.join('') : null;
	convert();
});
element('groups').addEventListener('change', convert);
element('size').addEventListener('change', convert);
element('sample').addEventListener('input', drawPreview);
element('export').addEventListener('click', exportFont);
element('exportPictures').addEventListener('click', exportPictures);
addEventListener('resize', drawPreview);
Object.assign(element('size'), { min: PixelFont.smallestSize, max: PixelFont.largestSize });
