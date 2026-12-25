/* 그래픽 조절 모듈 (삼국지14 PK CE 유저 모드)
   게임은 매 화면 RVA 17C60에서 지도 화면의 그래픽 값을 환경 객체에 모두 새로 적고, 그 객체의 가상 함수 칸 0x418(C41EE0)로 확정한다.
   그 칸 하나를 hook_commit으로 바꿔, 확정 직전에 설정한 만큼만 줄여 적는다.
   - 게임이 매 화면 다시 적는 값만 건드린다. 그래서 끄면 다음 화면에 저절로 원래대로 돌아온다.
   - 게임 스레드는 값 바꾸기와 시간 재기만 한다. 설정 읽기, 단축키, 창 제목, 기록은 모두 따로 도는 스레드(worker)가 한다.
   - 다른 모드가 그 칸을 먼저 쓰고 있거나 게임 판본이 다르면 아무것도 하지 않는다. */
#include <windows.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "ini_default.h"               /* build.py가 graphics.ini로 만든다 */

#define VERSION     "0.4"
#define EXP_TIME    0x6AD06F53u        /* 맞는 게임: 빌드 25953386 */
#define EXP_SIZE    0x2A02000u
#define RVA_SLOT    0x16B66F8u         /* 환경 객체 함수표의 '확정' 칸 */
#define RVA_COMMIT  0xC41EE0u
#define RVA_SET_LO  0x17C60u           /* 지도 화면의 그래픽 값을 적는 함수 */
#define RVA_SET_HI  0x184F2u
#define RVA_FRAME   0x27D4258u
#define RVA_ZOOM    (0x1B654A0u + 0x288)
#define RVA_CG      (0x1A49C90u + 0x6C)

enum { SHADOW, CORNER, BLOOM, BLUR, HAZE, CLOUD, SUN, WATER, ITEMS };
static const wchar_t *const item_name[ITEMS + 1] = { L"그림자 거리", L"구석 음영", L"빛 번짐", L"먼 곳 흐림", L"땅안개", L"구름 세밀함", L"햇빛 퍼짐", L"물 표면", L"모두 함께" };
static const int item_default[ITEMS] = { 100, 100, 100, 100, 100, 100, 100, 100 };   /* 배포 기본값은 모두 게임 원래대로 */

static BYTE *base;
static wchar_t dir[MAX_PATH + 40], ini[MAX_PATH + 80];
static volatile LONG level[ITEMS];     /* 항목마다 남기는 양 0~100. worker가 적고 게임 스레드가 읽는다 */
static volatile LONG enabled = 1, bypass;   /* 설정의 켬/끔, 단축키로 잠깐 원래대로 */

/* ---------- 게임 스레드 ---------- */
typedef void (*Commit)(BYTE *, void *);
static Commit next_commit;
static double freq;
#define F(o) (*(float *)(cam + (o)))
#define I(o) (*(int *)(cam + (o)))

/* 환경 객체에 방금 적힌 원래 값을 줄인다. p는 남기는 비율 */
static void apply_item(BYTE *cam, int item, int percent) {
  if (percent >= 100) return;
  float p = percent <= 0 ? 0 : percent / 100.0f;
  switch (item) {
  case SHADOW:                         /* 768 시작 < 764 옅어지기 시작 < 760 끝 */
    if (!percent) { I(0x774) = 0; break; }
    if (F(0x764) > F(0x768) && F(0x760) > F(0x764)) {
      F(0x764) = F(0x768) + (F(0x764) - F(0x768)) * p;
      F(0x760) = F(0x768) + (F(0x760) - F(0x768)) * p;
    }
    break;
  case CORNER:                         /* SSAO 반경, 세기 */
    F(0xCC4) *= p; F(0xCD8) *= p;
    if (!percent) I(0xCE4) = 0;
    break;
  case BLOOM:                          /* 번짐, 렌즈 반사, 반사 조각 수 */
    F(0x30) *= p; F(0x38) *= p;
    if (I(0x1090) > 0) I(0x1090) = (int)(I(0x1090) * p + 0.5f);
    break;
  case BLUR: I(0x106C) = 0; F(0x1070) = -1.0f; break;
  case HAZE: I(0x5B4) = I(0x5C0) = I(0x5DC) = I(0x654) = 0; break;
  case CLOUD: if (I(0x408) > 1) I(0x408) = 1; if (I(0x514) < 2) I(0x514) = 2; break;
  case SUN: F(0xD80) *= p; break;
  case WATER:                          /* 물결을 그리는 거리, 굴절 */
    if (F(0x8AC) > 5000) F(0x8AC) = 5000 + (F(0x8AC) - 5000) * p;
    if (F(0x878) > 1) F(0x878) = 1 + (F(0x878) - 1) * p;
    break;
  }
}

