#!/usr/bin/env python3
"""Build a private v9 runner and export the JPN battle calls specified in Ctable_jp.lua."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
HOME = Path.home()
CT = 0x02385F0C
BT = 0x02108D20
# As in Ctable_jp.lua: count a call only once, not its nested helpers.
NESTED = {0x20754F0, 0x20754B0, 0x2075534, 0x2075628}


def build(tools, work):
    source = tools / 'desmume'
    work.mkdir(parents=True, exist_ok=True)
    # Build outside the checkout and the supplied tools. Never overwrite the
    # installed dq9-movie or put a new .movie-build under ~/tools.
    with tempfile.TemporaryDirectory(dir=work) as tmp:
        root = Path(tmp) / 'desmume'
        shutil.copytree(source, root, ignore=shutil.ignore_patterns('.movie-build'))
        runner = root / 'movie-native/runner.cpp'
        text = runner.read_text()
        start = text.index('int main(')
        body = text.index('{', start) + 1
        runner.write_text(text[:start] + (HERE / 'watch.cpp').read_text() + text[start:body]
                          + '\n setupWatch();\n' + text[body:])
        core = root / '.movie-build/core'
        core.mkdir(parents=True)
        subprocess.run(['tar', 'xzf', root / 'corresponding-source/desmume-535f676.tar.gz',
                        '--strip-components=1', '-C', core], check=True)
        cpu = core / 'desmume/src/armcpu.cpp'
        code = cpu.read_text()
        marker = 'u32 armcpu_exec()\n{'
        pos = code.index(marker) + len(marker)
        cpu.write_text(code[:pos] + '''
    extern unsigned char watchPC[0x100000];
    extern void watchHit(u32);
    const u32 pcWatch = ARMPROC.instruct_adr;
    if (PROCNUM == 0 && (pcWatch >> 22) == 8 && watchPC[(pcWatch & 0x3fffff) >> 2])
        watchHit(pcWatch);
''' + code[pos:])
        env = dict(os.environ, BUILD_DIR=str(core.parent))
        with (work / 'build.log').open('w') as log:
            subprocess.run(['bash', root / 'movie-native/build.sh'], check=True,
                           env=env, stdout=log, stderr=log)
        (root / 'movie-native/dq9-movie').replace(work / 'watch-v9')


def export(folder):
    count = 0
    last = None
    with (folder / 'calls.jsonl').open('w') as out, (folder / 'hits.txt').open() as hits:
        for line in hits:
            frame, *fields = line.split()
            pc, lr, hi, lo, r0, r1, r2, *_ = [int(v, 16) for v in fields]
            if not 0x207544c <= pc <= 0x2075604 or lr in NESTED:
                continue
            if pc == 0x2075488 and r1 == 0:
                continue
            if r0 not in (CT, BT):
                continue
            row = dict(frame=int(frame), pc=hex(pc), lr=hex(lr), r1=r1, r2=r2)
            if r0 == CT:
                state = hi << 32 | lo
                count += 1
                row.update(table='C', index=count, before=f'0x{state:016x}')
                if state != last:
                    print(f'frame={frame} C#{count} seed={state:#018x}')
                last = (state * 0x5d588b656c078965 + 0x269ec3) & ((1 << 64)-1)
                row.update(after=f'0x{last:016x}')
            else:
                row.update(table='BT')
            print(json.dumps(row), file=out)
    print(f'{folder}/calls.jsonl: {count} C calls (including any post-battle calls)')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('movie', type=Path)
    p.add_argument('--dst', type=Path, default=HOME / 'metaru_mae.dst')
    p.add_argument('--lua', type=Path, default=HOME / 'Ctable_jp.lua')
    p.add_argument('--tools', type=Path, default=HOME / 'tools')
    p.add_argument('--work', type=Path, default=HERE.parent / '.work')
    p.add_argument('--rebuild', action='store_true')
    p.add_argument('--frames', type=int, nargs='+', help='absolute screenshot frames')
    args = p.parse_args()
    tools, work = args.tools.resolve(), args.work.resolve()
    exe = work / 'watch-v9'
    if args.rebuild or not exe.is_file() or exe.stat().st_mtime < max(
            Path(__file__).stat().st_mtime, (HERE / 'watch.cpp').stat().st_mtime):
        build(tools, work)
    out = Path(tempfile.mkdtemp(prefix=args.movie.stem + '-', dir=work))
    shutil.copyfile(args.movie, out / 'input.dsm')
    shutil.copyfile(args.dst, out / 'input.dst')
    pcs = re.findall(r'^memory\.registerexec\((0x[\da-f]+)', args.lua.read_text(), re.I | re.M)
    if not pcs:
        p.error('no execution hooks found in Lua')
    (out / 'watch.txt').write_text('\n'.join(pcs) + '\n')
    total = sum(line.startswith(b'|') for line in args.movie.read_bytes().splitlines())
    frames = sorted(set(args.frames or [total]))
    if not frames or frames[0] < 1 or frames[-1] > total:
        p.error(f'frames must be in 1..{total}')
    cmds = ['render 1']
    prev = 0
    for frame in frames:
        while prev < frame:
            n = min(frame-prev, 600)
            cmds.append(f'step {n}')
            prev += n
        cmds += ['memory 0x02385f0c 8', f'screenshot {frame}.ppm']
    cmds.append('quit')
    print(out, flush=True)
    with (out / 'v9.log').open('w') as log:
        run = subprocess.run([exe, tools / 'baserom_dqix_jpn.nds', 'input.dsm', '--trace', 'writes.jsonl',
                              '--encounters', 'encounters.jsonl'], cwd=out, text=True,
                             input='\n'.join(cmds)+'\n', stdout=subprocess.PIPE, stderr=log, check=True)
    (out / 'status.jsonl').write_text(run.stdout)
    for line in run.stdout.splitlines():
        status = json.loads(line)
        if not status.get('ok'):
            raise RuntimeError(status)
        if 'hex' in status:
            print('frame', status['frame'], 'C', hex(int.from_bytes(bytes.fromhex(status['hex']), 'little')))
    export(out)


if __name__ == '__main__':
    main()
