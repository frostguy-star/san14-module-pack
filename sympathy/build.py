"""친애 혐오 모드 빌드
준비: 파이썬 3.9 이상, 그리고  pip install ziglang==0.17.1
실행: python build.py  ->  이 파일 옆에 SAN14_Sympathy.dll 이 생긴다"""
import shutil, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = 'SAN14_Sympathy.dll'
SOURCES = ['sympathy.c', 'sympathy_rules.c', 'sympathy_history.c']
OPTIONS = ['-target', 'x86_64-windows-gnu', '-shared', '-O2', '-s', '-Wall', '-Wextra', '-Wno-cast-function-type']

with tempfile.TemporaryDirectory() as d:  # 폴더 이름에 한글이 있으면 컴파일러가 못 읽을 때가 있어, 임시 폴더에 복사해 만든다
    for f in (HERE / 'src').glob('*.*'):
        shutil.copy(f, d)
    zig = [sys.executable, '-m', 'ziglang']
    r = subprocess.run([*zig, 'rc', '/:auto-includes', 'none', '/fo', 'sympathy.res', 'sympathy.rc'], cwd=d)  # 파일에 적히는 이름과 버전
    r = r if r.returncode else subprocess.run([*zig, 'cc', *OPTIONS, '-o', OUT, *SOURCES, 'sympathy.res', '-luser32'], cwd=d)
    if r.returncode:
        sys.exit('빌드하지 못했습니다. 위의 오류를 보세요.')
    shutil.copy(Path(d) / OUT, HERE)
print('만들었습니다:', HERE / OUT)