/* 재기: 줄인 항목마다 '원래'와 '줄임'을 번갈아 보이며 한 화면 시간을 잰다 */
#define SETTLE 0.7
#define MEASURE 2.3
enum { IDLE, RUN, DONE, GAVE_UP };
#define ROUNDS_MAX 6
static struct {
  volatile LONG state, step, still;    /* still 0이면 화면이 움직이는 중 */
  int tests, rounds, item[ITEMS + 1], half, level[ITEMS];
  double t, sum, total, first; int frames, hitches, moves, zoom, cg; float pos[3];
  double before[ITEMS + 1][ROUNDS_MAX], saved[ITEMS + 1][ROUNDS_MAX];
} m;
static volatile LONG command;          /* worker가 1(시작), 2(그만)를 적으면 게임 스레드가 받아 간다 */

static void half(int h) { m.half = h; m.t = m.sum = 0; m.frames = 0; }
static void begin(BYTE *cam) {
  m.tests = 0;
  for (int i = 0; i < ITEMS; i++) if ((m.level[i] = level[i]) < 100) m.item[m.tests++] = i;
  if (!m.tests) { m.state = GAVE_UP; return; }
  if (m.tests > 1) m.item[m.tests++] = ITEMS;
  m.rounds = 27 / m.tests; m.rounds = m.rounds < 3 ? 3 : m.rounds > ROUNDS_MAX ? ROUNDS_MAX : m.rounds;
  m.total = 0; m.hitches = m.moves = 0; m.still = 1; m.step = 0; half(0);
  m.zoom = *(int *)(base + RVA_ZOOM); m.cg = *(int *)(base + RVA_CG); memcpy(m.pos, cam + 0x1340, 12);
  m.state = RUN;
}
static int reduced(void) { return m.still ? m.half ^ (m.step / m.tests & 1) : 0; }  /* 홀수 번째 바퀴는 차례를 뒤집어, 천천히 변하는 것을 상쇄한다 */
static void measure(double dt, int moved) {
  m.total += dt;
  if (moved) { if (m.still) { m.still = 0; m.moves++; } half(0); return; }
  m.still = 1;
  if (m.total > 900) { m.state = GAVE_UP; return; }
  if (dt > 0.1) { m.hitches++; return; }
  m.t += dt;
  if (m.t < SETTLE) return;
  m.sum += dt; m.frames++;
  if (m.t < SETTLE + MEASURE) return;
  double ms = m.sum / m.frames * 1000;
  if (!m.half) { m.first = ms; half(1); return; }
  int round = m.step / m.tests, test = m.step % m.tests;
  double before = round & 1 ? ms : m.first, after = round & 1 ? m.first : ms;
  m.before[test][round] = before; m.saved[test][round] = before - after;
  half(0);
  if (m.step + 1 == m.tests * m.rounds) m.state = DONE; else m.step++;
}

