/* 게임성 개선 모듈팩 로더 (삼국지14 PK CE 유저 모드)
   게임 폴더에 윈도우 DLL과 같은 이름으로 놓인다. 하는 일은 셋뿐이다.
   1. 진짜 윈도우 DLL(System32)을 불러, 게임이 부르는 함수를 그대로 넘겨준다.
   2. 게임 폴더의 '게임성 개선 모듈팩' 폴더에 있는 우리 모듈을 차례로 켠다. 없는 것은 건너뛴다.
   3. 무엇을 켰는지 그 폴더의 SAN14_ModulePack_log.txt에 적는다.
   윈도우는 이 파일을 게임 폴더 맨 위에서만 찾으므로, 이 파일만 밖에 두고 나머지는 모두 그 폴더에 모은다.
   1.1까지의 모듈팩은 모듈을 게임 폴더 맨 위에 두었다. 폴더 안에 없으면 그 옛 자리도 본다.
   인터넷, 레지스트리, 남의 파일은 건드리지 않는다.

   같은 소스로 세 이름을 만든다(build.py): MFReadWrite.dll, 그 이름이 이미 쓰이면 dxva2.dll.
   VERSION.dll은 1.2.4까지의 둘째 이름. 옛 창이 업데이트할 때 찾으므로 묶음에는 계속 넣는다 */
#include <windows.h>

/* X(차례, 이름, 진짜 쪽에 없는 함수를 부르면 돌려줄 실패 값). B: BOOL이나 크기라 0, H: HRESULT라 E_NOTIMPL */
#define B 0
#define H 0x80004001
#if defined AS_DXVA2
#define SELF "dxva2.dll"
#define REAL L"\\dxva2.dll"
#define FUNCS(X) X(0,CapabilitiesRequestAndCapabilitiesReply,B) X(1,DXVA2CreateDirect3DDeviceManager9,H) \
  X(2,DXVA2CreateVideoService,H) X(3,DXVAHD_CreateDevice,H) X(4,DegaussMonitor,B) \
  X(5,DestroyPhysicalMonitor,B) X(6,DestroyPhysicalMonitors,B) X(7,GetCapabilitiesStringLength,B) \
  X(8,GetMonitorBrightness,B) X(9,GetMonitorCapabilities,B) X(10,GetMonitorColorTemperature,B) \
  X(11,GetMonitorContrast,B) X(12,GetMonitorDisplayAreaPosition,B) X(13,GetMonitorDisplayAreaSize,B) \
  X(14,GetMonitorRedGreenOrBlueDrive,B) X(15,GetMonitorRedGreenOrBlueGain,B) \
  X(16,GetMonitorTechnologyType,B) X(17,GetNumberOfPhysicalMonitorsFromHMONITOR,B) \
  X(18,GetNumberOfPhysicalMonitorsFromIDirect3DDevice9,H) X(19,GetPhysicalMonitorsFromHMONITOR,B) \
  X(20,GetPhysicalMonitorsFromIDirect3DDevice9,H) X(21,GetTimingReport,B) \
  X(22,GetVCPFeatureAndVCPFeatureReply,B) X(23,OPMGetVideoOutputForTarget,H) \
  X(24,OPMGetVideoOutputsFromHMONITOR,H) X(25,OPMGetVideoOutputsFromIDirect3DDevice9Object,H) \
  X(26,RestoreMonitorFactoryColorDefaults,B) X(27,RestoreMonitorFactoryDefaults,B) \
  X(28,SaveCurrentMonitorSettings,B) X(29,SaveCurrentSettings,B) X(30,SetMonitorBrightness,B) \
  X(31,SetMonitorColorTemperature,B) X(32,SetMonitorContrast,B) X(33,SetMonitorDisplayAreaPosition,B) \
  X(34,SetMonitorDisplayAreaSize,B) X(35,SetMonitorRedGreenOrBlueDrive,B) \
  X(36,SetMonitorRedGreenOrBlueGain,B) X(37,SetVCPFeature,B)
#define COUNT 38
#elif defined AS_VERSION
#define SELF "VERSION.dll"
#define REAL L"\\version.dll"
#define FUNCS(X) X(0,GetFileVersionInfoA,B) X(1,GetFileVersionInfoByHandle,B) X(2,GetFileVersionInfoExA,B) \
  X(3,GetFileVersionInfoExW,B) X(4,GetFileVersionInfoSizeA,B) X(5,GetFileVersionInfoSizeExA,B) \
  X(6,GetFileVersionInfoSizeExW,B) X(7,GetFileVersionInfoSizeW,B) X(8,GetFileVersionInfoW,B) \
  X(9,VerFindFileA,B) X(10,VerFindFileW,B) X(11,VerInstallFileA,B) X(12,VerInstallFileW,B) \
  X(13,VerLanguageNameA,B) X(14,VerLanguageNameW,B) X(15,VerQueryValueA,B) X(16,VerQueryValueW,B)
#define COUNT 17
#else
#define SELF "MFReadWrite.dll"
#define REAL L"\\MFReadWrite.dll"
#define FUNCS(X) X(0,DllCanUnloadNow,H) X(1,DllGetClassObject,H) X(2,MFCreateSinkWriterFromMediaSink,H) \
  X(3,MFCreateSinkWriterFromURL,H) X(4,MFCreateSourceReaderFromByteStream,H) \
  X(5,MFCreateSourceReaderFromMediaSource,H) X(6,MFCreateSourceReaderFromURL,H)
#define COUNT 7
#endif

