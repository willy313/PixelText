// The font tool without its page: node tools/export_font.js Silver.ttf Silver.pixelfont
'use strict';
const fs = require('fs');
const opentype = require('../font_tool/opentype/opentype.min.js');
const PixelFont = require('../font_tool/converter.js');

const [input, output] = process.argv.slice(2);
const font = opentype.parse(new Uint8Array(fs.readFileSync(input)).buffer);
const { size, clean } = PixelFont.findPixelSize(font);
const pixelFont = PixelFont.convert(font, { size, ...PixelFont.describe(font) });
const file = PixelFont.write(pixelFont);
fs.writeFileSync(output, file);
console.log(`${pixelFont.name}: ${size} px${clean ? '' : ' (no clean grid found)'}, ${pixelFont.glyphs.length} characters, ${file.length} bytes`);