static BYTE *main_camera(void) {
  BYTE *f = *(BYTE **)(base + RVA_FRAME), *a = f ? *(BYTE **)(f + 0x78) : NULL;
  return a ? *(BYTE **)(a + 0x20) : NULL;
}
static void hook_commit(BYTE *cam, void *ctx) {
  uintptr_t from = (uintptr_t)__builtin_return_address(0) - (uintptr_t)base;
  if (from - RVA_SET_LO < RVA_SET_HI - RVA_SET_LO && cam && cam == main_camera()) {
    static LONGLONG last; static BYTE view[0x70];
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    double dt = last ? (t.QuadPart - last) / freq : 0; last = t.QuadPart;
    int moved = memcmp(view, cam + 0x1340, sizeof view);      /* 카메라 자리와 방향 */
    if (moved) memcpy(view, cam + 0x1340, sizeof view);
    LONG c = InterlockedExchange(&command, 0);
    if (c == 1 && m.state == IDLE) begin(cam);
    else if (c == 2 && m.state == RUN) m.state = GAVE_UP;
    if (m.state == RUN) measure(dt, moved != 0);
    if (m.state == RUN) {
      int only = m.item[m.step % m.tests];
      if (reduced()) for (int i = 0; i < ITEMS; i++) if (only == ITEMS || only == i) apply_item(cam, i, m.level[i]);
    } else if (enabled && !bypass) for (int i = 0; i < ITEMS; i++) apply_item(cam, i, level[i]);
  }
  next_commit(cam, ctx);
}

/* ---------- worker ---------- */
static void path(wchar_t *o, const wchar_t *name) { _snwprintf(o, MAX_PATH + 79, L"%ls\\%ls", dir, name); o[MAX_PATH + 79] = 0; }
static void append(const wchar_t *file, const wchar_t *text, int fresh) {
  wchar_t p[MAX_PATH + 80]; path(p, file);
  static char u[32768]; int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, u, sizeof u, NULL, NULL) - 1;
  HANDLE h = CreateFileW(p, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, fresh ? CREATE_ALWAYS : OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) return;
  DWORD w; LARGE_INTEGER z; if (GetFileSizeEx(h, &z) && !z.QuadPart) WriteFile(h, "\xEF\xBB\xBF", 3, &w, NULL);
  if (n > 0) WriteFile(h, u, n, &w, NULL);
  CloseHandle(h);
}
static int log_started;
static void note(const wchar_t *fmt, ...) {
  wchar_t a[500], b[560]; va_list v; va_start(v, fmt); _vsnwprintf(a, 499, fmt, v); va_end(v); a[499] = 0;
  SYSTEMTIME s; GetLocalTime(&s);
  _snwprintf(b, 559, L"%02d:%02d:%02d %ls\r\n", s.wHour, s.wMinute, s.wSecond, a); b[559] = 0;
  append(L"켜짐 기록.txt", b, !log_started); log_started = 1;
}

