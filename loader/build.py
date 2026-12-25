"""로더 빌드
준비: 파이썬 3.9 이상, 그리고  pip install ziglang==0.17.1
실행: python build.py  ->  완성/MFReadWrite.dll, 완성/dxva2.dll, 완성/VERSION.dll"""
import hashlib, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
VERSION = '1.2'  # 바꾸면 loader.rc의 숫자도 함께
H = Path(__file__).resolve().parent; OUT = H / '완성'; ZIG = [sys.executable, '-m', 'ziglang']
def run(cmd, d):
    r = subprocess.run(cmd, cwd=d, capture_output=True, text=True, encoding='utf-8', errors='replace')
    if r.returncode or r.stderr.strip(): print(r.stderr)
    if r.returncode: sys.exit('못 만듦')
def make(name):
    with tempfile.TemporaryDirectory() as d:  # 경로에 한글이 있어도 되게, 임시 폴더에서 만듦
        for f in ('loader.c', 'loader.rc', name + '.def'): shutil.copy(H / f, d)
        run(ZIG + ['rc', '/:auto-includes', 'none', '/d', f'SELF_NAME="{name}.dll"', '/fo', 'loader.res', 'loader.rc'], d)
        # C 실행 라이브러리를 안 붙임: 파일이 작아지고, 안 쓰는 메모리 함수가 안 들어감(백신이 덜 싫어함)
        cc = ZIG + ['cc', '-target', 'x86_64-windows-gnu', '-O2']
        run(cc + ['-c', '-Wall', '-Wextra', '-Wno-cast-function-type', '-fno-stack-protector', f'-DLOADER_VERSION="{VERSION}"']
               + ([] if name == 'MFReadWrite' else [f'-DAS_{name.upper()}']) + ['-o', 'loader.o', 'loader.c'], d)
        run(cc + ['-shared', '-s', '-nostdlib', '-Wl,--entry,DllMain', '-o', name + '.dll', 'loader.o', name + '.def', 'loader.res',
                  '-lkernel32', '-luser32'], d)
        b = (Path(d) / (name + '.dll')).read_bytes()
    (OUT / (name + '.dll')).write_bytes(b); return f'{name}.dll {len(b)} {hashlib.sha256(b).hexdigest()}'
OUT.mkdir(exist_ok=True)
with ThreadPoolExecutor() as x: made = list(x.map(make, ('MFReadWrite', 'dxva2', 'VERSION')))
(OUT / '해시.txt').write_text(''.join(f'{m.split()[2]} {m.split()[0]}\n' for m in made), 'utf-8', newline='\r\n'); print(*made, sep='\n')
