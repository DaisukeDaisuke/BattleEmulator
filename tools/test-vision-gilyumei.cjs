// node --test tools/test-vision-gilyumei.cjs
'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const vision = require('../public/vision_new.js');

function capture() {
    const reader = vision.createBattleReader({branch:'gilyumei2_new_arugo'});
    let frame = 0;
    return text => reader.readRows([{text}], frame++ / 15);
}

for (const [id, attack] of [[64, 'かえん斬りをはなった！'], [67, 'あを斬り上げた！']]) {
    test(`a stable miss after ${attack} tolerates an unreadable exclamation mark`, () => {
        const read = capture();
        const action = 'ギュメイ将軍は' + attack;
        read(action);
        assert.equal(read(action).candidate.actionId, id);
        const miss = 'ミス□あはダメージをうけない！';
        assert.equal(read(miss).matches.main, undefined);
        assert.equal(read(miss).matches.main?.file, 'guard.png');
        assert.equal(read(miss).matches.main, undefined);
    });
}

test('a partial miss or a positive damage line cannot confirm zero', () => {
    const read = capture();
    for (const text of ['ミス□', 'ミス□あは２１のダメージをうけた！']) {
        read(text);
        assert.equal(read(text).matches.main, undefined);
    }
});

test('Gyumei recognizes 大ぼうぎょ without an external profile override', () => {
    const read = capture();
    const text = 'あはすべてのこうげきにそなえ身がまえている！';
    read(text);
    assert.equal(read(text).candidate?.actionId, 38);
});
