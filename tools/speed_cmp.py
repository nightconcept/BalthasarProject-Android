#!/usr/bin/env python3
"""The game speed (a mod, src/speed.h) against the game at 1x: the same frames, only closer together.

    python tools/speed_cmp.py [--frames N]

Runs build/Belthasar.exe over the first N frames from power-on (the title, then the attract demo with its fights) at each
speed (CT_SPEED), on a virtual 60 Hz screen (CT_PACE_SIM: no real waiting, the same numbers on any machine), and compares
the work RAM ($7E and $7F, 128 KB) after the last frame with the 1x run's, and every 7th frame's picture (of those the
speed shows: the others are not drawn whole) with the same frame's at 1x.

Prints, per speed:
    speed: 400% ran 4.00x, 60 presents a second; work RAM identical; P pictures compared, 0 differ
"""
import argparse, hashlib, os, re, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(ROOT, 'build', 'Belthasar.exe' if os.name == 'nt' else 'Belthasar')


def run(pct, frames, assets, tmp):
    shots = os.path.join(tmp, 'shots%d' % pct)
    os.mkdir(shots)
    log, ram = os.path.join(tmp, 'pace%d.log' % pct), os.path.join(tmp, 'ram%d.bin' % pct)
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', CT_PACE_SIM='60', CT_PACE_LOG=log,
               CT_SPEED=str(pct), CT_DUMPWRAM=ram, CT_DUMPWRAM_AT=str(frames), CT_SRAM_FRESH='1',
               CT_SRAM=os.path.join(tmp, 'none.srm'), CT_SHOTS=os.path.join(shots, 's'), CT_SHOTS_EVERY='7', CT_SHOTS_AT=str(frames + 1),
               CT_SHOTS_EXIT='1')
    for k in ('CT_NOPACE', 'CT_SETTINGS'):
        env.pop(k, None)
    p = subprocess.run([EXE, '--assets', assets, '--boot'], cwd=ROOT, env=env, stdout=subprocess.PIPE,
                       stderr=subprocess.DEVNULL, timeout=900)
    if not os.path.exists(ram):
        sys.exit('speed: no work RAM from the %d%% run: %s' % (pct, p.stdout[-400:].decode('utf-8', 'replace')))
    rows = [l.split() for l in open(log)][60:]
    ms = float(rows[-1][1]) - float(rows[0][1])
    n = (len(rows) - 1) * 1000 / ms
    pics = {}
    for f in re.findall(r'shots: f(\d+) loc=\w+ \w+\r?$', p.stdout.decode('utf-8', 'replace'), re.M):
        with open(os.path.join(shots, 's_f%s.raw' % f), 'rb') as h:
            pics[f] = hashlib.sha1(h.read()).digest()
    shutil.rmtree(shots)
    return n / 60, sum(int(r[2]) for r in rows) * 1000 / ms, open(ram, 'rb').read(), pics


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--frames', type=int, default=6000)
    ap.add_argument('--assets', default='ct_assets.dat')
    a = ap.parse_args()
    bad = 0
    with tempfile.TemporaryDirectory() as tmp:
        base = None
        for pct in (100, 150, 200, 300, 400):
            x, shown, ram, pics = run(pct, a.frames, a.assets, tmp)
            base = base or (ram, pics)
            d = sum(p != q for p, q in zip(base[0], ram))
            off = [f for f in pics if base[1].get(f) != pics[f]]
            bad += d != 0 or len(off) != 0
            print('speed: %d%% ran %.2fx, %.0f presents a second; work RAM %s; %d pictures compared, %d differ%s' % (
                pct, x, shown, 'identical' if not d else 'DIFFERS in %d bytes' % d, len(pics), len(off),
                ' (first f%s)' % off[0] if off else ''), flush=True)
    return bad != 0


if __name__ == '__main__':
    sys.exit(main())
