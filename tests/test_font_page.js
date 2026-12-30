// Uses the page of the font tool like a person would: node tests/test_font_page.js font.ttf [picture.png]
// The exported file must be the same as the one tools/export_font.js makes.
'use strict';
const assert = require('assert');
const { execFileSync } = require('child_process');
const fs = require('fs');
const os = require('os');
const path = require('path');
const { chromium } = require('playwright');

const [fontPath, picture] = process.argv.slice(2);

(async () => {
	const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'pixeltext-'));
	const expected = path.join(folder, 'expected.pixelfont');
	execFileSync('node', [path.join(__dirname, '../tools/export_font.js'), fontPath, expected]);

	const browser = await chromium.launch();
	const page = await browser.newPage({ viewport: { width: 900, height: 1400 }, deviceScaleFactor: picture ? 2 : 1 });
	const errors = [];
	page.on('pageerror', error => errors.push(error.message));
	await page.goto('file://' + path.join(__dirname, '../font_tool/index.html'));

	await page.setInputFiles('#fontFile', __filename);
	assert.match(await page.textContent('#message'), /could not be read/);

	await page.setInputFiles('#fontFile', fontPath);
	await page.waitForSelector('#export', { state: 'visible' });
	const [download] = await Promise.all([page.waitForEvent('download'), page.click('#export')]);
	assert.match(download.suggestedFilename(), /\.pixelfont$/);
	assert.ok(fs.readFileSync(await download.path()).equals(fs.readFileSync(expected)), 'the page exports another file than the converter');
	if (picture) await page.screenshot({ path: picture, fullPage: true });

	const facts = await page.textContent('#facts');
	await page.click('summary');
	await page.uncheck('#groups input[value=greek]');
	assert.notStrictEqual(await page.textContent('#facts'), facts, 'leaving out Greek changes nothing');
	assert.deepStrictEqual(errors, []);
	await browser.close();
	fs.rmSync(folder, { recursive: true });
	console.log('The page of the font tool works');
})();
