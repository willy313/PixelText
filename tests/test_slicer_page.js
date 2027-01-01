// Uses the page of the button and icon sheet slicer like a person would: node tests/test_slicer_page.js
'use strict';
const assert = require('assert');
const fs = require('fs');
const path = require('path');
const { chromium } = require('playwright');

(async () => {
	const browser = await chromium.launch();
	const page = await browser.newPage({ viewport: { width: 1200, height: 1000 } });
	const errors = [];
	page.on('pageerror', error => errors.push(error.message));
	await page.goto('file://' + path.join(__dirname, '../sheet_slicer/index.html'));
	const go = async step => { await page.click(`nav [data-go=${step}]`); await page.waitForTimeout(50); };
	const names = () => page.$$eval('#cards input', fields => fields.map(field => field.value));

	// Buttons: the page reads the example sheet
	await page.waitForFunction(() => document.getElementById('pad').value === 'xbox');
	await go('buttons');
	assert.deepStrictEqual(await names(), ['a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'up', 'down', 'left', 'right']);
	await go('sheet');
	await page.check('#naming [value=standard]');
	await go('buttons');
	assert.deepStrictEqual((await names()).slice(0, 5), ['bottom', 'right', 'left', 'top', 'left_shoulder']);

	// Icons: the page names nothing, and only the named ones are saved
	await go('sheet');
	await page.selectOption('#pad', 'icons');
	assert.ok(!await page.isVisible('#naming'));
	await go('buttons');
	assert.ok((await names()).every(name => name === ''), 'an icon got a name');
	await page.click('#cards input');
	for (const name of ['coin', 'heart']) { await page.keyboard.type(name); await page.keyboard.press('Enter'); await page.waitForTimeout(50); }
	await go('styles');
	const [download] = await Promise.all([page.waitForEvent('download'), page.click('#download')]);
	assert.strictEqual(download.suggestedFilename(), 'icons.zip');
	const files = fs.readFileSync(await download.path()).toString('latin1').match(/icons\/\w+\.\w+(?=PK|$|\x89PNG)/g);
	assert.deepStrictEqual([...new Set(files)], ['icons/coin.png', 'icons/heart.png']);

	assert.deepStrictEqual(errors, []);
	await browser.close();
	console.log('The page of the slicer works');
})().catch(error => { console.error(error); process.exit(1); });