__attribute__((used)) void *fp[COUNT];
#define STUB(i,n,f) __asm__(".text\n.globl p_" #n "\np_" #n ":\n jmp *fp+8*" #i "(%rip)\n");
FUNCS(STUB)
#define NAME(i,n,f) #n,
static const char *const names[COUNT] = {FUNCS(NAME)};
#define FAIL(i,n,f) f,
static const DWORD fails[COUNT] = {FUNCS(FAIL)};
static UINT_PTR WINAPI none(void) { return B; }
static UINT_PTR WINAPI none_hr(void) { return H; }

#define PATH_MAX_W 1024
static HANDLE out = INVALID_HANDLE_VALUE;
static void put(const char *s) { DWORD n; if (out != INVALID_HANDLE_VALUE) WriteFile(out, s, lstrlenA(s), &n, NULL); }

/* 우리 모듈 이름만 받는다: SAN14_로 시작, .dll로 끝, 영문·숫자·_ - . 만. 폴더는 못 적는다 */
static BOOL ours(const char *s, int n) {
  if (n < 11 || n > 60) return FALSE;
  for (int i = 0; i < n; i++) { char c = s[i];
    if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '-' || c == '.')) return FALSE; }
  char t[64]; lstrcpynA(t, s, n + 1);
  if (lstrcmpiA(t + n - 4, ".dll")) return FALSE;
  t[6] = 0; return !lstrcmpiA(t, "SAN14_");
}

#define PACK L"게임성 개선 모듈팩\\"
static wchar_t p[PATH_MAX_W + 120], *s;   /* p: 게임 폴더로 시작하는 경로, s: 그 뒤 자리 */

/* 모듈팩 폴더의 것을 먼저, 없으면 게임 폴더 맨 위의 것을 p에 적는다. 돌려주는 값: 있는가 */
static BOOL find(const wchar_t *name) {
  lstrcpyW(s, PACK); lstrcatW(s, name); if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) return TRUE;
  lstrcpyW(s, name); return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES;
}

static void load_one(const char *text, int n) {
  char name[64]; wchar_t w[64]; lstrcpynA(name, text, n + 1);
  put(name); put(": ");               /* 켜다가 게임이 꺼지면 여기까지만 남아 누구 탓인지 보인다 */
  for (int i = 0; i <= n; i++) w[i] = (unsigned char)name[i];
  if (!find(w)) put("없음, 건너뜀\r\n");
  else if (LoadLibraryW(p)) put("켜짐\r\n");
  else { char m[64]; wsprintfA(m, "못 켬 (오류 %lu)\r\n", GetLastError()); put(m); }
}

static DWORD WINAPI load_modules(LPVOID unused) {
  (void)unused;
  DWORD len = GetModuleFileNameW(NULL, p, PATH_MAX_W);
  if (!len || len >= PATH_MAX_W) return 0;
  for (wchar_t *q = p; *q; q++) if (*q == L'\\') s = q + 1;
  if (!s || lstrcmpiW(s, L"SAN14CE_KO.exe")) return 0;   /* 게임에서만 켠다 */
  SetThreadErrorMode(SEM_FAILCRITICALERRORS, NULL);

  lstrcpyW(s, PACK); DWORD a = GetFileAttributesW(p);
  if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) *s = 0;
  lstrcatW(s, L"SAN14_ModulePack_log.txt");
  out = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  put("\xEF\xBB\xBF게임성 개선 모듈팩 로더 " LOADER_VERSION " (" SELF ")\r\n");

  /* 모듈 목록. 파일이 없으면 친애 혐오 하나. 나중에 모듈이 늘어도 이 로더는 그대로 쓴다 */
  static char list[4096]; DWORD n = 0; HANDLE f = INVALID_HANDLE_VALUE;
  if (find(L"SAN14_ModulePack.txt")) f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
  if (f == INVALID_HANDLE_VALUE) load_one("SAN14_Sympathy.dll", 18);
  else {
    if (!ReadFile(f, list, sizeof list - 1, &n, NULL)) n = 0;
    CloseHandle(f);
    DWORD bom = n >= 3 && list[0] == '\xEF' && list[1] == '\xBB' && list[2] == '\xBF' ? 3 : 0;  /* 메모장이 붙이는 표시 */
    for (DWORD i = bom, j; i < n; i = j + 1) {
      for (j = i; j < n && list[j] != '\n' && list[j] != '\r'; j++) {}
      DWORD e = j; while (e > i && (list[e - 1] == ' ' || list[e - 1] == '\t')) e--;
      if (ours(list + i, (int)(e - i))) load_one(list + i, (int)(e - i));
    }
  }
  if (out != INVALID_HANDLE_VALUE) { CloseHandle(out); out = INVALID_HANDLE_VALUE; }
  return 0;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD why, LPVOID r) {
  (void)r;
  if (why == DLL_PROCESS_ATTACH) {
    wchar_t p[MAX_PATH + 20]; UINT len = GetSystemDirectoryW(p, MAX_PATH);
    if (!len || len >= MAX_PATH) return FALSE;
    lstrcatW(p, REAL);
    HMODULE real = LoadLibraryW(p);
    if (!real) return FALSE;
    for (int i = 0; i < COUNT; i++) {
      union { FARPROC f; void *p; } a; a.f = GetProcAddress(real, names[i]);
      fp[i] = a.p ? a.p : fails[i] ? (void *)none_hr : (void *)none;
    }
    DisableThreadLibraryCalls(self);
    HANDLE t = CreateThread(NULL, 0, load_modules, NULL, 0, NULL);
    if (t) CloseHandle(t);
  }
  return TRUE;
}