static wchar_t *trim(wchar_t *s) {
  while (*s == L' ' || *s == L'\t') s++;
  wchar_t *e = s + wcslen(s); while (e > s && wcschr(L" \t\r\n", e[-1])) *--e = 0;
  return s;
}
/* 바뀐 때만 다시 읽는다. 저장하는 도중이라 못 열면 다음 번에 다시 본다 */
static int load_config(void) {
  static FILETIME seen; WIN32_FILE_ATTRIBUTE_DATA a;
  if (!GetFileAttributesExW(ini, GetFileExInfoStandard, &a)) {
    if (seen.dwLowDateTime || seen.dwHighDateTime) return 0;
    HANDLE h = CreateFileW(ini, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL); DWORD w;
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, ini_default, sizeof ini_default - 1, &w, NULL); CloseHandle(h); note(L"설정 파일을 새로 만듦"); }
    if (!GetFileAttributesExW(ini, GetFileExInfoStandard, &a)) return 0;
  }
  if (!CompareFileTime(&seen, &a.ftLastWriteTime)) return 0;
  static char raw[65536]; static wchar_t w[65536]; DWORD n = 0; int len;
  HANDLE h = CreateFileW(ini, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
  if (h == INVALID_HANDLE_VALUE) return 0;
  BOOL ok = ReadFile(h, raw, sizeof raw, &n, NULL); CloseHandle(h);
  if (!ok || !n) return 0;             /* 편집기가 비우고 쓰는 중일 수 있다 */
  seen = a.ftLastWriteTime;
  if (n >= 2 && !memcmp(raw, "\xFF\xFE", 2)) { len = (n - 2) / 2; memcpy(w, raw + 2, len * 2); }
  else {
    len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw, n, w, 65535);
    if (!len) len = MultiByteToWideChar(949, 0, raw, n, w, 65535);    /* 옛 메모장 저장 */
  }
  w[len < 65535 ? len : 65535] = 0;
  int v[ITEMS], on = 1; memcpy(v, item_default, sizeof v);
  for (wchar_t *l = w, *e; l && *l; l = e) {
    e = wcschr(l, L'\n'); if (e) *e++ = 0;
    if (*l == 0xFEFF) l++;
    wchar_t *q = wcschr(l, L'='); l = trim(l);
    if (!q || *l == L';' || *l == L'[') continue;
    *q = 0; wchar_t *k = trim(l), *x = trim(q + 1);
    if (!wcscmp(k, L"그래픽 조절")) { on = wcscmp(x, L"끔") != 0; continue; }
    for (int i = 0; i < ITEMS; i++) if (!wcscmp(k, item_name[i])) {
      if (i == BLUR || i == HAZE) { if (!wcscmp(x, L"켬")) v[i] = 100; else if (!wcscmp(x, L"끔")) v[i] = 0; }
      else if (i == CLOUD) { if (!wcscmp(x, L"높게")) v[i] = 100; else if (!wcscmp(x, L"낮게")) v[i] = 0; }
      else { wchar_t *end; long y = wcstol(x, &end, 10); end = trim(end); if (end != x && (!*end || !wcscmp(end, L"%"))) v[i] = y < 0 ? 0 : y > 100 ? 100 : y; }
    }
  }
  for (int i = 0; i < ITEMS; i++) level[i] = v[i];
  enabled = on;
  note(L"설정 읽음: %ls, 그림자 %d, 구석 음영 %d, 번짐 %d, 먼 곳 흐림 %d, 땅안개 %d, 구름 %d, 햇빛 %d, 물 %d", on ? L"켬" : L"끔", v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
  return 1;
}

static HWND game_window;
static wchar_t old_title[256]; static ULONGLONG title_until;
static void send_title(const wchar_t *t) { DWORD_PTR r; SendMessageTimeoutW(game_window, WM_SETTEXT, 0, (LPARAM)t, SMTO_ABORTIFHUNG, 200, &r); }
static void title(int seconds, const wchar_t *fmt, ...) {
  wchar_t t[300]; va_list v; va_start(v, fmt); _vsnwprintf(t, 299, fmt, v); va_end(v); t[299] = 0;
  if (!game_window) return;
  if (!title_until && GetWindowTextW(game_window, old_title, 256) <= 0) return;
  title_until = GetTickCount64() + seconds * 1000ULL; send_title(t);
}
static void title_back(void) { if (title_until && GetTickCount64() >= title_until) { send_title(old_title); title_until = 0; } }

