"""설치·설정 창 빌드
준비: 윈도우 10이나 11, 파이썬 3.9 이상, .NET SDK 8 이상 (이 안의 컴파일러만 쓰고, 내려받는 것은 없다)
실행: python build.py  ->  이 파일 옆에 '게임성 개선 모듈팩.exe'가 생긴다
창은 옆에 files 폴더가 있어야 열린다. Releases에서 받은 묶음의 exe와 바꿔 넣으면 된다"""
import shutil, struct, subprocess, sys, tempfile, zlib
from pathlib import Path
VERSION = '1.3.1'
FOUR = '.'.join((VERSION.split('.') + ['0'] * 3)[:4])  # 윈도우는 숫자 네 칸
APP = '게임성 개선 모듈팩'  # 이름에 버전 번호를 안 넣음: 새 버전을 받아도 바로가기가 그대로 되게
WIN = Path(__file__).resolve().parent
FX = Path('C:/Windows/Microsoft.NET/Framework64/v4.0.30319')
REFS = 'mscorlib System System.Core System.Xml System.Xaml System.Net.Http System.Web.Extensions System.IO.Compression System.IO.Compression.FileSystem WPF/WindowsBase WPF/PresentationCore WPF/PresentationFramework'.split()
def icon():
    """네 칸짜리 모듈 그림. 하늘 셋과 짝색 하나. 색은 창과 같음"""
    def png(n):
        k = 4; N = n * k; a = bytearray()
        def inside(x, y, l, t, r, b, q):  # 모서리가 둥근 네모
            if not (l <= x < r and t <= y < b): return False
            cx = min(max(x, l + q), r - q); cy = min(max(y, t + q), b - q); return (x - cx) ** 2 + (y - cy) ** 2 <= q * q or l + q <= x < r - q or t + q <= y < b - q
        cells = [(.2, .2, (139, 216, 253)), (.53, .2, (139, 216, 253)), (.2, .53, (139, 216, 253)), (.53, .53, (249, 205, 152))]
        def at(x, y):
            u, v = (x + .5) / N, (y + .5) / N
            if not inside(u, v, .02, .02, .98, .98, .2): return (0, 0, 0, 0)
            for l, t, c in cells:
                if inside(u, v, l, t, l + .27, t + .27, .06): return (*c, 255)
            return (7, 58, 82, 255)
        big = [[at(x, y) for x in range(N)] for y in range(N)]
        for y in range(n):
            a.append(0)
            for x in range(n):
                s = [big[y * k + j][x * k + i] for j in range(k) for i in range(k)]; al = sum(p[3] for p in s)
                a += bytes([*(round(sum(p[c] * p[3] for p in s) / al) if al else 0 for c in range(3)), round(al / k / k)])
        ch = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
        return b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 6, 0, 0, 0)) + ch(b'IDAT', zlib.compress(bytes(a), 9)) + ch(b'IEND', b'')
    im = [(n, png(n)) for n in (16, 20, 24, 32, 48, 64, 256)]; at = 6 + 16 * len(im); h = struct.pack('<HHH', 0, 1, len(im)); d = b''
    for n, b in im: h += struct.pack('<BBBBHHII', n % 256, n % 256, 0, 0, 1, 32, len(b), at + len(d)); d += b
    return h + d
def compile(out, sources, target='winexe', extra=()):
    sdk = [l.split() for l in subprocess.run(['dotnet', '--list-sdks'], capture_output=True, text=True).stdout.splitlines()][-1]
    csc = Path(' '.join(sdk[1:]).strip('[]')) / sdk[0] / 'Roslyn/bincore/csc.dll'
    with tempfile.TemporaryDirectory() as d:
        d = Path(d); info = d / 'Info.cs'; ico = d / 'app.ico'
        if not (WIN / 'app.ico').exists(): (WIN / 'app.ico').write_bytes(icon())
        shutil.copyfile(WIN / 'app.ico', ico)
        info.write_text(f'''using System.Reflection; using System.Runtime.Versioning;
[assembly: AssemblyTitle("{APP} (삼국지14 PK CE 비공식 유저 모드 설치와 설정)")] [assembly: AssemblyProduct("{APP}")] [assembly: AssemblyCopyright("Copyright (c) 2026 echoes. MIT License")]
[assembly: AssemblyVersion("{FOUR}")] [assembly: AssemblyFileVersion("{FOUR}")] [assembly: AssemblyInformationalVersion("{VERSION}")] [assembly: TargetFramework(".NETFramework,Version=v4.7.2")]''', 'utf-8')
        r = subprocess.run(['dotnet', str(csc), '/nologo', '/noconfig', '/nostdlib', '/deterministic', '/optimize', '/langversion:12', '/utf8output', f'/pathmap:{WIN}=.,{d}=.', f'/target:{target}', f'/out:{out}',
                            f'/win32icon:{ico}', f'/win32manifest:{WIN / "app.manifest"}', *(f'/r:{FX / (x + ".dll")}' for x in REFS), *extra, str(info), *map(str, sources)], capture_output=True, text=True, encoding='utf-8')
    if r.stdout.strip(): print(r.stdout.strip())
    if r.returncode: sys.exit('창을 못 만듦')
def build(out): compile(out, [WIN / 'Core.cs', WIN / 'Window.cs'], extra=[f'/resource:{WIN / "style.xaml"},style.xaml'])
if __name__ == '__main__': build(WIN / f'{APP}.exe'); print('만들었습니다:', WIN / f'{APP}.exe')
