/* 게임성 개선 모듈팩 로더 (삼국지14 PK CE 유저 모드)
   게임 폴더에 윈도우 DLL과 같은 이름으로 놓인다. 하는 일은 셋뿐이다.
   1. 진짜 윈도우 DLL(System32)을 불러, 게임이 부르는 함수를 그대로 넘겨준다.
   2. 게임 폴더에 있는 우리 모듈을 차례로 켠다. 없는 것은 건너뛴다.
   3. 무엇을 켰는지 SAN14_ModulePack_log.txt에 적는다.
   인터넷, 레지스트리, 남의 파일은 건드리지 않는다.

   같은 소스로 두 이름을 만든다(build.py): MFReadWrite.dll, 그 이름이 이미 쓰이면 VERSION.dll */
#include <windows.h>

#ifdef AS_VERSION
#define SELF "VERSION.dll"
#define REAL L"\\version.dll"
#define MISSING 0                     /* 진짜 쪽에 없는 함수를 부르면 돌려줄 값: 실패 */
#define FUNCS(X) X(0,GetFileVersionInfoA) X(1,GetFileVersionInfoByHandle) X(2,GetFileVersionInfoExA) \
  X(3,GetFileVersionInfoExW) X(4,GetFileVersionInfoSizeA) X(5,GetFileVersionInfoSizeExA) \
  X(6,GetFileVersionInfoSizeExW) X(7,GetFileVersionInfoSizeW) X(8,GetFileVersionInfoW) \
  X(9,VerFindFileA) X(10,VerFindFileW) X(11,VerInstallFileA) X(12,VerInstallFileW) \
  X(13,VerLanguageNameA) X(14,VerLanguageNameW) X(15,VerQueryValueA) X(16,VerQueryValueW)
#define COUNT 17
#else
#define SELF "MFReadWrite.dll"
#define REAL L"\\MFReadWrite.dll"
#define MISSING 0x80004001            /* E_NOTIMPL */
#define FUNCS(X) X(0,DllCanUnloadNow) X(1,DllGetClassObject) X(2,MFCreateSinkWriterFromMediaSink) \
  X(3,MFCreateSinkWriterFromURL) X(4,MFCreateSourceReaderFromByteStream) \
  X(5,MFCreateSourceReaderFromMediaSource) X(6,MFCreateSourceReaderFromURL)
#define COUNT 7
#endif

__attribute__((used)) void *fp[COUNT];
#define STUB(i,n) __asm__(".text\n.globl p_" #n "\np_" #n ":\n jmp *fp+8*" #i "(%rip)\n");
FUNCS(STUB)
#define NAME(i,n) #n,
static const char *const names[COUNT] = {FUNCS(NAME)};
static UINT_PTR WINAPI missing(void) { return MISSING; }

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

/* dir은 '\'로 끝나는 게임 폴더, tail은 그 뒤 자리 */
static void load_one(wchar_t *dir, wchar_t *tail, const char *s, int n) {
  char name[64]; lstrcpynA(name, s, n + 1);
  put(name); put(": ");               /* 켜다가 게임이 꺼지면 여기까지만 남아 누구 탓인지 보인다 */
  for (int i = 0; i <= n; i++) tail[i] = (unsigned char)name[i];
  if (GetFileAttributesW(dir) == INVALID_FILE_ATTRIBUTES) put("없음, 건너뜀\r\n");
  else if (LoadLibraryW(dir)) put("켜짐\r\n");
  else { char m[64]; wsprintfA(m, "못 켬 (오류 %lu)\r\n", GetLastError()); put(m); }
}

static DWORD WINAPI load_modules(LPVOID unused) {
  (void)unused;
  static wchar_t p[PATH_MAX_W + 80]; wchar_t *s = NULL;
  DWORD len = GetModuleFileNameW(NULL, p, PATH_MAX_W);
  if (!len || len >= PATH_MAX_W) return 0;
  for (wchar_t *q = p; *q; q++) if (*q == L'\\') s = q + 1;
  if (!s || lstrcmpiW(s, L"SAN14CE_KO.exe")) return 0;   /* 게임에서만 켠다 */
  SetThreadErrorMode(SEM_FAILCRITICALERRORS, NULL);

  lstrcpyW(s, L"SAN14_ModulePack_log.txt");
  out = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  put("\xEF\xBB\xBF게임성 개선 모듈팩 로더 " LOADER_VERSION " (" SELF ")\r\n");

  /* 모듈 목록. 파일이 없으면 친애 혐오 하나. 나중에 모듈이 늘어도 이 로더는 그대로 쓴다 */
  static char list[4096]; DWORD n = 0;
  lstrcpyW(s, L"SAN14_ModulePack.txt");
  HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
  if (f == INVALID_HANDLE_VALUE) load_one(p, s, "SAN14_Sympathy.dll", 18);
  else {
    if (!ReadFile(f, list, sizeof list - 1, &n, NULL)) n = 0;
    CloseHandle(f);
    DWORD bom = n >= 3 && list[0] == '\xEF' && list[1] == '\xBB' && list[2] == '\xBF' ? 3 : 0;  /* 메모장이 붙이는 표시 */
    for (DWORD i = bom, j; i < n; i = j + 1) {
      for (j = i; j < n && list[j] != '\n' && list[j] != '\r'; j++) {}
      DWORD e = j; while (e > i && (list[e - 1] == ' ' || list[e - 1] == '\t')) e--;
      if (ours(list + i, (int)(e - i))) load_one(p, s, list + i, (int)(e - i));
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
      fp[i] = a.p ? a.p : (void *)missing;
    }
    DisableThreadLibraryCalls(self);
    HANDLE t = CreateThread(NULL, 0, load_modules, NULL, 0, NULL);
    if (t) CloseHandle(t);
  }
  return TRUE;
}