static double fps(double ms) { return ms > 0 ? 1000 / ms : 0; }
static void report(void) {
  static wchar_t o[8000]; int n = 0; double b = 0, all = 0; RECT r = { 0 }; SYSTEMTIME s; GetLocalTime(&s); GetClientRect(game_window, &r);
#define P(...) n += _snwprintf(o + n, 7999 - n, __VA_ARGS__)
  for (int i = 0; i < m.tests; i++) for (int j = 0; j < m.rounds; j++) b += m.before[i][j] / (m.tests * m.rounds);
  P(L"==== %04d-%02d-%02d %02d:%02d 그래픽 조절 " VERSION "\r\n", s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute);
  P(L"그래픽 단계 %d (0 상), 확대 %d (0 가까이 ~ 4 멀리), 창 %ldx%ld, 카메라 %.0f %.0f %.0f\r\n", m.cg, m.zoom, r.right, r.bottom, m.pos[0], m.pos[1], m.pos[2]);
  P(L"화면이 움직여 다시 잰 횟수 %d, 뺀 끊김 %d\r\n원래 그래픽: 한 화면 %.2fms, %.1f FPS\r\n항목 | 남긴 양 | 줄어든 ms | 오른 FPS | 흔들림 | 한 번씩 잰 값\r\n", m.moves, m.hitches, b, fps(b));
  for (int i = 0; i < m.tests; i++) {
    double d = 0, q = 0; for (int j = 0; j < m.rounds; j++) d += m.saved[i][j] / m.rounds;
    for (int j = 0; j < m.rounds; j++) q += (m.saved[i][j] - d) * (m.saved[i][j] - d);
    q = sqrt(q / (m.rounds - 1) / m.rounds);
    if (m.item[i] == ITEMS || m.tests == 1) all = d;
    P(L"%ls | ", item_name[m.item[i]]); if (m.item[i] < ITEMS) P(L"%d", m.level[m.item[i]]); else P(L"-");
    P(L" | %+.2f | %+.1f | ±%.2f |", d, fps(b - d) - fps(b), q); for (int j = 0; j < m.rounds; j++) P(L" %+.2f", m.saved[i][j]); P(L"\r\n");
  }
  if (b > 16.5 && b < 16.85) P(L"주의: 60 제한에 걸린 것 같아 차이가 작게 나올 수 있음\r\n");
  P(L"\r\n"); append(L"재기 결과.txt", o, 0);
  title(90, L"[다 쟀습니다 · 원래 %.1f → 지금 설정 %.1f FPS]", fps(b), fps(b - all));
}

static void keys(void) {
  static int was; int k = 0;
  if (GetAsyncKeyState(VK_CONTROL) & 0x8000 && GetAsyncKeyState(VK_SHIFT) & 0x8000)
    k = (GetAsyncKeyState(VK_F7) & 0x8000 ? 1 : 0) | (GetAsyncKeyState(VK_F8) & 0x8000 ? 2 : 0);
  int down = k & ~was; was = k;
  if (!down || !enabled) return;
  HWND w = GetForegroundWindow(); DWORD pid = 0; if (w) GetWindowThreadProcessId(w, &pid);
  if (pid != GetCurrentProcessId()) return;
  if (w != game_window) { if (title_until) { send_title(old_title); title_until = 0; } game_window = w; }
  if (down & 1) { command = m.state == RUN ? 2 : 1; return; }
  if (m.state != IDLE) return;
  int cut = 0; for (int i = 0; i < ITEMS; i++) cut |= level[i] < 100;
  if (!cut) { bypass = 0; title(5, L"[그래픽: 모든 설정이 게임 원래대로라 견줄 것이 없습니다]"); return; }
  bypass = !bypass;
  title(5, bypass ? L"[그래픽: 게임 원래대로]" : L"[그래픽: 설정한 만큼 줄임]");
}
static void watch_measure(void) {
  static LONG step = -1, still = 1; LONG s = m.state;
  if (s == IDLE) return;
  if (s == RUN) {
    if (step == m.step && still == m.still) return;
    if (step < 0) MessageBeep(MB_ICONASTERISK);
    step = m.step; still = m.still;
    if (!still) title(900, L"[화면이 움직였습니다 · 가만히 두면 이어서 잽니다]");
    else title(900, L"[그래픽 재는 중 %ld/%d · %ls · 화면을 움직이지 마세요]", step + 1, m.tests * m.rounds, item_name[m.item[step % m.tests]]);
    return;
  }
  if (s == DONE) report(); else title(8, m.tests ? L"[재기를 그만뒀습니다]" : L"[원래대로인 설정뿐이라 잴 것이 없습니다]");
  MessageBeep(MB_ICONASTERISK); step = -1; still = 1; bypass = 0;
  InterlockedExchange(&m.state, IDLE);
}

