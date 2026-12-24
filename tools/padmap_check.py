#!/usr/bin/env python3
"""Start + Select opens the menu and neither reaches the game (src/padmap.c), checked without a controller.

    python tools/padmap_check.py

Compiles tests/padmap_test.c with src/padmap.c, src/settings.c and src/speed.c against the build's SDL and runs it."""
import glob
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build   # noqa: E402  (the compiler's environment)

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))


def main():
    src = [os.path.join(ROOT, p) for p in ('tests/padmap_test.c', 'src/padmap.c', 'src/settings.c', 'src/speed.c')]
    with tempfile.TemporaryDirectory(prefix='ct_padmap_') as d:
        exe = os.path.join(d, 'padmap_test.exe' if os.name == 'nt' else 'padmap_test')
        env = dict(os.environ)
        if os.name == 'nt':
            inc = next(p for p in glob.glob(os.path.join(ROOT, 'third_party', '**', 'SDL.h'), recursive=True))
            lib = next(p for p in glob.glob(os.path.join(ROOT, 'third_party', '**', 'x64', 'SDL2.lib'), recursive=True))
            env = build.vcvars_env(build.find_vs())
            cmd = ['cl', '/nologo', '/utf-8', '/D_CRT_SECURE_NO_WARNINGS', '/DSDL_MAIN_HANDLED', '/I' + os.path.dirname(inc)] + src + [
                '/Fe' + exe, '/link', lib, '/SUBSYSTEM:CONSOLE']
            env['PATH' if 'PATH' in env else 'Path'] = os.path.dirname(lib) + os.pathsep + env.get('PATH', env.get('Path', ''))
        else:
            flags = subprocess.run(['sdl2-config', '--cflags', '--libs'], capture_output=True, text=True).stdout.split()
            cmd = [env.get('CC', 'cc'), '-DSDL_MAIN_HANDLED'] + src + ['-o', exe] + flags
        cc = subprocess.run(cmd, env=env, cwd=d, capture_output=True, text=True, errors='replace', shell=os.name == 'nt')
        if cc.returncode:
            print(cc.stdout[-2000:], cc.stderr[-2000:])
            return 1
        r = subprocess.run([exe], env=env, capture_output=True, text=True)
        print(r.stdout, end='')
        return r.returncode


if __name__ == '__main__':
    sys.exit(main())
