"""그래픽 조절 모듈 빌드
준비: 파이썬 3.9 이상, 그리고  pip install ziglang
실행: python build.py [결과를 둘 폴더]  ->  SAN14_GraphicsTune.dll"""
import hashlib, shutil, subprocess, sys, tempfile
from pathlib import Path
HERE = Path(__file__).resolve().parent
OUT = 'SAN14_GraphicsTune.dll'
OPTIONS = ['-target', 'x86_64-windows-gnu', '-shared', '-O2', '-s', '-Wall', '-Wextra', '-Wno-cast-function-type']

def header(d):  # 설정 파일의 기본 글을 소스에 넣는다: UTF-8 표시와 CRLF
    t = b'\xef\xbb\xbf' + (HERE / 'graphics.ini').read_text(encoding='utf-8').replace('\n', '\r\n').encode()
    rows = [''.join('\\%03o' % c for c in t[i:i + 40]) for i in range(0, len(t), 40)]
    (Path(d) / 'ini_default.h').write_text('static const char ini_default[] =\n' + '\n'.join('"%s"' % r for r in rows) + ';\n')

def build(to):
    with tempfile.TemporaryDirectory() as d:  # 한글 경로를 컴파일러가 못 읽을 때가 있어 임시 폴더에서 만든다
        for f in HERE.glob('graphics.*'): shutil.copy(f, d)
        header(d); zig = [sys.executable, '-m', 'ziglang']
        for a in (['rc', '/:auto-includes', 'none', '/fo', 'graphics.res', 'graphics.rc'],
                  ['cc', *OPTIONS, '-o', OUT, 'graphics.c', 'graphics.res', '-luser32']):
            if subprocess.run([*zig, *a], cwd=d).returncode: sys.exit('빌드하지 못했습니다. 위의 오류를 보세요.')
        Path(to).mkdir(parents=True, exist_ok=True); shutil.copy(Path(d) / OUT, to)
    p = Path(to) / OUT; print('만들었습니다:', p, p.stat().st_size, hashlib.sha256(p.read_bytes()).hexdigest()[:12]); return p

if __name__ == '__main__': build(sys.argv[1] if len(sys.argv) > 1 else HERE)
