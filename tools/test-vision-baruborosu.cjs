// node --test tools/test-vision-baruborosu.cjs
'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const vision = require('../public/vision_new.js');

function capture() {
    const reader = vision.createBattleReader({branch:'baruborosu_new_arugo'});
    let frame = 0;
    return (text, count = 2) => Array.from({length:count}, () =>
        reader.readRows(text ? [{text}] : [], frame++ / 15));
}

test('a misread ス in the no-damage message still confirms a miss', () => {
    const read = capture();
    assert.equal(read('闇竜バルボロスはするどいツメをふりおろした！！')[1].candidate.actionId, 85);
    const [first, second] = read('ミノ！あはダメージをうけない！');
    assert.equal(first.matches.main, undefined);
    assert.equal(second.matches.main.file, 'guard.png');
    assert.equal(read('ミノ！')[1].matches.main, undefined);
});

test('two consecutive みとれる messages require a confirmed blank between them', () => {
    const read = capture();
    const text = '闇竜バルボロスはあに果とれている！';
    const frames = [...read(text, 17), ...read('', 1), ...read(text, 3), ...read('', 4), ...read(text, 17)];
    assert.deepEqual(frames.filter(f => f.candidate).map(f => f.candidate.actionId), [21, 21]);
});