/* 게임이 풀린 뒤 칸이 원래 함수를 가리키면 바꾼다. 1 바꿈, 0 아직, -1 못 바꿈 */
static int install(void) {
  void **slot = (void **)(base + RVA_SLOT), *want = base + RVA_COMMIT; DWORD old, x; LARGE_INTEGER f;
  if (*(void *volatile *)slot != want) return 0;
  QueryPerformanceFrequency(&f); freq = (double)f.QuadPart; next_commit = (Commit)want;
  if (!VirtualProtect(slot, 8, PAGE_READWRITE, &old)) return -1;
  void *was = InterlockedCompareExchangePointer(slot, (void *)hook_commit, want);
  VirtualProtect(slot, 8, old, &x);
  return was == want ? 1 : -1;
}
static int twice(void) {
  wchar_t n[60]; _snwprintf(n, 59, L"SAN14_GraphicsTune_%lu", GetCurrentProcessId()); n[59] = 0;
  return CreateMutexW(NULL, FALSE, n) && GetLastError() == ERROR_ALREADY_EXISTS;
}
static void tick(void) { keys(); watch_measure(); title_back(); }

#ifndef TEST
static DWORD WINAPI worker(LPVOID self) {
  base = (BYTE *)GetModuleHandleW(NULL);
  IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
  DWORD time = nt->FileHeader.TimeDateStamp, size = nt->OptionalHeader.SizeOfImage;
  wchar_t p[MAX_PATH]; DWORD n = GetModuleFileNameW((HMODULE)self, p, MAX_PATH);
  if (!n || n >= MAX_PATH || !wcsrchr(p, L'\\')) return 0;
  *wcsrchr(p, L'\\') = 0;
  if (time != EXP_TIME || size != EXP_SIZE) {     /* 게임이 아닌 프로그램에서는 폴더도 만들지 않는다 */
    wchar_t e[MAX_PATH]; GetModuleFileNameW(NULL, e, MAX_PATH); e[MAX_PATH - 1] = 0; wchar_t *b = wcsrchr(e, L'\\');
    if (!b || _wcsnicmp(b + 1, L"SAN14CE", 7)) return 0;
  }
  _snwprintf(dir, MAX_PATH + 39, L"%ls\\GraphicsTune", p); CreateDirectoryW(dir, NULL); path(ini, L"GraphicsTune.ini");
  note(L"그래픽 조절 " VERSION " 켜짐");
  if (time != EXP_TIME || size != EXP_SIZE) { note(L"게임 판본이 달라 아무것도 안 함: %lX %lX", time, size); return 0; }
  if (twice()) { note(L"이 모듈이 이미 켜져 있어 아무것도 안 함"); return 0; }
  for (int i = 0; i < ITEMS; i++) level[i] = item_default[i];
  load_config();
  int r = 0;
  for (int i = 0; i < 6000 && !(r = install()); i++) Sleep(20);      /* 게임이 풀리기를 2분까지 기다린다 */
  if (r != 1) { note(L"자리가 예상과 다름. 다른 모드가 먼저 쓰는 것 같아 아무것도 안 함: %p", *(void **)(base + RVA_SLOT)); return 0; }
  note(L"준비 끝");
  for (unsigned i = 0;; i++) { Sleep(30); tick(); if (i % 16 == 0) load_config(); }
}
BOOL WINAPI DllMain(HINSTANCE self, DWORD why, LPVOID unused) {
  (void)unused;
  if (why == DLL_PROCESS_ATTACH) {
    HMODULE pin; DisableThreadLibraryCalls(self);
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)self, &pin);
    HANDLE h = CreateThread(NULL, 0, worker, self, 0, NULL);
    if (h) CloseHandle(h);
  }
  return TRUE;
}
#endif
