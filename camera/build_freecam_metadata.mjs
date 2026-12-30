// node camera/build_freecam_metadata.mjs ~/"BattleArrow-main (1).zip" ~/tools/baserom_dqix_jpn.nds
// Run the supplied BattleArrow miners in isolation. The zip's cached action
// binary predates FCMA v4 and its membership JSON names a different ROM.
import {execFileSync} from 'node:child_process';
import {copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import path from 'node:path';

const camera = import.meta.dirname;
if (process.argv.length !== 4) throw Error('expected BattleArrow zip and JPN ROM paths');
const [archive, rom] = process.argv.slice(2).map(file => path.resolve(file));
const work = mkdtempSync(path.join(tmpdir(), 'freecam-'));
const root = path.join(work, 'BattleArrow-main');
const out = path.join(root, 'BattleEmulator', 'camera');
const run = (script, ...args) => execFileSync(process.execPath, [script, ...args], {cwd: root, stdio: 'inherit'});

// BattleArrow's renderer miner expects ARM9 instructions at linear offsets.
// Expand the JPN ARM9 backwards (Nitro BLZ) into a separate buffer; keep the
// original NitroFS in place and redirect only the scratch copy's ARM9 header.
function rendererInput() {
  const data = readFileSync(rom);
  if (data.toString('ascii', 12, 16) !== 'YDQJ') throw Error('expected DQ9 JPN');
  const start = data.readUInt32LE(0x20), size = data.readUInt32LE(0x2c);
  const packed = data.subarray(start, start + size);
  const footer = packed.readUInt32LE(size - 8), extra = packed.readUInt32LE(size - 4);
  const base = size - (footer & 0xffffff);
  let src = size - (footer >>> 24), dst = size + extra;
  if (base < 0 || src <= base || src > size - 8 || dst > 0x400000) throw Error('invalid JPN ARM9 BLZ footer');
  const arm9 = Buffer.alloc(dst);
  packed.copy(arm9, 0, 0, base);
  while (src > base) {
    const flags = packed[--src];
    for (let bit = 128; bit && src > base; bit >>= 1) {
      if (!(flags & bit)) {
        arm9[--dst] = packed[--src];
        continue;
      }
      src -= 2;
      const token = packed.readUInt16LE(src);
      const distance = (token & 0xfff) + 3, length = (token >>> 12) + 3;
      if (src < base || dst + distance > arm9.length || dst - length < base) throw Error('invalid ARM9 BLZ reference');
      for (let i = 0; i < length; ++i) {
        --dst;
        arm9[dst] = arm9[dst + distance];
      }
    }
  }
  if (dst !== base) throw Error('incomplete ARM9 BLZ stream');
  data.writeUInt32LE(data.length, 0x20);
  data.writeUInt32LE(arm9.length, 0x2c);
  const scratch = path.join(work, 'renderer.nds');
  writeFileSync(scratch, data);
  writeFileSync(scratch, arm9, {flag: 'a'});
  return scratch;
}

try {
  execFileSync('unzip', ['-q', archive, '-d', work]);
  mkdirSync(out, {recursive: true});
  copyFileSync(path.join(root, 'nitro-fs.js'), path.join(work, 'nitro-fs.js'));
  run('mine_freecam_bact.mjs', rom);
  run('extract_freecam_memberships.mjs', rom);
  run('build_freecam_selector_projection.mjs');
  for (const name of ['action', 'membership', 'monster_presentation']) {
    run(`build_freecam_${name}_metadata.mjs`, rom);
  }
  run('build_freecam_renderer_metadata.mjs', rendererInput());
  run('build_monster_radius_csv.mjs', rom);
  const classification = 'dq9-action-target-classification.csv';
  run('build_freecam_action_table.mjs', path.join(camera, classification));
  copyFileSync(path.join(root, 'dq9-monster-radius.csv'), path.join(out, 'dq9-monster-radius.csv'));
  copyFileSync(path.join(camera, classification), path.join(out, classification));
  for (const script of ['build_freecam_bact_order.mjs', 'build_freecam_fast_generated.mjs']) {
    copyFileSync(path.join(camera, script), path.join(out, script));
  }
  run(path.join(out, 'build_freecam_bact_order.mjs'), path.join(root, 'freecam-bact-programs.json'));
  run(path.join(out, 'build_freecam_fast_generated.mjs'));
  for (const file of ['freecam-action-metadata.bin', 'freecam-camera-metadata.bin',
    'freecam-membership-metadata.bin', 'freecam-monster-presentation-metadata.bin',
    'freecam-renderer-metadata.bin', 'dq9-monster-radius.csv', 'freecam-action-trigger-table.csv',
    'freecam_bact_order_generated.hpp', 'freecam_fast_generated.hpp',
    'freecam_class_generated.hpp', 'freecam_paint_generated.hpp']) {
    copyFileSync(path.join(out, file), path.join(camera, file));
  }
} finally {
  rmSync(work, {recursive: true, force: true});
}
