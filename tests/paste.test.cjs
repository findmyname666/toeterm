const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const test = require('node:test');

// Load the same JS namespace that Qt imports into the paste button.
const paste = vm.createContext({});
vm.runInContext(fs.readFileSync(path.join(__dirname, '../qml/Paste.js'), 'utf8'), paste);

test('ordinary printable text can be pasted directly', () => {
    for (const text of ['', 'ls -la', 'café 世界', String.raw`echo \n`]) {
        assert.equal(paste.needsConfirmation(text), false);
    }
});

test('control characters and line separators anywhere require confirmation', () => {
    const controls = [...Array(32).keys(), ...Array.from({ length: 33 }, (_, i) => 127 + i),
        0x2028, 0x2029];
    for (const code of controls) {
        const ch = String.fromCharCode(code);
        for (const text of [ch + 'ls', 'ls' + ch, 'a' + ch + 'b']) {
            assert.equal(paste.needsConfirmation(text), true, JSON.stringify(text));
        }
    }
});

test('the preview makes control characters visible', () => {
    assert.equal(paste.preview('a\x7fb\u0085c\u2028d'), '"a\\u007fb\\u0085c\\u2028d"');
});

test('the preview is bounded and keeps complete Unicode characters', () => {
    const prefix = 'a'.repeat(2047);
    assert.equal(paste.preview(prefix + '😀' + 'b'.repeat(4096)), '"' + prefix + '"…');
});
