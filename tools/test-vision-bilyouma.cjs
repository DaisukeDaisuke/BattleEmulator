// node --test tools/test-vision-bilyouma.cjs
'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const vision = require('../public/vision_new.js');

test('Panderm: upper-line noise cannot split one ally attack before its damage', () => {
    const reader = vision.createBattleReader({branch:'bilyouma_new_arugo'});
    const actions = [];
    let frame = 0;
    function show(text, count, damage) {
        let result;
        for (let i = 0; i < count; i++) {
            result = reader.readRows([{text, damage}], frame++ / 15);
            if (result.candidate) actions.push(result.candidate.actionId);
        }
        return result;
    }
    // Trial 016, menu 15, frames 9840–9888 sampled every four frames.
    const attack = 'あのこうげき！';
    show(attack, 2);
    show('□――' + attack, 2);
    show(attack, 4);
    show('――' + attack, 3);
    show(attack, 2);
    assert.deepEqual(actions, [25]);
    const hit = show('病魔パンデルムに２５のダメージ！', 2, {value:25, sum:false});
    assert.equal(hit.damageReadings.damage1.value, 25);
    show(attack, 2);
    show('病魔パンデルムのこうげき！', 2);
    assert.deepEqual(actions, [25, 25, 1]);
});
