// Load after Frontend/public/vision_new.js, before vision.js. The same profile
// is required by the headless runner; it never consults battle RAM.
(function (register) {
    if (typeof module === 'object' && module.exports) module.exports = register;
    else register(VisionNew);
})(function registerBaramos(V) {
    const branch = 'barabosu_new_arugo';
    if (V.getBoss({branch})) return;
    const ally = V.getBoss({branch: 'erugiosu1_new_arugo'});
    const enemy = V.getBoss({branch: 'ganasadai2_new_arugo'});
    const actions = {};
    for (const id of [25, 26, 27, 30, 31, 32, 33, 34, 36, 37, 38, 44, 52, 62, 63])
        actions[id] = ally.actions[id];
    for (const id of [1, 6, 9, 16]) {
        const a = enemy.actions[id];
        actions[id] = {...a, names: {ja: a.names.ja.replace(/（.*）$/, '（バラモス）')}};
    }
    const rules = [
        [21, 'みとれる', false, false, /みとれて|はあに[果見□]とれている/],
        [45, '一閃づき', true, true, /一閃づき|いっせんづき|ねらいすました突き/],
        [71, 'フバーハ', true, false, /フバーハを/],
        [72, 'イオナズン', false, true, /イオナズンを/],
        [73, 'しゃくねつ', false, true, /しゃくねつ/]
    ];
    for (const [id, ja, isAlly, damage] of rules)
        actions[id] = {names: {ja}, ally: isAlly, damage, repeatAfterBlank: id === 21};
    V.registerBoss(branch, {
        bossName: 'バラモス', actions, turnActions: {enemyOdd: 2, enemyEven: 2, ally: 1},
        phrases: [...ally.phrases, 'バラモス', 'メラゾーマを', 'つうこんのいちげき',
                  'イオナズンを', 'しゃくねつ', 'フバーハを', 'ねらいすました突き'],
        actionFor(text) {
            for (const [id, , , , cue] of rules) if (cue.test(text)) return id;
            const hero = ally.actionFor(text);
            if (actions[hero]?.ally) return hero;
            const id = enemy.actionFor(text);
            return actions[id]?.ally === false ? id : null;
        },
        setup({register, submit}) {
            register(text => {
                const id = this.actionFor(text);
                if (id != null) submit(id);
            });
        },
        encode: V.buildGroupedInput
    });
});
