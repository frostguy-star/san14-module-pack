// Sympathy 0.62 '친애 혐오': 1월과 7월마다 무장들의 새 친애·혐오를 정해 게임에 넣는 모드. 게임과 닿는 것은 이 파일뿐이다.
// 게임 값을 바꾸는 일은 넷: 빈 칸에 친애·혐오 넣기(put_pair), 모드가 넣은 친애 끊기(cut_pairs), 인연첩으로 맺거나 혐오 지우기(use_card, use_peace), 새 게임 첫 턴에 비우기(fresh_start, 설정을 켰을 때만).
//   실제로 쓰는 함수는 poke, put_cells, blank 셋뿐이고, 쓰기 전의 값을 확인하고 쓴 뒤에 되읽는다. 게임의 세이브 파일은 건드리지 않는다.
// 소식은 게임의 기록 창에 한 줄씩 띄운다(send_news). 턴 기록(record_시드.bin)과 장부(ledger_시드.txt)는 게임 폴더\Sympathy\기록 에 둔다.
// 빌드(이 폴더의 파일 5개 필요): python -m ziglang cc -target x86_64-windows-gnu -shared -O2 -s -o SAN14_Sympathy.dll sympathy.c sympathy_rules.c sympathy_history.c -luser32
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <wctype.h>
#include "sympathy_history.h"

// ---- 게임 판본과 주소 (게임이 업데이트되면 여기만 고친다) ----
#define EXP_TIME     0x6AD06F53u
#define EXP_SIZE     0x2A02000u
#define RVA_ROOT     0x2780F60u
#define RVA_STATE_VT 0x13D9430u  // CUserStrategyState: 슬롯 2 = 떠남, 슬롯 5 = 매 프레임
#define RVA_FRAME    0x44ED30u
#define RVA_ISTOP    0x572670u
#define RVA_ALLOC    0x3F90E0u
#define RVA_UICTOR   0x866FA0u
#define RVA_PANE_VT  0x1345530u  // CUILayout
#define RVA_TBLCTOR  0x92D020u
#define RVA_BUILD    0x870410u   // 설명서대로 창 만들기
#define RVA_CONTROL  0x92F390u
#define RVA_ONCLICK  0x1A4FB0u
#define RVA_APP      0x14DAE0u   // +0x210 = 자원 관리자 (창을 정리할 때 넘기는 값)
#define RVA_TEXT_VT  0x1688EE0u  // 장면 글자 노드
#define RVA_FONT     0x9337E0u   // (노드, 글씨 크기)
#define RVA_ALIGN    0x933590u   // (노드, 3 왼쪽 / 4 가운데 / 5 오른쪽, 세로 가운데)
#define RVA_COLOR    0x931710u   // (노드, 색 표 번호) 글자는 글자색, 그림은 물들이기
#define RVA_TEXT     0x9333C0u   // (노드, 글)
#define RVA_MEASURE  0xAD78B0u   // (글꼴 묶음, 폭과 높이를 받을 곳, 글, 글꼴 번호, 가로 배율, 세로 배율, 자간, 줄 사이): 재기만 함. RVA_FONT 도 속에서 이것으로 빈칸 하나를 재어, 빈칸이 글씨 크기의 절반이 되게 배율을 정함
// 아래는 창 꾸미기 부품 (인수까지 디컴파일로 확인)
#define RVA_FILL     0x92DAC0u   // (창+0x130, 설명서, 수, 창): RVA_BUILD 의 뒤 절반. 설명서 없이 RVA_BUILD 를 부르면 앞 절반(빈 창)만 함
#define RVA_INK      0x931530u   // (노드, 색 12개): 네 모서리 색(왼위, 오른위, 왼아래, 오른아래) + 글자 테두리 + 그림자. 색은 0xAABBGGRR 이고 선형값(hue 가 바꿔 줌). 그림에는 곱해짐
#define RVA_BUTTON   0x9309C0u   // (창+0x130, 칸, 모양 3 = 게임 표준, 종류 0, 1, 0) -> 단추. 그 칸의 노드 자리에 만들어짐
#define RVA_BTN_VT   0x146B190u  // CCmnButton. +0x188 = 모양 객체, 슬롯 0x1D8 = 글
#define RVA_SKIN_VT  0x146CA08u  // 표준 단추의 모양 객체: 슬롯 0x28 평소, 0x30 마우스 올림, 0x38 누름, 0x70 모습 바꾸기(객체, 단추, 이름)
#define RVA_SKINS    0x1A6C628u  // 모습 이름 6개: 0_normal 1_focus 1_focus_PS4 2_push 3_disable 4_disable_focus
#define RVA_IMAGE_VT 0x168F1D0u  // 장면 그림 노드. 슬롯 0x48 = (노드, 0, 모서리, 그림 안 자리 2개)
#define RVA_LIST_VT  0x16899D8u  // 장면 노드 목록(*(*(창+0x98)+0x10)+0x18): +0x80 한도, +0x82 개수, 슬롯 0x60 = 자리 늘리기. 한도를 넘겨 만들면 튕김
#define RVA_NEWS     0x936980u   // 왼쪽 아래 기록 창에 한 줄
#define RVA_NEWSROOT 0x16FF70u   // 위 함수의 첫 인자
// 자료 위치: 게임 자료의 뿌리(RVA_ROOT)에서 센 자리
#define OFF_PEOPLE   0x73A50     // 무장표 시작. 표 길이는 시작-8
#define OFF_CORPS    0xE0D0      // 군단 포인터 배열. 군단 +0x10 = 세력
#define OFF_CITY     0xDD38      // 도시 포인터 배열 1~51. +0x4E 거점 번호, +0x58 맞닿은 거점 10칸
#define OFF_GATE     0xDED8      // 관문 포인터 배열 1~10 = 거점 0x34~0x3D. 도시·관문 +0x30 = 군단
#define OFF_ARMY     0x7E838     // 부대 1~500. +0x2A 칸 번호. 무장 +0xE4 = 0x3D + 부대 번호
#define OFF_HEX      0xE270      // 칸 48400. +0x12 지역 번호
#define OFF_AREA     0x6CAF0     // 지역 500. +0x34 도시권
#define OFF_FORCE    0xDF30      // 세력 포인터 배열. +0x13+상대 번호 = 우호도 (자기 자신은 100)
#define OFF_GAME     0x871E8     // 진행 객체: +34 년, +36 월, +37 일, +3A 플레이어 세력, +450 지난 날, +45C 시드
#define OFF_TURNS    0x454       // 그 안: 시작한 뒤 지난 순 (32비트)
#define REC          0x1F0

typedef struct { int32_t type, x, y, w, h, pad0, id, pad1; const wchar_t *text; uint64_t pad2; } Desc;
_Static_assert(sizeof(Desc) == 0x30, "desc size");
typedef struct Fn { const void *vt; uintptr_t action; uint64_t pad[5]; struct Fn *self; } Fn;
_Static_assert(sizeof(Fn) == 0x40, "functor size");

typedef uint64_t (*Slot)(void *, void *, void *, void *);
typedef int (*IsTop)(void *);
typedef void *(*Alloc)(size_t);
typedef void (*Ctor)(void *);
typedef uint64_t (*Build)(void *, int, int, int, int, void *, const Desc *, int);
typedef void *(*Control)(void *, int);
typedef void (*OnClick)(void *, int, Fn *);
typedef void *(*App)(void);
typedef int *(*Measure)(void *, int *, const wchar_t *, int, float, float, int, int);
typedef uint64_t (*News)(void *, int kind, int corps, int hex, int, int day, const wchar_t *, const wchar_t *, int face, int, int, int, int);

enum { A_NONE, A_OLDER, A_NEWER, A_CLOSE, A_OURS, A_OTHERS, A_CARD, A_AGAIN, A_PEACE, A_PICK = 20 };  // A_CARD 까지는 단추 순서와 같아야 함. A_AGAIN = 같은 것을 다시 엶, A_PEACE = 인연첩의 친애 맺기와 혐오 지우기를 오감, A_PICK + 줄 = 인연첩 도전
#define WIN_W 1200
#define WIN_H 714
#define ROWS 8
// 새 창 모양의 세로 자리. 위에서부터 제목, 금줄, 목록 여덟 줄, 금줄, 단추, 가는 줄, 설명글
#define HEAD_Y 48
#define LIST_Y 118
#define LIST_GAP 54
#define LIST_H (ROWS * LIST_GAP - 8)
#define FOOT_Y (LIST_Y + ROWS * LIST_GAP + 6)
#define BTN_Y (FOOT_Y + 15)
#define ROW_Y 134
#define ROW_GAP 56
#define ROW_H 52
#define BUTTONS 6
#define TITLE 2                      // 0 틀, 1 바탕 그림, 2 제목 (여기부터 COUNT 까지는 비상용 옛 모양 창의 칸)
#define CELL0 3                      // 글칸 8줄x2
#define FIRST_BTN (CELL0 + ROWS * 2)
#define BAR (FIRST_BTN + BUTTONS)    // 쪽 위치 막대: 바탕, 현재 조각
#define COUNT (BAR + 2)
#define BAR_ID 0x21D                 // 어두운 회색 판
#define THUMB_ID 0x2BA               // 흰 판
#define BG_ID 0x21B                  // 배경 '기본 판'
#define CELL 160
// 게임의 색 표 번호
#define INK_GREY 7                   // afafaf
#define MAX_ROWS 600

typedef struct { short head, a, b; } Row;  // head >= 0: 세력 이름 줄(a = 이어짐, 1000부터는 지난 기록), 나머지는 HEAD_ 와 ROW_ 를 볼 것

static uintptr_t base;
static Slot next_frame, next_leave;
static wchar_t dir[1024], ini[MAX_PATH + 40];
static BYTE *pane;
static int page, pages = 1, side, ready;
static volatile int pending;
static Desc desc[COUNT];
static wchar_t title[200], text[ROWS * 2][CELL];

static uint8_t raw[MAX_PEOPLE * REC];
static Person people[MAX_PEOPLE];
static Result res;
static uint64_t stamp;
static int title_size = 32, head_size = 32, body_size = 28, foot_size = 18, look = 3;  // look: 3 먹과 금(지금 창), 0 옛 모양(지금 창을 못 그릴 때의 비상용)
static int preview_on;  // 설정 '다시 뽑기 화면': 단축키가 오늘 뽑는다면 나올 결과를 엶 (시험용)
static int show_score, all_test;  // 창의 이유 뒤에 점수를 붙임(배포판 기본은 끔) / '한꺼번에 시험'
static BYTE is_head[ROWS * 2];  // 세력 이름 줄
typedef struct { wchar_t tag[16], camp[2][20], a[32], b[32], why[72]; int red, oneway; } Cell;  // 새 창 모양은 한 쌍을 앞 이름, 화살표, 뒷이름, 괄호로 나눠 놓아 저마다 위아래로 나란하다
static Cell trio[ROWS * 2];
static int card_give = 1, card_max = 3, card_rows = ROWS;  // 인연첩: 반기마다 받는 장, 쌓는 한도, 목록 줄 수. 받는 장이 0이면 끔
static double card_odds[4] = { 1, 0.9, 0.78, 0.66 };       // 맺어질 확률: 우리가 가장 큰 다른 세력보다 약함, 비슷, 강함, 압도
static int card_view, card_seen, card_row[ROWS], ncard = -1, card_held;  // 인연첩 화면인가(1 친애 맺기, 2 혐오 지우기) / 그 화면을 그릴 때의 기록 번호 / 목록의 장부 줄들(-1 = 이번 반기 목록이 없음) / 남은 장
static wchar_t card_told[80];
static World world;
static Facts facts;
static int corps_of[MAX_FACTION];  // 군단 -> 세력
static int now_when = -1;          // 마지막으로 기록한 순
static uint16_t now_seed;
static Config cfg;
static wchar_t block_names[2][1024];  // 만들지 않을 쌍: 친애, 혐오
static int ruler[MAX_FACTION];  // 세력의 군주 순번, 없으면 -1
static int turns;  // 지금 갈래의 기록 수
static int year, month, day, player, have;
static char given[MAX_PICK];  // 뽑힌 쌍 중 이미 넣은 것
static int auto_on = 1, auto_show = 1;  // 1월·7월에 자동으로 넣기 / 넣은 뒤 창 열기
static int news_on, news_mine, news_ink = 1;  // 게임 기록 창에: 다른 세력 소식 / 우리 세력 것도 / 이름에 색
static int speed_on;                 // 속도 재기
static wchar_t race_last[100];         // 마지막으로 잰 결과. 창 맨 아래에 보여 줌
static wchar_t wish[256]; static int wish_due;  // 시험 친애: 빠른 시험 때만, '자동'이거나 적은 두 사람을 모드가 넣은 친애로 / 넣을 차례
static int wish_said, tested[6];     // '못 넣음'을 이미 알린 쌍(비트) / 게임을 켠 뒤 통과한 시험: 전장, 처형, 배신, 반기 처리, 소원, 결과 창
static int cut_on = 1, field_need = 3;  // 친애 삭제 / 전장에서 이만큼의 반기를 마주치면 예고 (20점 이상 +2, 둘 다 정예 두 배, 0이면 예고 없이 바로)
static double cut_slain = 1, cut_left = 0.5, cut_field = 0.33;  // 지워질 확률: 처형, 배신, 예고 뒤 또 마주침
static int empty_like = 7;  // 비우고 시작한 판의 모드 친애 칸
static double quick_like = 2, quick_like_end = 0.5, quick_from = 1, quick_hate = 4, quick_hate_end = 1;  // 비우고 빨리 쌓기: 처음 양, 느려진 뒤의 양(둘 다 적어 둔 생성량에 곱함), 느려지기 시작하는 평균 친애
static int start_mode, start_tribe, start_due;  // 새 게임 시작 방식: 0 그대로, 1 비우기, 2 비우고 빨리 쌓기 / 이민족도 비움 / 첫 턴인지 볼 차례
static int far_on, far_years = 5; static double cut_far = 0.5;  // 소원: 기본 끔 / 이만큼(년) 한 번도 못 만나면 / 반기마다 지워질 확률
static int span = 18;  // 한 반기의 순 수. 빠른 시험에서는 9 (3달)
static int fast;       // 빠른 시험 켬
static double calm_sec = 1;  // 전략 화면이 이만큼 조용하면 결과 창을 연다
static int check_half;  // 날짜가 바뀌었거나 불러옴: 자동 생성할 때인지 볼 것
#define PREVIEW -1
#define LATEST -2
static int period = LATEST;   // 창에서 보는 발표의 반기(년*2 + 하반기). LATEST 는 창을 열 때 가장 최근 발표로 바뀜
static Row rows[MAX_ROWS];
static int nrow;

static BOOL rd(uintptr_t a, void *p, SIZE_T n) {
  SIZE_T got = 0;
  return a && ReadProcessMemory(GetCurrentProcess(), (LPCVOID)a, p, n, &got) && got == n;
}
static uintptr_t rq(uintptr_t a) { uintptr_t v = 0; return rd(a, &v, 8) ? v : 0; }

static FILE *open_out(const wchar_t *file) {
  wchar_t p[1200]; _snwprintf(p, 1199, L"%ls\\%ls", dir, file); p[1199] = 0;
  FILE *f = _wfopen(p, L"ab");
  if (!f) return 0;
  fseek(f, 0, SEEK_END); if (ftell(f) == 0) fputs("\xEF\xBB\xBF", f);
  return f;
}
// 단계마다 바로 적고 닫는다: 게임이 튕겨도 어디까지 갔는지 남는다
static void note(const char *fmt, ...) {
  SYSTEMTIME t; GetLocalTime(&t);
  FILE *f = open_out(L"t58_log.txt");
  if (!f) return;
  fprintf(f, "[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond);
  va_list v; va_start(v, fmt); vfprintf(f, fmt, v); va_end(v);
  fputc('\n', f); fclose(f);
}
static void utf8(const wchar_t *w, char *out, int n) {
  if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, out, n, NULL, NULL)) out[0] = 0;
}

static void init_dir(HMODULE self) {
  wchar_t mod[MAX_PATH] = {0}, p[MAX_PATH + 40];
  GetModuleFileNameW(self, mod, MAX_PATH - 1);
  wchar_t *s = wcsrchr(mod, L'\\'); if (s) *s = 0;
  _snwprintf(ini, MAX_PATH + 39, L"%ls\\Sympathy\\Sympathy.ini", mod);
  _snwprintf(p, MAX_PATH + 39, L"%ls\\SAN14_Sympathy_out.txt", mod); p[MAX_PATH + 39] = 0;
  char line[1024] = {0}, *q = line;
  FILE *f = _wfopen(p, L"rb");
  if (f) { size_t n = fread(line, 1, sizeof line - 1, f); line[n] = 0; fclose(f); }
  if (!memcmp(q, "\xEF\xBB\xBF", 3)) q += 3;
  q[strcspn(q, "\r\n")] = 0;
  if (*q && MultiByteToWideChar(CP_UTF8, 0, q, -1, dir, 1024)) {
    DWORD a = GetFileAttributesW(dir);
    if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) return;
  }
  _snwprintf(p, MAX_PATH + 39, L"%ls\\Sympathy", mod); CreateDirectoryW(p, NULL);
  _snwprintf(p, MAX_PATH + 39, L"%ls\\Sympathy\\기록", mod); CreateDirectoryW(p, NULL);
  DWORD a = GetFileAttributesW(p); wcscpy(dir, a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY ? p : mod);
}

// ---- 설정 파일 (게임 폴더\Sympathy\Sympathy.ini). 없으면 만들고, 있으면 읽기만 한다 ----
// 설정 글은 아래 ini_default 한 벌뿐이다. 시험판\Sympathy.ini 도 sym.py ini 가 여기서 만든다
static int hk_mod = 1, hk_key = 'R';  // hk_mod: 1 Ctrl, 2 Shift, 4 Alt
static const char ini_default[] =
  "\xEF\xBB\xBF; 친애 혐오 모드 설정\r\n"
  ";\r\n"
  "; 어떤 모드인가: 1월과 7월마다 무장들 사이에 새 친애와 혐오를 만드는 모드입니다. 함께 지낸 시간, 성격, 두 사람의 사연을 보고 정합니다.\r\n"
  "; 결과 보는 법: 게임의 전략 화면에서 Ctrl+R을 누릅니다. 다른 키로 바꾸려면 1번의 '친애 혐오 창 단축키'를 고치세요.\r\n"
  ";\r\n"
  "; 고치는 법: '=' 오른쪽의 값만 바꾸고 저장합니다. 설명은 늘 설정 바로 위에 있습니다.\r\n"
  ";   숫자는 퍼센트, 명, 장 같은 단위 없이 숫자만 적습니다.\r\n"
  ";   게임을 끄지 않아도 됩니다. 창에 관한 설정은 몇 초 안에, 친애·혐오에 관한 설정은 다음 1월이나 7월부터 바뀝니다.\r\n"
  ";   값을 잘못 적거나 줄을 지우면, 그 설정만 기본값으로 돌아갑니다.\r\n"
  ";\r\n"
  "; 이 파일에서 쓰는 말: 아래 말은 모두 이 뜻으로 씁니다.\r\n"
  ";   발표: 1월과 7월에 한 번씩, 모드가 새 친애·혐오를 정해 게임에 넣는 일입니다.\r\n"
  ";   반기: 발표에서 다음 발표까지의 여섯 달입니다.\r\n"
  ";   결과 창: 발표에서 생긴 친애·혐오를 보여 주는 창입니다. Ctrl+R로 엽니다.\r\n"
  ";   기록 창: 게임 화면 왼쪽 아래에 원래 있는, 소식이 한 줄씩 뜨는 창입니다.\r\n"
  ";   우리 세력: 플레이어의 세력입니다. 다른 세력은 컴퓨터가 움직이는 세력 모두입니다.\r\n"
  ";   원래 있던 친애: 모드가 만들지 않은 친애입니다. 사실무장 편집에서 직접 넣은 친애도 여기에 듭니다.\r\n"
  ";   사연: 두 사람에게 친애·혐오가 생긴 까닭입니다. 결과 창에서 두 사람의 이름 옆에 나옵니다.\r\n"
  ";   인연첩: 우리 무장 두 사람을 골라 친애를 맺거나 혐오를 지우는 데 쓰는 표입니다. 성공할 수도 있고 꽝일 수도 있습니다.\r\n"
  ";\r\n"
  "; 차례: 1 주요 설정 / 2 한 사람의 한도 / 3 인연첩 / 4 비우고 시작한 판 / 5 친애가 끊기는 일 / 6 누가 친해지나 / 7 결과 창과 소식 / 8 시험용\r\n"
  ";   보통은 1번과 2번만 보면 됩니다. 3번부터는 더 자세히 맞추고 싶을 때 보세요.\r\n"
  "\r\n"
  "\r\n"
  ";==============================================================\r\n"
  "[1. 주요 설정]\r\n"
  ";==============================================================\r\n"
  "\r\n"
  "; 새 게임을 시작할 때, 원래 있던 친애·혐오를 지울지 정합니다. (그대로, 비우기, 비우고 빨리 쌓기 중 하나. 기본 그대로)\r\n"
  ";   그대로: 지우지 않습니다. 원래 있던 친애·혐오에 모드가 새 친애·혐오를 더합니다.\r\n"
  ";   비우기: 모두 지우고 시작합니다. 새 친애·혐오는 평소 속도로 쌓입니다.\r\n"
  ";   비우고 빨리 쌓기: 모두 지우고 시작합니다. 처음에는 친애가 평소의 2배, 혐오가 평소의 4배로 생기고, 쌓일수록 느려집니다.\r\n"
  ";     친구의 친구끼리도 더 쉽게 친해지고, 같은 사람을 미워하는 두 사람도 친해집니다. 자세한 값은 4번에 있습니다.\r\n"
  ";   지울 때 함께 지우는 것: 사실무장 편집에서 직접 넣은 친애·혐오.\r\n"
  ";   지울 때 남기는 것: 의형제, 부부, 부모자식, 이민족끼리의 친애. (이민족끼리의 친애는 4번에서 지우게 바꿀 수 있습니다)\r\n"
  ";   새 게임의 첫 턴에 한 번만 지웁니다. 이미 하고 있던 세이브에서는 지우지 않습니다.\r\n"
  ";   지운 뒤에 저장하면, 그 세이브에서는 되돌릴 수 없습니다.\r\n"
  ";   이미 지우고 시작한 판에서는 '비우기'와 '비우고 빨리 쌓기'를 서로 바꿔도 됩니다. 쌓이는 속도만 달라집니다.\r\n"
  "새 게임 시작 방식 (인간관계) = 그대로\r\n"
  "\r\n"
  "; 결과 창을 여는 키를 정합니다. (기본 Ctrl+R)\r\n"
  ";   게임의 전략 화면에서 누릅니다.\r\n"
  ";   적는 법: Ctrl, Shift, Alt에 글자나 숫자 하나를 +로 이어 적습니다. F1~F12는 그것만 적어도 됩니다.\r\n"
  ";   예: Ctrl+Shift+H, Alt+Q, F8\r\n"
  "친애 혐오 창 단축키 = Ctrl+R\r\n"
  "\r\n"
  "; 1월과 7월마다 새 친애·혐오를 만들지 정합니다. (켬 또는 끔, 기본 켬)\r\n"
  ";   켬: 모든 세력에 새 친애·혐오를 만듭니다.\r\n"
  ";   끔: 새로 만들지 않습니다. 이미 있는 친애를 끊지도 않습니다.\r\n"
  "반기 자동 생성 = 켬\r\n"
  "\r\n"
  "; 발표 때마다 인연첩을 몇 장 받을지 정합니다. (0~20장, 기본 1)\r\n"
  ";   인연첩은 우리 무장 두 사람을 골라 친애를 맺거나 혐오를 지우는 데 쓰는 표입니다. 성공할 수도 있고 꽝일 수도 있습니다.\r\n"
  ";   0이면 인연첩을 쓰지 않습니다. 쓰는 법과 성공할 확률은 3번에 있습니다.\r\n"
  "인연첩 받는 수 = 1\r\n"
  "\r\n"
  "; 우리 세력에 새 친애가 얼마나 많이 생길지 정합니다. (0~500 퍼센트, 기본 90)\r\n"
  ";   100이 이 모드의 보통 양입니다. 50이면 절반, 200이면 두 배로 생기고, 0이면 생기지 않습니다.\r\n"
  ";   예: 100이면 무장이 100명인 세력에 발표 때마다 3~6쌍쯤 생깁니다.\r\n"
  ";   기본값이 100보다 조금 낮은 것은, 플레이어의 세력이 너무 강해지지 않게 하려는 것입니다.\r\n"
  "친애 생성량 (우리 세력) = 90\r\n"
  "\r\n"
  "; 다른 세력에 새 친애가 얼마나 많이 생길지 정합니다. (0~500 퍼센트, 기본 100)\r\n"
  ";   100이 이 모드의 보통 양입니다. 50이면 절반, 200이면 두 배로 생기고, 0이면 생기지 않습니다.\r\n"
  ";   올리면 적들이 더 잘 뭉쳐 게임이 어려워지고, 내리면 쉬워집니다.\r\n"
  "친애 생성량 (다른 세력) = 100\r\n"
  "\r\n"
  "; 우리 세력에 새 혐오가 얼마나 많이 생길지 정합니다. (0~500 퍼센트, 기본 100)\r\n"
  ";   100이 이 모드의 보통 양입니다. 50이면 절반, 200이면 두 배로 생기고, 0이면 생기지 않습니다.\r\n"
  ";   혐오는 친애보다 훨씬 적습니다. 100이면 무장이 100명인 세력에서도 발표 때 한 쌍이 생기거나, 하나도 안 생깁니다.\r\n"
  ";   우리 무장과 다른 세력 무장 사이의 혐오는, 대개 두 세력 가운데 무장이 더 많은 세력의 생성량을 따릅니다. 친애도 그렇습니다.\r\n"
  "혐오 생성량 (우리 세력) = 100\r\n"
  "\r\n"
  "; 다른 세력에 새 혐오가 얼마나 많이 생길지 정합니다. (0~500 퍼센트, 기본 100)\r\n"
  ";   100이 이 모드의 보통 양입니다. 50이면 절반, 200이면 두 배로 생기고, 0이면 생기지 않습니다.\r\n"
  "혐오 생성량 (다른 세력) = 100\r\n"
  "\r\n"
  "; 모드가 만든 친애를 나중에 끊을 수 있게 할지 정합니다. (켬 또는 끔, 기본 켬)\r\n"
  ";   켬: 아래 세 가지 일 가운데 하나가 생기면, 모드가 만든 친애가 끊길 수 있습니다.\r\n"
  ";     처형: 친애 상대의 세력이 내 가족, 의형제, 배우자, 다른 친애 상대를 처형했을 때\r\n"
  ";     배신: 친애 상대가 스스로 적 세력으로 옮겨 갔을 때\r\n"
  ";     전장: 서로 적이 된 두 사람이 전장에서 여러 번 마주쳤을 때\r\n"
  ";   끔: 어떤 친애도 끊지 않습니다.\r\n"
  ";   원래 있던 친애와 인연첩으로 맺은 친애는 켬이어도 끊지 않습니다.\r\n"
  ";   끊길 확률은 5번에 있습니다. 오래 못 만난 두 사람의 친애도 끊고 싶으면 5번에서 켤 수 있습니다.\r\n"
  "친애 끊기 = 켬\r\n"
  "\r\n"
  "; 발표가 나면 결과 창을 저절로 열지 정합니다. (켬 또는 끔, 기본 켬)\r\n"
  ";   켬: 우리 세력에 보여 줄 것이 있을 때만 저절로 열립니다.\r\n"
  ";     보여 줄 것이란 새 친애·혐오, 끊긴 친애, 곧 끊길 수 있다는 예고, 쓸 수 있는 인연첩입니다.\r\n"
  ";   끔: 저절로 열리지 않습니다. 단축키로는 언제든 열 수 있습니다.\r\n"
  "창 저절로 열기 = 켬\r\n"
  "\r\n"
  "\r\n"
  ";==============================================================\r\n"
  "[2. 한 사람의 한도]\r\n"
  ";   무장 한 사람이 친애·혐오를 몇 명까지 가질 수 있는지, 친애가 많아지면 언제부터 덜 생기게 할지 정합니다.\r\n"
  ";==============================================================\r\n"
  "\r\n"
  "; 무장 한 사람이 친애를 모두 몇 명까지 가질 수 있는지 정합니다. (7 또는 8명, 기본 7)\r\n"
  ";   혐오도 따로 같은 수까지 가질 수 있습니다.\r\n"
  ";   원래 있던 것과 모드가 만든 것을 합친 수입니다.\r\n"
  ";   예: 7이면, 친애가 이미 7명인 무장에게는 모드가 친애를 더 만들지 않습니다.\r\n"
  ";   8은 게임의 다른 기능과 부딪칠 수 있어 7을 권합니다.\r\n"
  "전체 칸 = 7\r\n"
  "\r\n"
  "; 모드가 무장 한 사람에게 친애를 몇 명까지 만들어 줄지 정합니다. (0~8명, 기본 4)\r\n"
  ";   예: 4면, 모드가 조운에게 만들어 주는 친애는 네 명까지입니다. 원래 있던 친애와 죽은 상대는 이 네 명에 넣지 않습니다.\r\n"
  ";   가족, 옛 동료, 포로 동기처럼 특별한 사연이 있으면 한 명을 더 만들 수 있습니다.\r\n"
  ";   친애·혐오를 비우고 시작한 판에서는 이 설정 대신 4번의 '비운 판의 모드 친애 칸'을 씁니다.\r\n"
  "모드 친애 칸 = 4\r\n"
  "\r\n"
  "; 모드가 무장 한 사람에게 혐오를 몇 명까지 만들어 줄지 정합니다. (0~8명, 기본 3)\r\n"
  ";   예: 3이면, 모드가 장비에게 만들어 주는 혐오는 세 명까지입니다. 원래 있던 혐오는 이 세 명에 넣지 않습니다.\r\n"
  ";   삼각관계, 등 돌린 동료, 포로의 원한이라는 사연이 있으면 한 명을 더 만들 수 있습니다.\r\n"
  "모드 혐오 칸 = 3\r\n"
  "\r\n"
  "; 친애가 얼마나 쌓이면 새 친애가 덜 생기게 할지 정합니다. (0~7명, 기본 2)\r\n"
  ";   오래 해도 친애가 너무 많아지지 않게 하는 설정입니다.\r\n"
  ";   세력마다 따로, 그 세력 무장들의 친애가 한 사람 평균 몇 명인지를 봅니다. 원래 있던 친애도 세고, 죽은 상대는 세지 않습니다.\r\n"
  ";   예: 2면 이렇게 됩니다.\r\n"
  ";     평균 2명까지: 1번의 '친애 생성량'만큼 생깁니다.\r\n"
  ";     평균 2명에서 3.5명까지: 조금씩 덜 생깁니다.\r\n"
  ";     평균 3.5명부터: 바로 아래에 있는 '느려진 뒤 친애 양'만큼만 생깁니다.\r\n"
  ";   친애가 너무 많다고 느껴지면 이것부터 낮추세요. 20년 뒤의 평균이 2면 3명쯤, 1이면 2.6명쯤입니다.\r\n"
  "친애가 느려지는 평균 = 2\r\n"
  "\r\n"
  "; 친애가 많이 쌓인 세력에는 새 친애가 얼마나 생길지 정합니다. (0~100 퍼센트, 기본 40)\r\n"
  ";   위에 있는 '친애가 느려지는 평균'과 짝입니다.\r\n"
  ";   1번의 '친애 생성량'에 이 비율을 곱합니다. 예: 친애 생성량이 100이고 여기가 40이면 40만큼 생깁니다.\r\n"
  ";   100이면 아무리 쌓여도 느려지지 않습니다. 그때는 20년 뒤의 평균이 3.6명쯤입니다.\r\n"
  "느려진 뒤 친애 양 = 40\r\n"
  "\r\n"
  "\r\n"
  ";==============================================================\r\n"
  "[3. 인연첩]\r\n"
  ";   인연첩이란: 우리 무장 두 사람을 골라 친애를 맺거나 혐오를 지우는 데 쓰는 표입니다. 성공할 수도 있고 꽝일 수도 있습니다.\r\n"
  ";   쓰는 법:\r\n"
  ";     1) 결과 창 아래의 '인연첩' 단추를 누릅니다.\r\n"
  ";     2) 친애 맺기: 이번 발표에서 친애가 될 뻔했지만 되지 못한 쌍이 나옵니다. 하나를 골라 '도전'을 누릅니다.\r\n"
  ";        성공하면 그 자리에서 두 사람이 서로 친애하게 됩니다.\r\n"
  ";     3) 혐오 지우기: '혐오 지우기' 단추를 누르면 우리 세력 안에서 혐오하는 쌍이 나옵니다. 하나를 골라 '도전'을 누릅니다.\r\n"
  ";        성공하면 두 사람 사이의 혐오가 양쪽 모두 사라지고, 모드는 그 두 사람에게 혐오를 다시 만들지 않습니다.\r\n"
  ";        게임에 원래 있던 혐오도 지울 수 있습니다. 처형 때문에 생긴 원한은 지울 수 없어서 나오지 않습니다.\r\n"
  ";     4) 어느 쪽이든 '도전'을 누를 때마다 인연첩 한 장이 없어집니다. 꽝이면 두 사람의 사이는 그대로입니다.\r\n"
  ";   우리 세력만 쓸 수 있습니다. 우리 세력이 약할수록 성공할 확률이 높습니다.\r\n"
  ";   발표 때 몇 장을 받을지는 1번의 '인연첩 받는 수'에서 정합니다. 그 값이 0이면 3번의 설정은 쓰이지 않습니다.\r\n"
  ";==============================================================\r\n"
  "\r\n"
  "; 쓰지 않은 인연첩을 몇 장까지 모아 둘 수 있는지 정합니다. (0~20장, 기본 3)\r\n"
  ";   예: 3이면, 이미 세 장이 있을 때는 다음 발표에서 더 받지 못합니다.\r\n"
  "인연첩 최대 = 3\r\n"
  "\r\n"
  "; 인연첩 화면에 도전할 수 있는 쌍을 몇 쌍까지 보여 줄지 정합니다. (1~8쌍, 기본 8)\r\n"
  ";   보여 줄 쌍이 모자라면 이보다 적게 나옵니다. 혐오하는 쌍이 이보다 많으면 능력이 높은 사람의 쌍부터 나옵니다.\r\n"
  "인연첩 줄 수 = 8\r\n"
  "\r\n"
  "; 우리 세력이 약할 때, 인연첩 한 장이 성공할 확률입니다. (0~100 퍼센트, 기본 100)\r\n"
  ";   약할 때란, 우리 도시가 3곳 이하이거나 '도시가 가장 많은 다른 세력'의 절반 이하일 때입니다. 발표 때의 도시 수로 봅니다.\r\n"
  ";   예: 그 세력의 도시가 12곳이면, 우리 도시가 6곳 이하일 때입니다.\r\n"
  "인연첩 확률 (약한 세력) = 100\r\n"
  "\r\n"
  "; 우리 세력이 비슷할 때, 인연첩 한 장이 성공할 확률입니다. (0~100 퍼센트, 기본 90)\r\n"
  ";   비슷할 때란, 우리 도시가 '도시가 가장 많은 다른 세력'의 절반보다 많고 그 세력보다 많지는 않을 때입니다.\r\n"
  ";   예: 그 세력의 도시가 12곳이면, 우리 도시가 7~12곳일 때입니다.\r\n"
  "인연첩 확률 (비슷한 세력) = 90\r\n"
  "\r\n"
  "; 우리 세력이 강할 때, 인연첩 한 장이 성공할 확률입니다. (0~100 퍼센트, 기본 78)\r\n"
  ";   강할 때란, 우리 도시가 '도시가 가장 많은 다른 세력'보다 많지만 두 배는 안 될 때입니다.\r\n"
  ";   예: 그 세력의 도시가 12곳이면, 우리 도시가 13~23곳일 때입니다.\r\n"
  "인연첩 확률 (강한 세력) = 78\r\n"
  "\r\n"
  "; 우리 세력이 압도할 때, 인연첩 한 장이 성공할 확률입니다. (0~100 퍼센트, 기본 66)\r\n"
  ";   압도할 때란, 우리 도시가 '도시가 가장 많은 다른 세력'의 두 배 이상일 때입니다.\r\n"
  ";   예: 그 세력의 도시가 12곳이면, 우리 도시가 24곳 이상일 때입니다.\r\n"
  "인연첩 확률 (압도하는 세력) = 66\r\n"
  "\r\n"
  "\r\n"
  ";==============================================================\r\n"
  "[4. 비우고 시작한 판]\r\n"
  ";   비우고 시작한 판이란: 무장들의 원래 친애·혐오를 지우고 0에서 새로 쌓는 판입니다.\r\n"
  ";   1번의 '새 게임 시작 방식'에서 '비우기'나 '비우고 빨리 쌓기'를 고른 판에만 쓰입니다.\r\n"
  ";==============================================================\r\n"
  "\r\n"
  "; 비우고 시작한 판에서, 모드가 무장 한 사람에게 친애를 몇 명까지 만들어 줄지 정합니다. (0~8명, 기본 7)\r\n"
  ";   2번의 '모드 친애 칸' 대신 이 값을 씁니다. '비우기'와 '비우고 빨리 쌓기'에 모두 쓰입니다.\r\n"
  ";   너무 낮추면 친구가 많은 사람과 적은 사람의 차이가 없어집니다. 예: 4로 하면 나중에는 다들 네 명쯤으로 비슷해집니다.\r\n"
  "비운 판의 모드 친애 칸 = 7\r\n"
  "\r\n"
  "; 새 게임에서 친애·혐오를 지울 때, 이민족끼리의 친애도 지울지 정합니다. (켬 또는 끔, 기본 끔)\r\n"
  ";   켬: 지웁니다. 이 모드는 이민족의 친애를 만들지 않으므로, 지우면 다시 생기지 않습니다.\r\n"
  ";   끔: 지우지 않고 남깁니다.\r\n"
  ";   맹획, 축융, 답돈처럼 이름 있는 인물은 일반 무장으로 봅니다. 그래서 끔이어도 이들의 친애는 지웁니다.\r\n"
  "이민족 친애도 비우기 = 끔\r\n"
  "\r\n"
  "; '비우고 빨리 쌓기'에서, 처음에는 새 친애가 얼마나 많이 생길지 정합니다. (0~1000 퍼센트, 기본 200)\r\n"
  ";   1번의 '친애 생성량'에 이 비율을 곱합니다. 예: 친애 생성량이 100이고 여기가 200이면 200만큼, 곧 두 배로 생깁니다.\r\n"
  "빨리 쌓기 처음 친애 양 = 200\r\n"
  "\r\n"
  "; '비우고 빨리 쌓기'에서, 친애가 얼마나 쌓이면 새 친애가 덜 생기게 할지 정합니다. (0~7명, 기본 1)\r\n"
  ";   2번의 '친애가 느려지는 평균' 대신 이 값을 씁니다. 세력마다 따로, 한 사람 평균 몇 명인지를 봅니다.\r\n"
  ";   예: 1이면 이렇게 됩니다.\r\n"
  ";     평균 1명까지: 바로 위에 있는 '빨리 쌓기 처음 친애 양'만큼 생깁니다.\r\n"
  ";     평균 1명에서 2.5명까지: 조금씩 덜 생깁니다.\r\n"
  ";     평균 2.5명부터: 바로 아래에 있는 '빨리 쌓기 느려진 뒤 친애 양'만큼만 생깁니다.\r\n"
  "빨리 쌓기 느려지는 평균 = 1\r\n"
  "\r\n"
  "; '비우고 빨리 쌓기'에서, 친애가 많이 쌓인 세력에는 새 친애가 얼마나 생길지 정합니다. (0~1000 퍼센트, 기본 50)\r\n"
  ";   1번의 '친애 생성량'에 이 비율을 곱합니다. 예: 친애 생성량이 100이고 여기가 50이면 50만큼, 곧 절반이 생깁니다.\r\n"
  ";   '빨리 쌓기 처음 친애 양'과 같은 값을 적으면 느려지지 않습니다.\r\n"
  "빨리 쌓기 느려진 뒤 친애 양 = 50\r\n"
  "\r\n"
  "; '비우고 빨리 쌓기'에서, 처음에는 새 혐오가 얼마나 많이 생길지 정합니다. (0~1000 퍼센트, 기본 400)\r\n"
  ";   1번의 '혐오 생성량'에 이 비율을 곱합니다. 예: 혐오 생성량이 100이고 여기가 400이면 400만큼, 곧 네 배로 생깁니다.\r\n"
  "빨리 쌓기 처음 혐오 양 = 400\r\n"
  "\r\n"
  "; '비우고 빨리 쌓기'에서, 혐오가 많이 쌓인 세력에는 새 혐오가 얼마나 생길지 정합니다. (0~1000 퍼센트, 기본 100)\r\n"
  ";   1번의 '혐오 생성량'에 이 비율을 곱합니다. 예: 혐오 생성량이 100이고 여기가 100이면 100만큼, 곧 보통 양이 생깁니다.\r\n"
  ";   혐오가 한 사람 평균 0.3명을 넘으면 조금씩 덜 생기고, 0.6명부터 이 양만 생깁니다.\r\n"
  "빨리 쌓기 느려진 뒤 혐오 양 = 100\r\n"
  "\r\n"
  "\r\n"
  ";==============================================================\r\n"
  "[5. 친애가 끊기는 일]\r\n"
  ";   1번의 '친애 끊기'가 켬일 때만 쓰는 설정입니다. 모드가 만든 친애만 끊습니다.\r\n"
  ";   끊을지는 발표 때 정합니다.\r\n"
  ";   정예: 통솔 82 이상, 무력 86 이상, 지력 90 이상 가운데 하나라도 되는 무장입니다.\r\n"
  ";   깊은 사이: 맺어질 때의 점수가 20점 이상이었거나, 두 사람이 모두 정예인 사이입니다. 다른 사이보다 덜 끊깁니다.\r\n"
  ";==============================================================\r\n"
  "\r\n"
  "; 처형 때문에 친애가 끊길 확률입니다. (0~100 퍼센트, 기본 100)\r\n"
  ";   친애 상대의 세력이 내 가족, 의형제, 배우자, 다른 친애 상대를 처형했을 때 이 확률로 끊깁니다.\r\n"
  ";   끊기면 대개 친애하던 상대를 혐오하게 됩니다.\r\n"
  ";   예: 조운이 조조군의 서황을 친애하는데, 조조군이 조운의 다른 친애 상대를 처형하면, 조운은 서황을 혐오하게 됩니다.\r\n"
  ";   깊은 사이는 확률이 절반입니다. 0이면 처형으로는 끊기지 않습니다.\r\n"
  "처형으로 끊길 확률 = 100\r\n"
  "\r\n"
  "; 배신 때문에 친애가 끊길 확률입니다. (0~100 퍼센트, 기본 50)\r\n"
  ";   친애 상대가 스스로 적 세력으로 옮겨 갔을 때 이 확률로 끊깁니다.\r\n"
  ";   남은 사람의 친애만 끊깁니다. 떠난 사람은 남은 사람을 계속 친애합니다.\r\n"
  ";   예: 서로 친애하던 은관과 염포 가운데 은관이 적에게 가면, 염포만 은관을 더는 친애하지 않게 됩니다.\r\n"
  ";   깊은 사이는 확률이 절반입니다. 0이면 배신으로는 끊기지 않습니다.\r\n"
  "배신으로 끊길 확률 = 50\r\n"
  "\r\n"
  "; 서로 적이 된 두 사람이 전장에서 몇 번 마주치면 [예고]를 띄울지 정합니다. (0~10번, 기본 3)\r\n"
  ";   [예고]는 이제부터 끊길 수 있다는 알림입니다.\r\n"
  ";   한 반기에 여러 번 싸워도 한 번으로 셉니다.\r\n"
  ";   예: 3이면, 세 번째로 마주친 반기에 [예고]가 뜹니다. 그 뒤에 또 마주치면, 바로 아래에 있는 '전장에서 끊길 확률'로 끊깁니다.\r\n"
  ";   맺어질 때의 점수가 20점 이상인 사이는 두 번을 더 마주쳐야 하고, 두 사람이 모두 정예인 사이는 두 배를 마주쳐야 합니다.\r\n"
  ";   0이면 [예고] 없이, 처음 마주친 반기부터 끊길 수 있습니다.\r\n"
  "전장 마주침 횟수 = 3\r\n"
  "\r\n"
  "; [예고]가 뜬 뒤에 전장에서 또 마주쳤을 때, 친애가 끊길 확률입니다. (0~100 퍼센트, 기본 33)\r\n"
  ";   또 마주친 반기마다 한 번씩 정합니다. 0이면 전장에서 마주쳐도 끊기지 않고, [예고]도 뜨지 않습니다.\r\n"
  "전장에서 끊길 확률 = 33\r\n"
  "\r\n"
  "; 오랫동안 한 번도 못 만난 두 사람의 친애도 끊을지 정합니다. (켬 또는 끔, 기본 끔)\r\n"
  ";   켬: 아래에 있는 '못 만난 햇수'가 지나면 끊길 수 있습니다.\r\n"
  ";   끔: 오래 못 만나도 끊지 않습니다.\r\n"
  ";   같은 도시나 이웃한 도시, 맞닿은 도시에 있었거나, 함께 출진했거나, 같은 전장에 있었으면 만난 것으로 봅니다.\r\n"
  ";   한 번이라도 만나면 햇수를 처음부터 다시 셉니다.\r\n"
  "오래 못 만나면 끊기 = 끔\r\n"
  "\r\n"
  "; 몇 년 동안 못 만나면 친애가 끊길 수 있는지 정합니다. (1~10년, 기본 5)\r\n"
  ";   '오래 못 만나면 끊기'가 켬일 때만 쓰입니다.\r\n"
  ";   예: 5면, 4년 반이 되었을 때 [예고]가 뜹니다. 5년이 되면 그때부터 반기마다 '못 만나서 끊길 확률'로 끊깁니다.\r\n"
  ";   깊은 사이는 두 배의 햇수가 걸립니다.\r\n"
  "못 만난 햇수 = 5\r\n"
  "\r\n"
  "; '못 만난 햇수'가 다 지난 뒤, 반기마다 친애가 끊길 확률입니다. (0~100 퍼센트, 기본 50)\r\n"
  ";   '오래 못 만나면 끊기'가 켬일 때만 쓰입니다.\r\n"
  "못 만나서 끊길 확률 = 50\r\n"
  "\r\n"
  "\r\n"
  ";==============================================================\r\n"
  "[6. 누가 친해지나]\r\n"
  ";   어떤 두 사람에게 친애·혐오가 생길지 정합니다.\r\n"
  ";==============================================================\r\n"
  "\r\n"
  "; 새 친애 가운데 얼마를, 전장에서 함께 싸운 두 사람의 몫으로 둘지 정합니다. (0~60 퍼센트, 기본 25)\r\n"
  ";   실제 비율은 이보다 조금 낮습니다. 25면 새 친애 다섯 쌍 가운데 한 쌍쯤이고, 함께 싸운 무장이 적은 세력은 더 적습니다.\r\n"
  ";   0이면 몫을 따로 두지 않습니다.\r\n"
  "함께 싸운 친애 비율 = 25\r\n"
  "\r\n"
  "; 평범한 문관이 낀 쌍이 친애가 될 확률을 얼마로 줄일지 정합니다. (0~100 퍼센트, 기본 75)\r\n"
  ";   원래 확률에 이 비율을 곱합니다. 예: 친애 후보에 들 확률이 원래 80%인 쌍은, 75일 때 60%가 됩니다. (80의 75%)\r\n"
  ";   100이면 줄이지 않습니다. 낮출수록 전투에서 쓸 만한 무장끼리 친애가 더 많이 생깁니다.\r\n"
  ";   평범한 문관이란 통솔과 무력이 모두 60보다 낮고, 지력도 85보다 낮은 무장입니다.\r\n"
  "문관 친애 배율 = 75\r\n"
  "\r\n"
  "; 군주와 황제에게도 새 친애·혐오를 만들지 정합니다. (켬 또는 끔, 기본 켬)\r\n"
  ";   켬: 군주와 황제에게도 만듭니다.\r\n"
  ";   끔: 군주와 황제에게는 만들지 않습니다. 예: 유비가 군주인 동안에는 유비에게 새 친애도 새 혐오도 생기지 않습니다.\r\n"
  "군주 포함 = 켬\r\n"
  "\r\n"
  "; 무장의 '주의'(왕도, 패도, 예교 같은 사상)를 보고 친애·혐오를 정할지 고릅니다. (켬 또는 끔, 기본 켬)\r\n"
  ";   켬: 주의가 같은 두 사람은 친애가, 주의가 반대인 두 사람은 혐오가 생기기 쉽습니다.\r\n"
  ";   끔: 주의를 보지 않습니다.\r\n"
  "주의 반영 = 켬\r\n"
  "\r\n"
  "; 발표마다 새로 생기는 친애·혐오의 양을 운에 따라 다르게 할지 정합니다. (켬 또는 끔, 기본 켬)\r\n"
  ";   켬: 발표 때마다 세력별로 양이 달라집니다. 열 번 가운데 일곱 번은 보통 양이고, 나머지는 절반이거나 1.5배입니다.\r\n"
  ";   끔: 언제나 보통 양입니다.\r\n"
  "풍년 흉년 = 켬\r\n"
  "\r\n"
  "; 새 친애가 계속 안 생기는 세력에, 발표를 몇 번 기다렸다가 한 쌍을 만들어 줄지 정합니다. (0~20번, 기본 3)\r\n"
  ";   예: 3이면, 발표 세 번(1년 반) 동안 새 친애가 하나도 없던 세력은 다음 발표에서 한 쌍을 받습니다.\r\n"
  ";   그 세력에 어울리는 두 사람이 없으면 받지 못합니다. 0이면 만들어 주지 않습니다.\r\n"
  "바닥 보장 반기 = 3\r\n"
  "\r\n"
  "; 어느 세력에도 속하지 않은 재야 무장끼리 친애가 얼마나 자주 생길지 정합니다. (0~500 퍼센트, 기본 20)\r\n"
  ";   게임 전체의 재야를 모두 합친 양입니다. 0이면 생기지 않습니다.\r\n"
  ";   20이면 2년 반에 한 쌍쯤, 100이면 발표 때마다 한 쌍쯤, 500이면 발표 때마다 다섯 쌍쯤 생깁니다.\r\n"
  ";   어울리는 두 사람이 없으면 이보다 적게 생깁니다.\r\n"
  "재야 친애 = 20\r\n"
  "\r\n"
  "; 두 세력의 우호도가 얼마 이하일 때 서로 적으로 볼지 정합니다. (0~200, 기본 40)\r\n"
  ";   예: 40이면, 우호도가 40 이하인 두 세력을 적으로 봅니다. 값을 올리면 적으로 보는 세력이 많아집니다.\r\n"
  ";   서로 적인 세력의 무장들 사이에만 적끼리의 혐오가 생깁니다. 배신과 전장 때문에 친애가 끊기는 것도 서로 적일 때만입니다.\r\n"
  "적 세력 우호도 = 40\r\n"
  "\r\n"
  "; 모드가 친애를 만들지 않게 할 두 사람을 적습니다. (기본 비움)\r\n"
  ";   적는 법: 두 이름을 -로 잇습니다. 여러 쌍이면 쉼표로 나눕니다.\r\n"
  ";   예: 제갈량-위연, 조조-양수\r\n"
  ";   이미 있는 친애는 지우지 않습니다.\r\n"
  "친애 막기 =\r\n"
  "\r\n"
  "; 모드가 혐오를 만들지 않게 할 두 사람을 적습니다. (기본 비움)\r\n"
  ";   적는 법: 두 이름을 -로 잇습니다. 여러 쌍이면 쉼표로 나눕니다.\r\n"
  ";   예: 관우-장비, 유비-조운\r\n"
  ";   이미 있는 혐오는 지우지 않습니다.\r\n"
  "혐오 막기 =\r\n"
  "\r\n"
  "\r\n"
  ";==============================================================\r\n"
  "[7. 결과 창과 소식]\r\n"
  ";   결과 창을 여는 키와, 저절로 열지는 1번에 있습니다. 글씨 크기와 창 모양은 창을 닫았다가 다시 열면 바뀝니다.\r\n"
  ";==============================================================\r\n"
  "\r\n"
  "; 결과 창이 저절로 열리기 전에 몇 초를 기다릴지 정합니다. (0.2~20초, 기본 1)\r\n"
  ";   게임의 이벤트와 보고 창이 모두 끝난 뒤부터 셉니다. 결과 창이 다른 창과 겹쳐서 열리면 값을 늘리세요.\r\n"
  "창 열기 전 기다림 = 1\r\n"
  "\r\n"
  "; 다른 세력에 새로 생긴 친애·혐오를 왼쪽 아래 기록 창에 알릴지 정합니다. (켬 또는 끔, 기본 끔)\r\n"
  ";   켬: 한 쌍에 한 줄씩 알립니다. 우리 무장이 낀 쌍은 기록 창 대신 결과 창에 나옵니다.\r\n"
  ";   끔: 알리지 않습니다. 다른 세력에 생긴 것은 결과 창의 '타세력' 단추로 볼 수 있습니다.\r\n"
  "다른 세력 소식 = 끔\r\n"
  "\r\n"
  "; 우리 세력에 새로 생긴 친애·혐오를 왼쪽 아래 기록 창에도 알릴지 정합니다. (켬 또는 끔, 기본 끔)\r\n"
  ";   켬: 결과 창에 나오는 것을 기록 창에도 알립니다. 끊긴 친애와 [예고]도 알립니다.\r\n"
  ";   끔: 결과 창에만 나옵니다.\r\n"
  "우리 세력 소식 = 끔\r\n"
  "\r\n"
  "; 기록 창의 소식에서 무장 이름에 색을 넣을지 정합니다. (켬 또는 끔, 기본 켬)\r\n"
  ";   켬: 새 친애는 파랑, 새 혐오는 빨강, 끊긴 친애는 흰색입니다.\r\n"
  ";   끔: 색을 넣지 않습니다.\r\n"
  "소식 글씨 색 = 켬\r\n"
  "\r\n"
  "; 결과 창 맨 위에 있는 제목의 글씨 크기입니다. (16~48, 기본 32)\r\n"
  ";   너무 키우면 글이 서로 겹칠 수 있습니다.\r\n"
  "제목 글씨 크기 = 32\r\n"
  "\r\n"
  "; 결과 창에 나오는 '조조 세력' 같은 세력 이름의 글씨 크기입니다. (16~48, 기본 32)\r\n"
  ";   너무 키우면 글이 서로 겹칠 수 있습니다.\r\n"
  "세력 이름 글씨 크기 = 32\r\n"
  "\r\n"
  "; 결과 창에 나오는 무장 이름과 사연의 글씨 크기입니다. (16~48, 기본 28)\r\n"
  ";   너무 키우면 글이 서로 겹칠 수 있습니다.\r\n"
  "본문 글씨 크기 = 28\r\n"
  "\r\n"
  "; 결과 창 맨 아래에 있는 설명글('파란 이름 정예', '마우스 휠: 쪽 넘김')의 글씨 크기입니다. (16~24, 기본 18)\r\n"
  ";   인연첩 화면의 아래쪽 설명글도 같은 만큼 커지고 작아집니다. 한 줄에 다 안 들어가면 저절로 조금 줄어듭니다.\r\n"
  "아래 설명글 글씨 크기 = 18\r\n"
  "\r\n"
  "; 결과 창의 사연 옆에 점수를 함께 보여 줄지 정합니다. (켬 또는 끔, 기본 끔)\r\n"
  ";   점수가 높을수록 친애는 더 잘 어울리는 사이, 혐오는 원한이 더 큰 사이입니다.\r\n"
  ";   켬: (문무 짝 17.5)처럼 나옵니다.\r\n"
  ";   끔: (문무 짝)처럼 나옵니다.\r\n"
  "점수 보이기 = 끔\r\n"
  "\r\n"
  "; 결과 창의 모양을 고릅니다. (3 지금 창, 0 예전 창. 기본 3)\r\n"
  ";   3: 지금의 창입니다.\r\n"
  ";   0: 예전의 단순한 창입니다. 지금의 창이 제대로 안 보일 때만 쓰세요. 이 창에서는 인연첩을 쓸 수 없습니다.\r\n"
  "창 모양 = 3\r\n"
  "\r\n"
  "\r\n"
  ";==============================================================\r\n"
  "[8. 시험용]\r\n"
  ";   모드를 만드는 사람이 확인할 때 쓰는 설정입니다. 평소에는 모두 끔이나 빈칸으로 두세요.\r\n"
  ";==============================================================\r\n"
  "\r\n"
  "; 단축키를 눌렀을 때, 지난 발표 대신 '지금 발표한다면 나올 결과'를 보여 줄지 정합니다. (켬 또는 끔, 기본 끔)\r\n"
  ";   켬: '다음' 단추가 '다시 뽑기'로 바뀌고, 누를 때마다 결과를 새로 뽑습니다. 뽑은 결과는 게임에 들어가지 않습니다.\r\n"
  ";     다만 이때도 인연첩의 '도전'은 진짜라서, 성공하면 게임에 들어갑니다.\r\n"
  ";   끔: 지난 발표를 보여 줍니다.\r\n"
  "다시 뽑기 화면 = 끔\r\n"
  "\r\n"
  "; 세이브를 불러오자마자 친애·혐오를 많이 만들어, 창과 인연첩을 한꺼번에 시험할지 정합니다. (켬 또는 끔, 기본 끔)\r\n"
  ";   켬: 세이브를 불러오면 바로 평소의 다섯 배를 만들고 결과 창을 엽니다. 게임을 켤 때마다 한 번만 합니다.\r\n"
  ";     인연첩은 세 장을 줍니다. 첫 장은 성공, 둘째 장은 꽝, 셋째 장은 성공으로 정해져 있습니다.\r\n"
  ";     만든 친애·혐오가 진짜로 게임에 들어갑니다. 시험한 뒤에는 저장하지 마세요.\r\n"
  ";   끔: 시험하지 않습니다.\r\n"
  "한꺼번에 시험 = 끔\r\n"
  "\r\n"
  "; 발표를 석 달마다 할지 정합니다. (켬 또는 끔, 기본 끔)\r\n"
  ";   켬: 1월, 4월, 7월, 10월에 발표합니다. 친애·혐오가 두 배로 빨리 쌓이니, 아끼는 세이브에서는 켜지 마세요.\r\n"
  ";   끔: 1월과 7월에 발표합니다.\r\n"
  "빠른 시험 = 끔\r\n"
  "\r\n"
  "; 어떤 사연이 특히 잘 나오게 할지 적습니다. (기본 비움)\r\n"
  ";   '빠른 시험'이 켬일 때만 쓰입니다.\r\n"
  ";   적는 법: 아래에 있는 사연 이름. 여럿이면 쉼표로 나눕니다.\r\n"
  ";   예: 재야, 바닥 보장\r\n"
  ";   특별한 경우: 재야, 바닥 보장\r\n"
  ";   친애의 사연: 한 도시, 이웃 도시, 맞닿은 도시, 함께 출진, 같은 전장, 원군, 같은 관직급, 상성, 주의, 성격, 가족,\r\n"
  ";     친애 겹침, 친애의 친애, 선배 존경, 감복, 문무 짝, 능력 비슷, 무명끼리, 옛 동료, 포로 동기, 뜻밖의 인연\r\n"
  ";   혐오의 사연: 친애·혈연의 적, 삼각관계, 적 라이벌, 자리 경쟁, 등 돌린 동료, 포로의 원한, 상극, 주의 반대, 성격 충돌\r\n"
  "시험 사연 =\r\n"
  "\r\n"
  "; 친애가 제대로 끊기는지 시험합니다. (기본 비움)\r\n"
  ";   '빠른 시험'이 켬일 때만 쓰입니다.\r\n"
  ";   적는 법: 자동 / 배신 / 결과창 / 두 사람의 이름. 여럿이면 쉼표로 나눕니다.\r\n"
  ";   자동: 전장에서 마주친 적 두 사람을 모드가 골라 친애로 만들고, 다음 턴에 끊습니다. 잘 되면 기록 창에 '[시험] 통과'가 뜹니다.\r\n"
  ";     처형이나 배신이 있었던 두 사람이 있으면 그것도 시험합니다. '오래 못 만나면 끊기'가 켬이면 오래 못 만난 두 사람도 시험합니다.\r\n"
  ";   배신: 우리 무장과 적 무장 한 명을 친애로 만들고, 다음 턴에 적 무장이 배신한 것으로 쳐서 우리 무장의 친애만 끊습니다.\r\n"
  ";     세 턴이 지나면 시험한 흔적이 남지 않습니다.\r\n"
  ";   결과창: 다음 발표 때 결과 창에 [예고] 줄을 보여 줍니다. 시험으로 보여 주는 것이라 진짜 예고로 세지 않습니다.\r\n"
  ";   두 사람의 이름: 시험할 두 사람을 직접 고릅니다. 두 이름을 -로 잇습니다. 예: 관우-두습, 왕보-하후돈\r\n"
  "시험 친애 =\r\n"
  "\r\n"
  "; 이 모드 때문에 게임이 느려지는지 재어 볼지 정합니다. (켬 또는 끔, 기본 끔)\r\n"
  ";   켬: 전략 화면에서 1분쯤, 모드를 3초씩 켰다 쉬었다 하며 화면이 얼마나 부드러운지 잽니다. 결과는 결과 창(Ctrl+R) 맨 아래와 기록 창에 나옵니다.\r\n"
  ";     재는 동안에는 결과 창을 닫아 두세요. 열려 있는 동안은 재지 않습니다.\r\n"
  ";   끔: 재지 않습니다.\r\n"
  "속도 재기 = 끔\r\n";

static int parse_hotkey(const wchar_t *v, int *mod, int *key) {
  wchar_t t[64]; int n = 0, m = 0, k = 0;
  for (; *v && n < 63; v++) if (*v > L' ') t[n++] = (wchar_t)towupper(*v);
  t[n] = 0;
  for (wchar_t *p = t, *q; ; p = q + 1) {
    q = wcschr(p, L'+'); if (q) *q = 0;
    int bit = !wcscmp(p, L"CTRL") || !wcscmp(p, L"컨트롤") ? 1 : !wcscmp(p, L"SHIFT") || !wcscmp(p, L"시프트") ? 2 : !wcscmp(p, L"ALT") || !wcscmp(p, L"알트") ? 4 : 0;
    if (bit) m |= bit;
    else if (k) return 0;
    else if (p[0] && !p[1] && ((p[0] >= L'A' && p[0] <= L'Z') || (p[0] >= L'0' && p[0] <= L'9'))) k = p[0];
    else if (p[0] == L'F' && _wtoi(p + 1) >= 1 && _wtoi(p + 1) <= 12) k = VK_F1 + _wtoi(p + 1) - 1;
    else return 0;
    if (!q) break;
  }
  if (!k || (!m && !(k >= VK_F1 && k <= VK_F12))) return 0;  // 글자 하나만으로는 안 받음
  *mod = m; *key = k;
  return 1;
}

// 숫자 줄. 못 알아보거나 범위 밖이면 기본값을 그대로 둔다
static int known;  // 방금 읽은 줄이 아는 설정이었나
static void set_num(const wchar_t *name, const wchar_t *want, const wchar_t *v, double lo, double hi, double div, double *d, int *i) {
  if (wcscmp(name, want)) return;
  known = 1;
  wchar_t *end; double x = wcstod(v, &end);
  if (end == v || !(x >= lo && x <= hi)) { char u[200]; utf8(want, u, sizeof u); note("설정 줄 '%s' 의 값이 이상해 기본값으로 씀", u); return; }
  if (d) *d = x / div;
  if (i) *i = (int)x;
}
static void set_flag(const wchar_t *name, const wchar_t *want, const wchar_t *v, int *out) {
  if (wcscmp(name, want)) return;
  known = 1;
  while (*v == L' ' || *v == L'\t') v++;
  if (*v == L'끔' || *v == L'끄' || *v == L'0') *out = 0;
  else if (*v == L'켬' || *v == L'켜' || *v == L'1') *out = 1;
  else { char u[200]; utf8(want, u, sizeof u); note("설정 줄 '%s' 의 값이 이상해 기본값으로 씀", u); }
}

// 시험 사연 줄: 창에 보이는 이유 이름, 그리고 '재야'와 '바닥 보장'
static void boost_names(wchar_t *p) {
  for (wchar_t *next; p && *p; p = next) {
    next = wcschr(p, L','); if (next) *next++ = 0;
    int hit = 0;
    if (!wcscmp(p, L"재야")) { cfg.roam = 3; hit = 1; }
    if (!wcscmp(p, L"바닥보장")) { cfg.floor = 1; hit = 1; }
    for (int i = 0; i < R_COUNT; i++) {
      wchar_t n[32]; int m = 0;
      for (const wchar_t *q = reason_name[i]; *q && m < 31; q++) if (*q > L' ') n[m++] = *q;
      n[m] = 0;
      if (!wcscmp(p, n)) { cfg.boost |= 1u << i; hit = 1; }
    }
    if (!hit && *p) { char u[200]; utf8(p, u, sizeof u); note("시험 사연: 모르는 이름 '%s'", u); }
  }
}
static const wchar_t *const renamed[][2] = {  // 0.45까지의 이름 -> 지금 이름. 옛 설정 파일도 그대로 읽힘
  { L"생성뒤창열기", L"창저절로열기" }, { L"전장몫", L"함께싸운친애비율" }, { L"비전투형확률", L"문관친애배율" }, { L"내정형확률", L"문관친애배율" }, { L"문관친애확률", L"문관친애배율" },
  { L"친애삭제", L"친애끊기" }, { L"처형삭제", L"처형으로끊길확률" }, { L"배신삭제", L"배신으로끊길확률" }, { L"전장마주침삭제", L"전장에서끊길확률" },
  { L"소원", L"오래못만나면끊기" }, { L"소원기간", L"못만난햇수" }, { L"소원삭제", L"못만나서끊길확률" }, { L"미리보기", L"다시뽑기화면" }, { L"새게임시작방식", L"새게임시작방식(인간관계)" } };
static void race_reset(void);
static int race_done(void);
static void load_config(void) {
  static FILETIME seen;
  WIN32_FILE_ATTRIBUTE_DATA a;
  if (!GetFileAttributesExW(ini, GetFileExInfoStandard, &a)) {
    if (seen.dwLowDateTime || seen.dwHighDateTime) return;  // 도중에 지우면 쓰던 값 유지
    wchar_t d[MAX_PATH + 40]; wcscpy(d, ini); *wcsrchr(d, L'\\') = 0; CreateDirectoryW(d, NULL);
    HANDLE h = CreateFileW(ini, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD done; WriteFile(h, ini_default, sizeof ini_default - 1, &done, NULL); CloseHandle(h);
    note("설정 파일을 새로 만듦");
    return;
  }
  if (!CompareFileTime(&seen, &a.ftLastWriteTime)) return;
  static char raw_ini[65536]; static wchar_t w[65536];  // 기본 글이 32KB쯤
  FILE *f = _wfopen(ini, L"rb");
  if (!f) return;
  int n = (int)fread(raw_ini, 1, sizeof raw_ini - 2, f), len = 0;
  fclose(f);
  seen = a.ftLastWriteTime;
  if (n >= 2 && !memcmp(raw_ini, "\xFF\xFE", 2)) { len = (n - 2) / 2; memcpy(w, raw_ini + 2, len * 2); }
  else {
    len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw_ini, n, w, 65535);
    if (!len) len = MultiByteToWideChar(949, 0, raw_ini, n, w, 65535);  // 옛 메모장(ANSI) 저장
  }
  w[len] = 0;
  hk_mod = 1; hk_key = 'R';
  Config old = cfg; cfg = config_default; int old_start = start_mode * 2 + start_tribe; start_mode = start_tribe = 0; empty_like = 7; quick_like = 2; quick_like_end = 0.5; quick_from = 1; quick_hate = 4; quick_hate_end = 1;
  int old_span = span, old_speed = speed_on; wchar_t want[256] = L"", old_wish[256]; fast = speed_on = 0; wcscpy(old_wish, wish); wish[0] = 0; calm_sec = 1;
  static wchar_t before[2][1024]; memcpy(before, block_names, sizeof before);
  title_size = 32; head_size = 32; body_size = 28; foot_size = 18; look = 3; card_give = 1; card_max = 3; card_rows = ROWS; card_odds[0] = 1; card_odds[1] = 0.9; card_odds[2] = 0.78; card_odds[3] = 0.66; preview_on = show_score = all_test = 0; auto_on = auto_show = news_ink = cut_on = 1; news_on = news_mine = 0; field_need = 3; cut_slain = 1; cut_left = 0.5; cut_field = 0.33; far_on = 0; far_years = 5; cut_far = 0.5; block_names[0][0] = block_names[1][0] = 0;
  for (wchar_t *line = w, *next; line; line = next) {
    next = wcschr(line, L'\n'); if (next) *next++ = 0;
    if (*line == 0xFEFF) line++;
    wchar_t *eq = wcschr(line, L'='), name[64]; int m = 0;
    if (!eq || *line == L';') continue;
    for (wchar_t *p = line; p < eq && m < 63; p++) if (*p > L' ') name[m++] = *p;
    name[m] = 0; known = 0;
    for (int k = 0; k < (int)(sizeof renamed / sizeof *renamed); k++) if (!wcscmp(name, renamed[k][0])) wcscpy(name, renamed[k][1]);
    const wchar_t *v = eq + 1;
    if (!wcscmp(name, L"친애혐오창단축키")) { known = 1; if (!parse_hotkey(v, &hk_mod, &hk_key)) note("단축키 줄을 못 알아봐서 Ctrl+R 로 씀"); }
    set_num(name, L"제목글씨크기", v, 16, 48, 1, NULL, &title_size);
    set_num(name, L"세력이름글씨크기", v, 16, 48, 1, NULL, &head_size);
    set_num(name, L"본문글씨크기", v, 16, 48, 1, NULL, &body_size);
    set_num(name, L"아래설명글글씨크기", v, 16, 24, 1, NULL, &foot_size);
    set_num(name, L"창모양", v, 0, 3, 1, NULL, &look);
    set_flag(name, L"점수보이기", v, &show_score);
    set_flag(name, L"한꺼번에시험", v, &all_test);
    set_num(name, L"친애생성량(우리세력)", v, 0, 500, 100, &cfg.like_mine, NULL);
    set_num(name, L"인연첩받는수", v, 0, 20, 1, NULL, &card_give);
    set_num(name, L"인연첩최대", v, 0, 20, 1, NULL, &card_max);
    set_num(name, L"인연첩줄수", v, 1, ROWS, 1, NULL, &card_rows);
    set_num(name, L"인연첩확률(약한세력)", v, 0, 100, 100, &card_odds[0], NULL);
    set_num(name, L"인연첩확률(비슷한세력)", v, 0, 100, 100, &card_odds[1], NULL);
    set_num(name, L"인연첩확률(강한세력)", v, 0, 100, 100, &card_odds[2], NULL);
    set_num(name, L"인연첩확률(압도하는세력)", v, 0, 100, 100, &card_odds[3], NULL);
    set_num(name, L"친애생성량(다른세력)", v, 0, 500, 100, &cfg.like_ai, NULL);
    set_num(name, L"혐오생성량(우리세력)", v, 0, 500, 100, &cfg.hate_mine, NULL);
    set_num(name, L"혐오생성량(다른세력)", v, 0, 500, 100, &cfg.hate_ai, NULL);
    if (!wcscmp(name, L"새게임시작방식(인간관계)")) {
      wchar_t t[24]; int j = 0; known = 1; for (const wchar_t *p = v; *p && j < 23; p++) if (*p > L' ') t[j++] = *p; t[j] = 0;
      if (!wcsncmp(t, L"비우고", 3)) start_mode = 2; else if (!wcsncmp(t, L"비우기", 3)) start_mode = 1; else if (wcsncmp(t, L"그대로", 3)) note("'새 게임 시작 방식' 의 값이 이상해 '그대로'로 씀");
    }
    set_flag(name, L"이민족친애도비우기", v, &start_tribe);
    set_num(name, L"친애가느려지는평균", v, 0, 7, 1, &cfg.like_from, NULL);
    set_num(name, L"느려진뒤친애양", v, 0, 100, 100, &cfg.like_end, NULL);
    set_num(name, L"비운판의모드친애칸", v, 0, 8, 1, NULL, &empty_like);
    set_num(name, L"빨리쌓기처음친애양", v, 0, 1000, 100, &quick_like, NULL);
    set_num(name, L"빨리쌓기느려지는평균", v, 0, 7, 1, &quick_from, NULL);
    set_num(name, L"빨리쌓기느려진뒤친애양", v, 0, 1000, 100, &quick_like_end, NULL);
    set_num(name, L"빨리쌓기처음혐오양", v, 0, 1000, 100, &quick_hate, NULL);
    set_num(name, L"빨리쌓기느려진뒤혐오양", v, 0, 1000, 100, &quick_hate_end, NULL);
    set_num(name, L"함께싸운친애비율", v, 0, 60, 100, &cfg.war, NULL);  // 0.21까지의 '함께 싸운 쌍 추첨 배수' 줄은 이제 안 봄
    set_num(name, L"문관친애배율", v, 0, 100, 100, &cfg.clerk, NULL);
    set_num(name, L"전체칸", v, 7, 8, 1, NULL, &cfg.slots);
    set_num(name, L"바닥보장반기", v, 0, 20, 1, NULL, &cfg.floor);
    set_num(name, L"재야친애", v, 0, 500, 100, &cfg.roam, NULL);
    set_num(name, L"모드친애칸", v, 0, 8, 1, NULL, &cfg.mod_like);
    set_num(name, L"모드혐오칸", v, 0, 8, 1, NULL, &cfg.mod_hate);
    set_flag(name, L"반기자동생성", v, &auto_on);
    set_flag(name, L"창저절로열기", v, &auto_show);
    set_flag(name, L"다른세력소식", v, &news_on);
    set_flag(name, L"우리세력소식", v, &news_mine);
    set_flag(name, L"소식글씨색", v, &news_ink);
    set_flag(name, L"속도재기", v, &speed_on);
    set_flag(name, L"친애끊기", v, &cut_on);
    set_num(name, L"처형으로끊길확률", v, 0, 100, 100, &cut_slain, NULL);
    set_num(name, L"배신으로끊길확률", v, 0, 100, 100, &cut_left, NULL);
    set_num(name, L"전장에서끊길확률", v, 0, 100, 100, &cut_field, NULL);
    set_num(name, L"전장마주침횟수", v, 0, 10, 1, NULL, &field_need);
    set_flag(name, L"오래못만나면끊기", v, &far_on);
    set_num(name, L"못만난햇수", v, 1, 10, 1, NULL, &far_years);
    set_num(name, L"못만나서끊길확률", v, 0, 100, 100, &cut_far, NULL);
    set_num(name, L"창열기전기다림", v, 0.2, 20, 1, &calm_sec, NULL);
    set_flag(name, L"빠른시험", v, &fast);
    set_flag(name, L"다시뽑기화면", v, &preview_on);
    if (!wcscmp(name, L"시험사연")) { int j = 0; known = 1; for (const wchar_t *p = v; *p && j < 255; p++) if (*p > L' ') want[j++] = *p; want[j] = 0; }
    if (!wcscmp(name, L"시험친애")) { int j = 0; known = 1; for (const wchar_t *p = v; *p && j < 255; p++) if (*p > L' ') wish[j++] = *p; wish[j] = 0; }
    set_num(name, L"적세력우호도", v, 0, 200, 1, NULL, &cfg.enemy);
    set_flag(name, L"풍년흉년", v, &cfg.winds);
    set_flag(name, L"주의반영", v, &cfg.ideology);
    set_flag(name, L"군주포함", v, &cfg.rulers);
    for (int k = 0; k < 2; k++) if (!wcscmp(name, k ? L"혐오막기" : L"친애막기")) {
      int j = 0; known = 1;
      for (const wchar_t *p = v; *p && j < 1023; p++) if (*p > L' ') block_names[k][j++] = *p;
      block_names[k][j] = 0;
    }
    if (!known && m) { char u[200]; utf8(name, u, sizeof u); note("설정 파일에 모르는 이름: '%s'. 이 줄은 안 읽음", u); }
  }
  if (look) look = 3;  // 1, 2는 0.43까지 있던 후보
  if (all_test) {  // 한 줄로 강제 시험을 모두 켬: 불러오자마자 결과 창
    fast = auto_on = auto_show = news_on = news_mine = cut_on = 1; look = 3; wcscpy(wish, L"결과창");
    cfg.like_mine = cfg.like_ai = cfg.hate_mine = cfg.hate_ai = 5;
    card_give = card_max = 3;  // 첫 장 성공, 둘째 꽝, 셋째 성공 (use_card)
    note("한꺼번에 시험 켬: 불러온 턴에 바로 결과 창, 생성량 5배. 저장하지 말 것");
  }
  if (old_start != start_mode * 2 + start_tribe) { start_due = 1; stamp = 0; }
  span = fast ? 9 : 18;
  if (fast) boost_names(want); else wish[0] = 0;
  if (*wish && (wcscmp(wish, old_wish) || span != old_span)) { wish_due = 1; wish_said = 0; memset(tested, 0, sizeof tested); }
  if (!old_speed) race_last[0] = 0;  // 새로 켰으면 지난번 결과는 안 보여 줌
  if (speed_on && (!old_speed || race_done())) race_reset();  // 끝난 뒤 설정을 다시 저장하면 또 잼
  if (span != old_span) { period = LATEST; note("빠른 시험 %s: %d달마다 만듦", fast ? "켬" : "끔", span / 3); }
  if (memcmp(&old, &cfg, sizeof cfg) || memcmp(before, block_names, sizeof before)) stamp = 0;  // 규칙 설정이 바뀌면 다시 계산
  note("설정 읽음: 단축키 조합 %d, 키 0x%X", hk_mod, hk_key);
}

// ---- 휠: 마우스가 우리 창 위에 있을 때만 쪽을 넘기고, 그때는 지도가 같이 움직이지 않게 게임에 넘기지 않는다 ----
static volatile LONG wheel;
static int in_pane(HWND w, POINT p, int *x, int *y) {  // 우리 창 안의 자리로. 화면은 1920x1080 기준으로 늘어남
  RECT r;
  if (!ScreenToClient(w, &p) || !GetClientRect(w, &r) || r.right <= 0 || r.bottom <= 0) return 0;
  *x = MulDiv(p.x, 1920, r.right) - (1920 - WIN_W) / 2; *y = MulDiv(p.y, 1080, r.bottom) - (1080 - WIN_H) / 2;
  return 1;
}
static int over_window(HWND w, POINT p) {
  int x, y;
  return !in_pane(w, p, &x, &y) || (x >= 0 && x < WIN_W && y >= 0 && y < WIN_H);
}
// ---- 쪽 막대 끌기: 막대나 그 둘레를 누르면 잡고, 누른 채 움직이면 그 높이의 쪽으로. 그 누름은 게임에 넘기지 않는다 ----
#define BAR_X (WIN_W - 56)
static int bar_len(void) { return pages > 1 ? LIST_H / pages < 30 ? 30 : LIST_H / pages : 0; }  // 조각의 길이. 0이면 막대 없음
static int bar_at(int p) { return pages > 1 ? (LIST_H - bar_len()) * p / (pages - 1) : 0; }
static int bar_page(int top) {  // 조각의 윗끝이 여기면 몇째 쪽인가
  int span = LIST_H - bar_len(), to = pages > 1 && span > 0 ? (top * (pages - 1) + span / 2) / span : 0;
  return to < 0 ? 0 : to >= pages ? pages - 1 : to;
}
static volatile LONG grab;  // 0 안 잡음, 1 끄는 중, 2 놓음(마지막 자리로 한 번 더 맞춤)
static volatile int grab_y, grab_off;  // 마우스의 높이(창 안), 조각의 윗끝에서 잡은 데까지
static HWND grab_wnd;
static int grab_try(HWND w, POINT p) {
  int x, y;
  if (!pane || pending || look != 3 || card_view || pages < 2 || !in_pane(w, p, &x, &y)) return 0;
  if (x < BAR_X - 16 || x >= BAR_X + 18 || y < LIST_Y - 8 || y >= LIST_Y + LIST_H + 8) return 0;  // 막대는 가늘어서 둘레까지 넓게
  int in = y - LIST_Y - bar_at(page);
  grab_wnd = w; grab_y = y; grab_off = in >= 0 && in < bar_len() ? in : bar_len() / 2;  // 빈 곳을 누르면 조각의 가운데가 그리로
  InterlockedExchange(&grab, 1);
  return 1;
}
static int mouse_held(POINT *p);
#ifndef OWN_MOUSE  // 시험에서는 가짜 마우스로 바꿔 끼움
static int mouse_held(POINT *p) { return (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) & 0x8000) && GetCursorPos(p); }
#endif
static LRESULT CALLBACK on_msg(int code, WPARAM wp, LPARAM lp) {
  static int ate;  // 누름을 우리가 받았으면 떼는 것도 우리가 받음
  if (code >= 0 && wp == PM_REMOVE) {
    MSG *m = (MSG *)lp;
    if (m->message == WM_LBUTTONDOWN || m->message == WM_LBUTTONDBLCLK) { ate = grab_try(m->hwnd, m->pt); if (ate) m->message = WM_NULL; }
    else if (m->message == WM_LBUTTONUP && ate) { ate = 0; InterlockedCompareExchange(&grab, 2, 1); m->message = WM_NULL; }
    if (m->message == WM_MOUSEWHEEL && pane && over_window(m->hwnd, m->pt)) {
      InterlockedExchangeAdd(&wheel, GET_WHEEL_DELTA_WPARAM(m->wParam));
      m->message = WM_NULL;
    }
  }
  return CallNextHookEx(NULL, code, wp, lp);
}
static void watch_wheel(void) {
  static HHOOK hook; static int fail;
  if (hook || fail >= 3) return;
  DWORD pid = 0, tid = GetWindowThreadProcessId(GetForegroundWindow(), &pid);
  if (pid != GetCurrentProcessId()) return;
  hook = SetWindowsHookExW(WH_GETMESSAGE, on_msg, NULL, tid);
  if (hook) note("휠 듣기 시작"); else { fail++; note("휠 듣기 실패 %lu", GetLastError()); }
}

// ---- 게임 자료 읽기 (읽기만) ----
static uint64_t mix(uint64_t h, const void *p, size_t n) {
  const uint8_t *b = p;
  while (n--) h = (h ^ *b++) * 0x100000001B3ull;
  return h;
}
// 맞닿은 도시와 세력 우호도. 확인값이 다르면 그 부분만 빼고 계산한다
static void read_world(uintptr_t root, const int *of) {
  static int told_city = -1, told_force = -1;
  int cities = 0, forces = 0, alive = 0;
  memset(world.adj, 0, sizeof world.adj);
  memset(world.friendly, 50, sizeof world.friendly);
  for (int c = 1; c <= 51; c++) {
    uintptr_t o = rq(root + OFF_CITY + c * 8); uint16_t no = 0; uint8_t adj[10];
    if (!o || !rd(o + 0x4E, &no, 2) || no != c || !rd(o + 0x58, adj, sizeof adj)) continue;
    cities++;
    for (int k = 0; k < 10; k++) if (adj[k] && adj[k] < MAX_BASE) world.adj[c][adj[k]] = world.adj[adj[k]][c] = 1;
  }
  uint8_t used[MAX_FACTION] = {0};
  for (int c = 0; c < MAX_FACTION; c++) if (of[c] > 0) used[of[c]] = 1;
  for (int f = 1; f < MAX_FACTION; f++) {
    if (!used[f]) continue;
    alive++;
    uintptr_t o = rq(root + OFF_FORCE + f * 8); uint8_t v[MAX_FACTION];
    if (!o || !rd(o + 0x13, v, sizeof v) || v[f] != 100) continue;
    memcpy(world.friendly[f], v, sizeof v); forces++;
  }
  if (cities != told_city || forces != told_force) note("맞닿은 도시 %d/51곳, 우호도 %d/%d세력 읽음", told_city = cities, told_force = forces, alive);
}
// 무장 수를 늘리는 다른 모드가 있으면 표가 길어진다. 앞의 칸들이 그대로일 때만 그 칸들을 다루고, 늘어난 칸은 읽지도 쓰지도 않는다
// 그대로인지: 칸마다 맨 앞에 있는 표시(무장 자료의 함수표 주소)가 첫 칸부터 마지막 칸까지 모두 같은가
static int rows_fit(uintptr_t table, uint32_t len) {
  if (len == MAX_PEOPLE) return 1;
  if (len < MAX_PEOPLE || len > 20000) return 0;
  uint64_t first, now; memcpy(&first, raw, 8);
  if (!first) return 0;
  for (int i = 1; i < MAX_PEOPLE; i++) { memcpy(&now, raw + i * REC, 8); if (now != first) return 0; }
  return rd(table + (uintptr_t)(len - 1) * REC, &now, 8) && now == first;
}
static int cannot_read;  // 0 읽음, 1 자료 준비 전, 2 무장표가 다름. 화면마다 다시 해 보므로 로그에는 바뀔 때만 적음
static int read_game(uint64_t *hash) {
  uintptr_t root = rq(base + RVA_ROOT);
  if (root < 0x10000 || (root & 7)) { if (cannot_read != 1) note("자료 준비 전"); cannot_read = 1; return 0; }
  uintptr_t table = rq(root + OFF_PEOPLE), g = rq(root + OFF_GAME);
  uint32_t len = 0; uint8_t d[8];
  if (!table || !g || !rd(table - 8, &len, 4) || len < MAX_PEOPLE || !rd(g + 0x34, d, 8) || !rd(table, raw, sizeof raw) || !rows_fit(table, len)) {
    if (cannot_read != 2) note("무장표를 못 읽음 (길이 %u, 아는 길이 %d): 읽힐 때까지 아무것도 안 함", len, MAX_PEOPLE);
    cannot_read = 2; return 0;
  }
  cannot_read = 0;
  static uint32_t told_len = MAX_PEOPLE;
  if (told_len != len) { told_len = len; note("무장표 길이 %u: 다른 모드가 늘린 것으로 보고 앞의 %d칸만 다룸", len, MAX_PEOPLE); }
  year = d[0] | d[1] << 8; month = d[2]; day = d[3];
  player = d[6] < MAX_FACTION ? d[6] : -1;
  int *of = corps_of;
  for (int c = 0; c < MAX_FACTION; c++) {
    uintptr_t o = rq(root + OFF_CORPS + c * 8); uint8_t f = 0xFF;
    of[c] = o && rd(o + 0x10, &f, 1) && f < MAX_FACTION ? f : -1;
  }
  for (int i = 0; i < MAX_PEOPLE; i++) person_parse(&people[i], i, raw + i * REC, of);
  uint16_t seed = 0; rd(g + 0x45C, &seed, 2); world.seed = seed;
  read_world(root, of);
  uint64_t h = mix(0xCBF29CE484222325ull, people, sizeof people);
  h = mix(h, &world, sizeof world);
  *hash = mix(h, d, sizeof d);
  return 1;
}

static void read_book(void);
static void find_slain(const Snap *was, const Snap *is, int next);
static uint16_t old_like[MAX_PEOPLE][8];  // 바로 앞 턴의 친애 칸 (죽은 사람을 게임이 지웠을 수 있어 처형 때 함께 봄)
static int nbook, npast;
// ---- 순 기록 ----
static uint8_t base_owner(uintptr_t root, int n) {  // 거점 번호 -> 세력
  uintptr_t o = n <= 0x33 ? rq(root + OFF_CITY + n * 8) : rq(root + OFF_GATE + (n - 0x33) * 8);
  uint8_t c = 0xFF;
  return o && rd(o + 0x30, &c, 1) && c > 0 && c < MAX_FACTION && corps_of[c] > 0 ? (uint8_t)corps_of[c] : 255;
}
static int carts;  // 이번에 뺀 수송 부대 수
static uint8_t army_zone(uintptr_t root, int n) {
  uintptr_t o = rq(root + OFF_ARMY + n * 8), h, a; uint16_t hex = 0, area = 0; uint8_t zone = 0;
  uint8_t what = 0; if (o && rd(o + 0x10, &what, 1) && what == 2) { carts++; return 0; }  // 수송 부대는 출진으로 안 봄
  if (!o || !rd(o + 0x2A, &hex, 2) || hex >= 48400) return NOZONE;
  h = rq(root + OFF_HEX + hex * 8);
  if (!h || !rd(h + 0x12, &area, 2) || !area || area > 500) return NOZONE;
  a = rq(root + OFF_AREA + area * 8);
  return a && rd(a + 0x34, &zone, 1) && zone > 0 && zone < MAX_BASE ? zone : NOZONE;
}
static void take_snap(Snap *s) {  // read_game 바로 뒤에 부른다
  uintptr_t root = rq(base + RVA_ROOT);
  uint8_t zone[501] = {0};
  memset(s, 0, sizeof *s); carts = 0;
  s->magic = SNAP_MAGIC; s->when = year * 36 + (month - 1) * 3 + (day - 1) / 10;
  memset(s->owner, 255, sizeof s->owner);
  for (int n = 1; n <= 0x3D; n++) s->owner[n] = base_owner(root, n);
  hist_blank(s);
  for (int i = 0; i < MAN; i++) {
    const Person *p = &people[i]; Seen *m = &s->man[i];
    if (i >= OLD_MAN && !person_related(p)) continue;
    int at = raw[i * REC + 0xE4] | raw[i * REC + 0xE5] << 8, n = at - 0x3D;
    m->faction = p->id && p->faction > 0 ? (uint8_t)p->faction : 255;
    if (!p->id) continue;
    m->city = (uint8_t)p->city; m->status = (uint8_t)p->status;
    if (n >= 1 && n <= 500) { if (!zone[n]) zone[n] = army_zone(root, n); m->zone = zone[n]; }
    memcpy(m->abil, raw + i * REC + 0xEC, 5);
  }
}
// 기록 파일은 설정 파일 옆의 '기록' 폴더에 둔다. 0.44까지는 설정 파일과 같은 자리였다: 켤 때 한 번 복사해 온다(keep_copy).
// 복사를 못 했으면 옛 자리의 것을 그대로 쓴다. 0.44로 되돌릴 수 있게 옛 것은 지우지 않는다
#define KEEP L"기록"
static int there(const wchar_t *p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static void beside(wchar_t *p, const wchar_t *folder, const wchar_t *name) { wcscpy(p, ini); _snwprintf(wcsrchr(p, L'\\') + 1, 60, L"%ls%ls", folder, name); }
static void keep_path(wchar_t *p, const wchar_t *kind) {
  wchar_t name[40], d[MAX_PATH + 100]; _snwprintf(name, 39, kind, now_seed); name[39] = 0;
  beside(p, KEEP L"\\", name); if (there(p)) return;
  beside(d, L"", KEEP); int made = there(d);
  beside(d, L"", name); if (there(d) || !made) wcscpy(p, d);
}
static void keep_copy(void) {
  static const wchar_t *const kind[3] = { L"record_*.bin", L"ledger_*.txt", L"missed_*.bin" }; int n = 0, bad = 0;
  wchar_t from[MAX_PATH + 340], to[MAX_PATH + 340], part[MAX_PATH + 344]; WIN32_FIND_DATAW e;
  beside(to, L"", KEEP); CreateDirectoryW(to, NULL);
  for (int k = 0; k < 3; k++) {
    beside(from, L"", kind[k]); HANDLE h = FindFirstFileW(from, &e);
    if (h == INVALID_HANDLE_VALUE) continue;
    do {
      if (wcslen(e.cFileName) > 40) continue;
      beside(from, L"", e.cFileName); beside(to, KEEP L"\\", e.cFileName);
      if (there(to)) continue;
      wcscpy(part, to); wcscat(part, L".x");  // 복사하다 꺼져도 반쪽 파일이 진짜 이름으로 남지 않게
      if (CopyFileW(from, part, FALSE) && MoveFileW(part, to)) n++; else { DeleteFileW(part); bad++; }
    } while (FindNextFileW(h, &e));
    FindClose(h);
  }
  if (n || bad) note("기록 파일 %d개를 Sympathy\\기록 으로 복사함%s", n, bad ? ", 못 옮긴 것은 옛 자리의 것을 씀" : "");
}
static void record_path(wchar_t *p, int more) { keep_path(p, more ? L"record_%u_new.bin" : L"record_%u.bin"); }
// i번째 기록. 1401번부터의 무장은 다른 파일(more)의 같은 칸에 있고, 없거나 짝이 안 맞으면 빈칸으로 둔다
static int read_snap(FILE *f, FILE *more, int i, Snap *s) {
  static More e;
  if (fseek(f, (long)(i - 1) * SNAP_FILE, SEEK_SET) || fread(s, SNAP_FILE, 1, f) != 1) return 0;
  hist_blank(s);
  if (more && !fseek(more, (long)(i - 1) * (long)sizeof e, SEEK_SET) && fread(&e, sizeof e, 1, more) == 1 && e.magic == MORE_MAGIC && e.when == s->when) memcpy(&s->man[NEW_MAN], e.man, sizeof e.man);
  return 1;
}
static void save_more(const Snap *s, int n) {  // 앞에 n 칸이 있음
  static More e; wchar_t p[MAX_PATH + 100]; int any = 0, ok = 0; record_path(p, 1);
  for (int i = NEW_MAN; i < MAN; i++) any |= s->man[i].status;
  FILE *f = _wfopen(p, L"r+b"); if (!f && !any) return;  // 그런 무장이 한 번도 없었으면 파일을 안 만듦
  if (!f) f = _wfopen(p, L"w+b");
  if (f) {
    e.magic = MORE_MAGIC; e.when = s->when; memcpy(e.man, &s->man[NEW_MAN], sizeof e.man);
    ok = !fseek(f, n * (long)sizeof e, SEEK_SET) && fwrite(&e, sizeof e, 1, f) == 1;
    if (fclose(f)) ok = 0;
  }
  if (!ok) note("추가 무장의 기록을 못 씀");
}
// 파일의 기록은 앞 기록을 가리켜 갈래를 이룬다. 지금 상태와 가장 비슷한 기록을 찾아 그 갈래만 되짚어 읽는다
static int left;  // 전략 화면을 떠났다 옴: 세이브를 불러왔을 수 있음
static int tip;  // 지금 갈래의 마지막 기록 번호 (파일에서 몇 번째, 1부터). 0 = 없음
#define MAX_REC 65534
#define NEW_START 65535  // 파일에 다른 기록이 있지만 이어지지 않는 첫 기록
// again: 바로 다음 턴으로 넘어온 경우. 똑같은 기록이 이미 있을 때만 그것을 쓰고, 조금이라도 다르면 0 (새로 적음)
static uint8_t chain[8192];  // 지금 갈래에 속한 기록 번호들 (장부에서 이 갈래의 것만 고를 때 씀)
static void chain_add(int i) { chain[i >> 3] |= 1 << (i & 7); }
static int on_chain(int i) { return i > 0 && i < 65536 && chain[i >> 3] >> (i & 7) & 1; }
static int same_state(const Snap *a, const Snap *b) { return !memcmp(a->owner, b->owner, sizeof a->owner) && !memcmp(a->man, b->man, sizeof a->man); }
static int find_branch(const Snap *cur, int again) {
  static Snap s; static struct { uint16_t when, prev; } head[MAX_REC + 1];
  wchar_t p[MAX_PATH + 100]; int n = 0, best = 0, cost = 1 << 30, active = 0, now = cur->when, near_when = -1;
  record_path(p, 0); if (!again) { hist_clear(); memset(chain, 0, sizeof chain); }
  FILE *f = _wfopen(p, L"rb");
  if (!f) { note("기록 파일 record_%u.bin 없음: 새로 시작", now_seed); return 0; }
  record_path(p, 1); FILE *more = _wfopen(p, L"rb");
  uint32_t h[2];
  while (n < MAX_REC && !fseek(f, (long)n * SNAP_FILE, SEEK_SET) && fread(h, sizeof h, 1, f) == 1 && h[0] == SNAP_MAGIC) {
    n++; head[n].when = (uint16_t)h[1]; head[n].prev = (uint16_t)(h[1] >> 16);
    if (head[n].when <= now && head[n].when > near_when) near_when = head[n].when;
  }
  for (int i = 1; i <= n; i++) {
    if (head[i].when > now || head[i].when < near_when - 2 || (again && head[i].when != now)) continue;
    if (!read_snap(f, more, i, &s) || (again && !same_state(cur, &s))) continue;
    int all, d = hist_differs(cur, &s, &all), c = d + 10 * (now - s.when);
    if (c < cost || (c == cost && best != tip)) { cost = c; best = i; active = all; }  // 같으면 하던 갈래, 아니면 나중 것
  }
  if (again && !best) { fclose(f); if (more) fclose(more); return 0; }
  hist_clear();
  if (best && now - head[best].when < 36 && (cost - 10 * (now - head[best].when)) * 2 > active) {
    note("비슷한 기록이 없음 (%d명 중 %d 다름): 새 갈래로 시작", active, cost); best = 0;
  }
  memset(chain, 0, sizeof chain);
  for (int i = best, w = 1 << 30; i > 0 && i <= n && head[i].when < w; ) {  // 갈래 전체 (연도 제한 없이)
    w = head[i].when; chain_add(i);
    if (head[i].prev == NEW_START) break;
    if (head[i].prev) i = head[i].prev;
    else do i--; while (i > 0 && head[i].when >= w);
  }
  int got = 0;
  for (int i = best, w = 1 << 30; i > 0 && i <= n && head[i].when < w && head[i].when > now - HIST; ) {
    w = head[i].when;
    if (!read_snap(f, more, i, &s)) break;
    hist_put(&s); got++;
    if (head[i].prev == NEW_START) break;
    if (head[i].prev) i = head[i].prev;
    else do i--; while (i > 0 && head[i].when >= w);  // 0.13 기록: 파일에서 바로 앞 날짜
  }
  fclose(f); if (more) fclose(more);
  note("기록 파일 record_%u.bin: 전체 %d순, %d번 기록에서 이어짐(다름 %d), 이 갈래 %d순", now_seed, n, best, best ? cost : 0, got);
  return best;
}
static int save_record(Snap *s) {  // 적은 기록 번호, 못 적으면 0
  wchar_t p[MAX_PATH + 100]; record_path(p, 0);
  FILE *f = _wfopen(p, L"r+b"); if (!f) f = _wfopen(p, L"w+b");
  if (!f) { note("기록 파일을 못 엶"); return 0; }
  fseek(f, 0, SEEK_END);
  int n = (int)(ftell(f) / SNAP_FILE), ok = 0;
  s->prev = (uint16_t)(tip || !n ? tip : NEW_START);
  // 쓰다 끊긴 조각은 덮어씀
  if (n < MAX_REC && !fseek(f, (long)n * SNAP_FILE, SEEK_SET)) ok = fwrite(s, SNAP_FILE, 1, f) == 1;
  if (fclose(f)) ok = 0;
  if (!ok) note("기록을 다 못 씀"); else save_more(s, n);
  return ok ? n + 1 : 0;
}
static void name_of(int slot, wchar_t *out);
static void note_added(void) {  // 1401번부터의 무장: 누가 대상이고 몇 명이 고용무장인지. 사람 수가 바뀔 때만
  static int told = -1; int in = 0, hired = 0, line = 0;
  for (int i = NEW_MAN; i < MAX_PEOPLE; i++) if (people[i].id && people[i].status >= 1 && people[i].status <= 6) { if (person_related(&people[i])) in++; else hired++; }
  if (told == in * 1000 + hired) return;
  told = in * 1000 + hired; note("추가 무장: 대상 %d명(직접 만든 무장, 발탁, DLC), 고용이라 뺌 %d명", in, hired);
  for (int i = NEW_MAN; i < MAN && line < 15; i++) {
    const Person *p = &people[i]; const uint8_t *o = raw + i * REC; wchar_t w[17]; char u[100];
    if (!person_related(p) || p->status < 1 || p->status > 6) continue;
    name_of(i, w); utf8(w, u, sizeof u); line++;
    note("  순번 %d 번호 %d %s: 신분 %d 세력 %d, 통무지정매 %d %d %d %d %d, 표시 %04X, 생년 %d, 상성 %d 주의 %d, 가문 %d 부 %d 모 %d 배우자 %d 의형 %d, 친애 %d %d", i, p->id, u, p->status, p->faction,
         p->ldr, p->war, p->intl, p->pol, p->chm, o[0x15E] | o[0x15F] << 8, p->birth, p->affinity, p->ideology, o[0xB2] | o[0xB3] << 8, p->father, p->mother, p->spouse, p->sworn, p->like[0], p->like[1]);
  }
}
// 날짜가 바뀌었으면 한 번 기록. 불러왔을 수 있으면 갈래부터 찾는다
static void watch_date(void) {
  uintptr_t g = rq(rq(base + RVA_ROOT) + OFF_GAME); uint8_t d[4]; uint16_t seed = 0;
  if (!g || !rd(g + 0x34, d, 4) || !rd(g + 0x45C, &seed, 2) || !seed || !d[2] || !d[3]) return;
  int when = (d[0] | d[1] << 8) * 36 + (d[2] - 1) * 3 + (d[3] - 1) / 10;
  if (seed == now_seed && when == now_when && !left) return;
  uint64_t h; static Snap s;
  if (!read_game(&h)) return;
  take_snap(&s);
  if (s.when != when) return;
  // 턴을 넘길 때마다 화면을 떠났다 오므로, 바로 다음 순이면 불러오기가 아니라 이어 하기로 본다
  int next = seed == now_seed && now_when >= 0 && when > now_when && when <= now_when + (left ? 1 : 3);
  left = 0;
  if (!next) {
    if (seed != now_seed) tip = 0;
    now_seed = seed; tip = find_branch(&s, 0);
  } else { int same = find_branch(&s, 1); if (same) tip = same; }
  int last = when - 1; while (last > when - HIST && !hist_at(last)) last--;
  if (!hist_at(when) && last > when - HIST && last < when - 1) note("빠진 턴 %d개 (%d.%d.%d 앞, %s)", when - 1 - last, year, month, day, next ? "진행 중" : "화면을 떠났다 옴");
  now_when = when; check_half = wish_due = start_due = 1;
  note_added();
  read_book();
  if (nbook && !next) note("장부: 전체 %d쌍, 지금 세이브에 있는 것 %d쌍", nbook, npast);
  if (!hist_at(when)) {  // 이미 적은 날짜로 불러온 것이 아님
    int at = save_record(&s);
    if (at) { if (!tip) memset(chain, 0, sizeof chain); tip = at; chain_add(at); }
    hist_put(&s);
    if (at && last >= when - 2 && hist_at(last)) find_slain(hist_at(last), &s, next);
  }
  for (int i = 0; i < MAX_PEOPLE; i++) memcpy(old_like[i], people[i].like, sizeof old_like[i]);
}
static void read_facts(void) {  // 이번 순에 바뀐 소속까지 반영하되, 순 기록은 순 시작 때 것을 남긴다
  static Snap fresh, kept;
  take_snap(&fresh);
  const Snap *k = hist_at(fresh.when); int had = k != 0;
  if (had) { kept = *k; for (int i = 0; i < MAN; i++) fresh.man[i].zone = kept.man[i].zone; }
  hist_put(&fresh);
  hist_facts(fresh.when, &world, &facts);
  hist_average(fresh.when, people, MAX_PEOPLE);
  if (had) hist_put(&kept);
  int n = 0, c[8] = {0}, held = 0, late = 0;
  for (int w = fresh.when - HIST + 1; w <= fresh.when; w++) n += hist_at(w) != 0;
  turns = n;
  for (int a = 1; a < MAN; a++) {
    held += fresh.man[a].status == 6;
    for (int b = 1; b < MAN; b++) {
      int f = facts.fight[a][b], q = facts.bond[a][b];
      if (a < b) { c[0] += !!(f & F_SORTIE); late += (f & (F_SORTIE | F_LATE)) == F_LATE; c[1] += !!(f & F_BATTLE); c[2] += !!(f & F_HELP); c[3] += !!(f & F_FOE); c[4] += !!(q & B_MATE); c[5] += !!(q & B_CELL); }
      c[6] += !!(q & B_LEFT); c[7] += !!(q & B_CAPTOR);
    }
  }
  note("기록 %d순, 최근 6달 중 %d달. 쌍: 함께 출진 %d(+두 순 안에 뒤따름 %d), 같은 전장 %d, 원군 %d, 적 맞섬 %d, 옛 동료 %d, 포로 동기 %d, 등 돌림 %d, 포로 원한 %d (지금 포로 %d명, 수송 부대 %d)",
       n, facts.months, c[0], late, c[1], c[2], c[3], c[4], c[5], c[6], c[7], held, carts);
}

static void copy_text(wchar_t *to, int n, const wchar_t *from) { wcsncpy(to, from, n - 1); to[n - 1] = 0; }
static void name_of(int slot, wchar_t *out) {  // out은 17칸
  const Person *p = &people[slot]; int n = 0;
  for (int i = 0; i < 8 && p->sur[i]; i++) out[n++] = p->sur[i];
  for (int i = 0; i < 8 && p->given[i]; i++) out[n++] = p->given[i];
  out[n] = 0;
}
static void ruler_name(int f, wchar_t *out) {
  if (!f) { wcscpy(out, L"재야"); return; }
  if (f >= 0 && f < MAX_FACTION && ruler[f] >= 0) name_of(ruler[f], out);
  else wcscpy(out, L"?");
}
static const wchar_t *pick_why(const Pick *p) {  // 다른 사연으로 이름이 붙은 쌍도 함께 싸웠으면 앞에 적는다
  static wchar_t w[20];
  if (!p->war || p->reason == R_BATTLE || p->reason == R_SORTIE) return reason_name[p->reason];
  _snwprintf(w, 19, L"%ls·%ls", p->war > 1 ? L"전장" : L"출진", reason_name[p->reason]);
  return w;
}
static void pair_text(const Pick *p, wchar_t *out) {  // out은 CELL칸
  wchar_t a[17], b[17]; name_of(p->a, a); name_of(p->b, b);
  _snwprintf(out, CELL - 1, L"%ls%ls %ls %ls  %ls %g", p->kind ? L"[혐오] " : L"", a, p->oneway ? L"→" : L"↔", b,
             pick_why(p), (double)p->score);
  out[CELL - 1] = 0;
}

// 화면용 색 코드: ^01 흰색, ^02 파랑(정예), ^03 빨강(혐오), ^05 연두(표시), ^00 칸의 원래 색(회색, style_text). 세 글자짜리만 써야 가운데 정렬이 안 밀린다
// 글 칸 k 에 한 쌍. text 는 옛 모양과 기록용, trio 는 새 모양용(파랑은 표 74번, 혐오는 칸 색을 빨강으로 두므로 색 코드가 없음)
#define BLUE L"^07~74~"
static void name_cell(wchar_t *out, const wchar_t *s, int blue) { _snwprintf(out, 31, blue ? BLUE L"%ls^00" : L"%ls", s); out[31] = 0; }
static const wchar_t *arrow(int oneway) { return oneway == 2 ? L"←" : oneway ? L"→" : L"↔"; }
static void pair_cell(Cell *o, int kind, const wchar_t *a, int ea, const wchar_t *b, int eb, int oneway, const wchar_t *front, const wchar_t *rear, const wchar_t *why, double score) {  // front, rear: 두 사람의 세력이 다르면 앞사람과 뒷사람의 세력(유비군, 조조군)
  wchar_t num[16] = L""; if (score >= 0 && show_score) _snwprintf(num, 15, L" %.1f", score);
  name_cell(o->a, a, ea && !kind); name_cell(o->b, b, eb && !kind); o->red = kind; o->oneway = oneway;
  _snwprintf(o->why, 71, L"(%ls%ls)", why, num); o->why[71] = 0; 
  for (int i = 0; i < 2; i++) { const wchar_t *s = i ? rear : front; _snwprintf(o->camp[i], 19, s[0] ? L"[%ls]" : L"%ls", s); o->camp[i][19] = 0; }
}
static void line_text(int k, const wchar_t *tag, int kind, const wchar_t *a, int ea, const wchar_t *b, int eb, int oneway, const wchar_t *front, const wchar_t *rear, const wchar_t *why, double score) {
  const wchar_t *c = kind ? L"^03" : L"^01"; wchar_t *out = text[k]; Cell *o = &trio[k];
  copy_text(o->tag, 16, tag); for (size_t n = wcslen(o->tag); n && o->tag[n - 1] == L' '; ) o->tag[--n] = 0;
  pair_cell(o, kind, a, ea, b, eb, oneway, front, rear, why, score);
  _snwprintf(out, CELL - 1, L"%ls%ls%ls%ls%ls%ls %ls%ls %ls%ls  ^00%ls", tag, o->camp[0], o->camp[1], kind ? L"^03[혐오] " : L"",
             !kind && ea ? L"^02" : c, a, c, arrow(oneway), !kind && eb ? L"^02" : c, b, o->why);
  out[CELL - 1] = 0;
}
static int side_at(const Snap *s, int i) {  // 그때 어느 세력 사람이었나 (포로는 원래 세력). 0 = 재야, -1 = 모름
  if (!s || i < 1 || i >= MAN || !s->man[i].status) return -1;
  return s->man[i].status <= 6 && s->man[i].status != ROAMING && s->man[i].faction != 255 ? s->man[i].faction : 0;
}
static void camp_name(const Snap *s, int f, wchar_t *out) {  // 그때의 세력을 '유비군'처럼. out 은 18칸
  out[0] = 0;
  if (!f) wcscpy(out, L"재야");
  else for (int i = 1; i < MAN; i++) if (s->man[i].status == 1 && s->man[i].faction == f) { name_of(i, out); wcscat(out, L"군"); break; }
}
// 두 사람이 when 에 다른 세력이었으면 저마다의 세력을 fa_, fb_ 에 적는다. 이 화면의 세력(home) 사람이 뒤에 있으면 1 (앞뒤를 바꿔 보여야 함)
static int foreign(int when, int home, int a, int b, wchar_t *fa_, wchar_t *fb_) {  // 저마다 18칸
  const Snap *s = hist_at(when); int fa = side_at(s, a), fb = side_at(s, b);
  fa_[0] = fb_[0] = 0;
  if (fa < 0 || fb < 0 || fa == fb) return 0;
  camp_name(s, fa, fa_); camp_name(s, fb, fb_);
  return fa != home && fb == home;
}
static void show_pair(int k, const wchar_t *tag, int kind, int when, int home, int a, const wchar_t *na, int b, const wchar_t *nb, int oneway, const wchar_t *why, double score) {
  wchar_t fa[18], fb[18]; int turn = foreign(when, home, a, b, fa, fb), x = turn ? b : a, y = turn ? a : b;
  line_text(k, tag, kind, turn ? nb : na, person_elite(&people[x]), turn ? na : nb, person_elite(&people[y]), turn && oneway ? 2 : oneway, turn ? fb : fa, turn ? fa : fb, why, score);
}
static void row_text(int i, int k) {
  const Pick *p = &res.pick[i]; wchar_t a[17], b[17]; int home = player; name_of(p->a, a); name_of(p->b, b);
  for (int f = 0; side && f < res.nfaction; f++) if (i >= res.faction[f].first && i < res.faction[f].first + res.faction[f].npick) home = res.faction[f].id;
  show_pair(k, L"", p->kind, now_when, home, p->a, a, p->b, b, p->oneway, pick_why(p), p->score);
}

// ---- 장부: 모드가 실제로 넣은 관계. 게임 폴더\Sympathy\기록\ledger_시드.txt 에 한 줄씩 덧붙이기만 한다 ----
// 어느 턴 기록(node)에서 넣었는지를 적어 두고, 지금 세이브의 갈래에 있고 게임에도 실제로 있는 것만 보여준다 (저장 안 하고 끈 것은 안 보임)
#define MAX_GIVE 16000
// kind 0 친애, 1 혐오, 2 반기 처리 표시, 3 처형(a의 소중한 사람 b를 faction 이 처형), 4 도장, 5 도장 지움, 6 지웠을 것(0.23의 연습, 안 봄), 7 친애 끊음(flag = 끊은 방향), 8 예고, 9 소원 기억(점수 = 그때까지 못 만난 반기 수), 10~12 인연첩 (G_CARD 아래 설명), 13 비우고 시작 (G_START), 14 인연첩으로 혐오 지움 (G_PEACE)
typedef struct { int node, when, a, aid, b, bid, kind, oneway, faction, mine, gen; double score, meet, fit, story; wchar_t why[20], who[17], na[17], nb[17];
  int flag; } Give;  // flag: 실제로 넣은 방향 1 a→b, 2 b→a, 넣을 때 둘 다 정예면 +4. 0 = 모름(0.22까지)
static Give book[MAX_GIVE];
static int nbook, book_seed = -1;
static void book_path(wchar_t *p) { keep_path(p, L"ledger_%u.txt"); }
static void load_book(void) {
  if (book_seed == now_seed) return;
  book_seed = now_seed; nbook = 0;
  wchar_t p[MAX_PATH + 100], w[400]; char line[1200]; int bad = 0; book_path(p);
  FILE *f = _wfopen(p, L"rb");
  if (!f) return;
  while (fgets(line, sizeof line, f)) {
    Give g; int at = 0; wchar_t *t[6], *q;
    if (line[0] < '0' || line[0] > '9') continue;  // 설명 줄
    memset(&g, 0, sizeof g);
    if (nbook >= MAX_GIVE || sscanf(line, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%lf,%lf,%lf,%lf,%n", &g.node, &g.when, &g.a, &g.aid, &g.b, &g.bid, &g.kind, &g.oneway,
                                    &g.faction, &g.mine, &g.score, &g.meet, &g.fit, &g.story, &at) != 14 || !at ||
        g.a < 0 || g.a >= MAX_PEOPLE || g.b < 0 || g.b >= MAX_PEOPLE || !MultiByteToWideChar(CP_UTF8, 0, line + at, -1, w, 400)) { bad++; continue; }
    w[wcscspn(w, L"\r\n")] = 0; q = w; int k = 0;
    for (; k < 6 && q; k++) { t[k] = q; q = wcschr(q, L','); if (q) *q++ = 0; }
    if (k < 4) { bad++; continue; }
    copy_text(g.why, 20, t[0]); copy_text(g.who, 17, t[1]); copy_text(g.na, 17, t[2]); copy_text(g.nb, 17, t[3]);
    g.gen = k > 4 ? _wtoi(t[4]) : 1; if (g.gen < 1 || g.gen > 9) g.gen = 1;  // 0.16 줄에는 차수가 없음
    g.flag = k > 5 ? _wtoi(t[5]) & 7 : 0;
    book[nbook++] = g;
  }
  fclose(f);
  if (bad) note("장부에서 못 읽은 줄 %d개", bad);
}
static int write_book(const Give *g) {
  wchar_t p[MAX_PATH + 100], w[200]; char u[600]; book_path(p);
  FILE *f = _wfopen(p, L"ab");
  if (!f) return 0;
  fseek(f, 0, SEEK_END);
  if (!ftell(f)) fputs("\xEF\xBB\xBF; 친애 혐오 모드가 게임에 넣은 관계. 고치지 마세요 (고치면 지난 기록이 안 보일 수 있음)\r\n; 기록번호,순(년*36+월*3+순),순번1,번호1,순번2,번호2,0친애1혐오2반기처리3처형4도장5도장지움6삭제연습7끊음8예고9못만난반기10인연첩받음11인연첩후보12인연첩씀14인연첩으로혐오지움,일방,세력,우리,점수,만남,궁합,사연,이유,군주,이름1,이름2,차수,방향\r\n", f);
  _snwprintf(w, 199, L"%ls,%ls,%ls,%ls,%d,%d", g->why, g->who, g->na, g->nb, g->gen, g->flag); w[199] = 0; utf8(w, u, sizeof u);
  fprintf(f, "\r\n%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%g,%g,%g,%g,%s\r\n", g->node, g->when, g->a, g->aid, g->b, g->bid, g->kind, g->oneway, g->faction, g->mine,
          g->score, g->meet, g->fit, g->story, u);
  int ok = !ferror(f);
  if (fclose(f)) ok = 0;
  return ok;
}
static int listed(const uint16_t *l, int id) { for (int i = 0; i < 8; i++) if (id && l[i] == id) return 1; return 0; }
static int here(const Give *g) {  // 이 줄로 넣은 방향 가운데 지금 게임에 있는 것 (1 a→b, 2 b→a)
  const Person *a = &people[g->a], *b = &people[g->b]; int d = g->flag & 3 ? g->flag & 3 : g->oneway ? 1 : 3;
  return (d & 1 && listed(g->kind == 1 ? a->hate : a->like, g->bid)) | (d & 2 && listed(g->kind == 1 ? b->hate : b->like, g->aid)) << 1;
}
// 삭제에 관한 줄(kind 4 이상). 반기마다 마지막 처리 표시(kind 2) 앞에 붙은 것만 본다: 되돌아가 다시 한 반기의 옛 줄이 섞이지 않게
#define MAX_ACT 8000
static short act[MAX_ACT]; static int nact;  // 지금 갈래의 것만, 오래된 것부터
static void read_acts(int upto) {  // 반기 번호가 upto 보다 앞인 것만
  static int mark[1000]; int n = 0, last = upto; nact = 0;
  for (int k = nbook - 1; k >= 0 && n < 1000; k--)
    if (book[k].kind == 2 && on_chain(book[k].node) && book[k].when / span < last) { last = book[k].when / span; mark[n++] = k; }
  while (n--) {
    int from = mark[n]; while (from > 0 && book[from - 1].kind != 2 && book[from - 1].node == book[mark[n]].node) from--;
    for (int k = from; k < mark[n] && nact < MAX_ACT; k++) if (book[k].kind >= 4 && book[k].kind <= 9 && book[k].kind != 6) act[nact++] = (short)k;
  }
}
#define FAR_WHY L"오래 못 만남"  // 소원에 관한 줄(7, 8, 9)은 이유가 이 말로 시작
static int is_far(const Give *e) { return !wcsncmp(e->why, FAR_WHY, wcslen(FAR_WHY)); }
#define G_PEACE 14  // 방향 칸 = 지운 방향(1 a→b, 2 b→a), 0 = 꽝. 점수 = 원래 있던 혐오면 0, 모드가 만든 혐오면 1
static short peace_row[1000]; static int npeace_row;  // 지금 갈래에서 인연첩으로 혐오를 지운 줄 (read_book 이 채움)
static int peaceful(const Give *g) {  // 이 혐오 줄 뒤에 인연첩으로 지웠나
  for (int i = 0; i < npeace_row; i++) { const Give *e = &book[peace_row[i]]; if (g->when <= e->when && ((g->a == e->a && g->b == e->b) || (g->a == e->b && g->b == e->a))) return 1; }
  return 0;
}
static int same_give(const Give *g, const Give *e) { return g->a == e->a && g->b == e->b && g->oneway == e->oneway && g->when <= e->when; }
static int in_force(const Give *g) {  // 지금 세이브에 실제로 있는가. 죽은 사람이 낀 것은 지난 일로 남긴다
  const Person *a = &people[g->a], *b = &people[g->b];
  if (!on_chain(g->node) || a->id != g->aid || b->id != g->bid) return 0;
  if (a->status == 9 || b->status == 9) {  // 죽기 전에 끊긴 것은 빼기
    int d = g->flag & 3; if (g->kind == 1 && peaceful(g)) return 0;
    for (int i = 0; d && !g->kind && i < nact; i++) if (book[act[i]].kind == 7 && same_give(g, &book[act[i]])) d &= ~book[act[i]].flag;
    return d || !(g->flag & 3);
  }
  if (g->flag & 3) return here(g) != 0;
  return listed(g->kind ? a->hate : a->like, g->bid) && (g->oneway || listed(g->kind ? b->hate : b->like, g->aid));
}
static short past[MAX_GIVE]; static int npast;  // 지금 갈래의 장부 줄들
static void add_past(int i) {  // 저장 안 하고 되돌아가 다시 넣었거나 없던 방향을 채운 같은 쌍은 나중 줄만
  for (int k = 0; k < npast; k++) {
    const Give *g = &book[past[k]];
    if (g->kind == book[i].kind && ((g->a == book[i].a && g->b == book[i].b) || ((!g->oneway || !book[i].oneway) && g->a == book[i].b && g->b == book[i].a))) {
      memmove(past + k, past + k + 1, (size_t)(npast - k - 1) * sizeof *past); npast--; k--;  // 한쪽 줄 둘(갑→을, 을→갑)이 있을 수 있어 끝까지 봄
    }
  }
  past[npast++] = (short)i;
}
static void read_book(void) {
  load_book(); npast = npeace_row = 0; read_acts(now_when / span + 1);
  for (int i = 0; i < nbook && npeace_row < 1000; i++) if (book[i].kind == G_PEACE && book[i].flag & 3 && on_chain(book[i].node)) peace_row[npeace_row++] = (short)i;
  for (int i = 0; i < nbook; i++) if (book[i].kind <= 1 && in_force(&book[i])) add_past(i);
}
// 장부를 보고 무장마다 모드가 만든 칸과 차수를 적는다. read_game 과 read_book 뒤에 부른다
static int wiped;         // 비우고 시작한 판인가 (quick 이 맞춤)
static int quick(void);   // 빨리 쌓는 판인가
static int like_room(void) { return wiped ? empty_like : cfg.mod_like; }  // 이 판에서 모드가 한 사람에게 만드는 친애의 수
static void mark_people(void) {
  for (int i = 0; i < MAX_PEOPLE; i++) { memset(people[i].like_gen, 0, 8); people[i].made_like = people[i].made_hate = 0; }
  for (int k = 0; k < npast; k++) {
    const Give *g = &book[past[k]];
    int dead = people[g->a].status == 9 || people[g->b].status == 9, d = g->flag & 3 ? (dead ? g->flag & 3 : here(g)) : g->oneway ? 1 : 3;  // 원래 있던 방향은 모드 칸으로 안 셈
    for (int turn = 0; turn < 2; turn++) {
      if (!(d >> turn & 1)) continue;
      Person *p = &people[turn ? g->b : g->a]; const Person *q = &people[turn ? g->a : g->b];
      if (g->kind) { p->made_hate++; continue; }
      if (q->status != 9) p->made_like++;
      for (int i = 0; i < 8; i++) if (p->like[i] == q->id) p->like_gen[i] = (uint8_t)g->gen;
    }
  }
  quick();
}

static int my_pair(int a, int b) { return player >= 0 && (people[a].faction == player || people[b].faction == player); }  // 우리 사람이 끼었나: 자리가 어느 세력 몫이든 우리 창에 보여줌
static void find_rulers(void) {
  for (int f = 0; f < MAX_FACTION; f++) ruler[f] = -1;
  for (int i = 0; i < MAX_PEOPLE; i++) { const Person *p = &people[i]; if (p->id && p->status == 1 && p->faction >= 0 && ruler[p->faction] < 0) ruler[p->faction] = i; }
}
// ---- 처형: 턴 사이에 죽은 사람 가운데 적이 죽인 사람을 찾아, 그를 아끼던 사람마다 장부에 한 줄 ----
// 근거 1: 앞 턴에 다른 세력의 포로였고 아직 수명이 안 됨. 근거 2: 처형하면 게임이 관계자에게 거는 사관금지(+162 군주, +164 남은 달 36·24·12)
// 근거 2는 잡히자마자 처형된 사람도 알려 준다. 하야·이적·추방도 사관금지를 걸기 때문에 그 사이 소속이 그대로인 관계자의 것만 믿는다
static void find_slain(const Snap *was, const Snap *is, int next) {
  int ready_ = 0;
  for (int i = 1; i < MAN; i++) {
    const Seen *o = &was->man[i]; const Person *x = &people[i];
    if (is->man[i].status != 9 || o->status < 1 || o->status > 6 || !x->id) continue;
    if (!ready_) { find_rulers(); ready_ = 1; }
    int jail = o->status == 6 && o->city && o->city < MAX_BASE ? was->owner[o->city] : 255, vote[MAX_FACTION] = {0}, n = 0, banned = 0, by = 0;
    static short dear[MAN]; wchar_t w[17]; char u[100], v[100], hint[200] = ""; size_t len = 0;
    if (jail == o->faction || jail >= MAX_FACTION) jail = 255;
    for (int j = 1; j < MAN; j++) {
      const Person *p = &people[j];
      if (!p->id || p->status < 1 || p->status > 6 || !(person_dear(p, x) || (next && !listed(p->hate, x->id) && listed(old_like[j], x->id)))) continue;
      dear[n++] = (short)j;
      int ban = raw[j * REC + 0x162] | raw[j * REC + 0x163] << 8, month_ = raw[j * REC + 0x164];
      if (ban && month_ && len < 150) { name_of(j, w); utf8(w, u, sizeof u); len += (size_t)snprintf(hint + len, sizeof hint - len, " %s %d번 %d달", u, ban, month_); }
      int fresh = month_ == 36 || month_ == 35 || month_ == 24 || month_ == 23 || month_ == 12 || month_ == 11;
      if (!fresh || p->status > 4 || was->man[j].status < 1 || was->man[j].status > 4 || was->man[j].faction != is->man[j].faction) continue;
      for (int f = 1; f < MAX_FACTION; f++) if (ruler[f] >= 0 && people[ruler[f]].id == ban && f != p->faction) { vote[f]++; banned++; }
    }
    for (int f = 1; f < MAX_FACTION; f++) if (vote[f] > vote[by]) by = f;
    int death = raw[i * REC + 0xAE] | raw[i * REC + 0xAF] << 8;
    if (!by && jail != 255 && year < death) by = jail;
    name_of(i, w); utf8(w, u, sizeof u);
    if (!by) { if (jail != 255) note("포로 사망: %s (졸년 %d, 가둔 세력 %d, 관계자 %d명) 수명으로 봄%s", u, death, jail, n, hint); continue; }
    ruler_name(by, w); utf8(w, v, sizeof v);
    int put = 0;
    for (int k = 0; k < n; k++) {
      const Person *p = &people[dear[k]];
      if (p->faction == by || nbook >= MAX_GIVE) continue;  // 처형한 세력 사람은 빼기 (원작의 사관금지도 그럼)
      Give g = { .node = tip, .when = now_when, .a = dear[k], .aid = p->id, .b = i, .bid = x->id, .kind = 3, .faction = by, .mine = p->faction == player, .gen = 1, .why = L"처형" };
      ruler_name(by, g.who); name_of(dear[k], g.na); name_of(i, g.nb);
      if (write_book(&g)) { book[nbook++] = g; put++; }
    }
    note("처형 알아냄: %s 를 %s 세력이 (앞 턴 신분 %d, 가둔 세력 %d, 졸년 %d). 관계자 %d명, 믿을 만한 사관금지 %d명, 적은 줄 %d%s", u, v, o->status, jail, death, n, banned, put, hint);
  }
}

// ---- 친애·혐오 넣고 빼기 (게임 값을 바꾸는 poke, put_cells 가 여기에. 나머지 하나는 blank) ----
static int can_be(const Person *p, int kind) { return p->id && ((p->status >= 1 && p->status <= 4) || (kind && p->status == 6)); }  // 혐오는 포로도
static int room(int from, int to, int kind, int extra) {  // 적을 칸 번호. 이미 있으면 -2, 못 적으면 -1. 칸은 앞에서부터 빈틈없이 차 있어야 한다
  const Person *p = &people[from], *q = &people[to]; const uint16_t *l = kind ? p->hate : p->like; int n = 0;
  int roam = !kind && p->status == ROAMING && q->status == ROAMING;
  if ((!roam && (!can_be(p, kind) || !can_be(q, kind))) || !p->id || !q->id || p->id == q->id) return -1;
  if (listed(l, q->id)) return -2;
  if (listed(kind ? p->like : p->hate, q->id) || listed(kind ? q->like : q->hate, p->id)) return -1;  // 친애와 혐오는 겹치지 않음
  while (n < 8 && l[n]) n++;
  for (int i = n; i < 8; i++) if (l[i]) return -1;
  return n < cfg.slots && (kind ? p->made_hate < cfg.mod_hate + extra : p->made_like < like_room() + extra) ? n : -1;
}
static int can_give(const Pick *p) {
  int x = room(p->a, p->b, p->kind, p->extra), y = p->oneway ? -2 : room(p->b, p->a, p->kind, p->extra);
  return x != -1 && y != -1 && (x >= 0 || y >= 0);
}
static int poke(int slot, int kind, int k, uint16_t want, uint16_t v) {  // 무장 slot 의 k번 칸이 want 일 때만 v 로 바꾸고 되읽는다
  uintptr_t at = rq(rq(base + RVA_ROOT) + OFF_PEOPLE) + (uintptr_t)slot * REC, cell = at + (kind ? 0xD0 : 0xC0) + 2 * k; uint16_t id = 0, now = 0; SIZE_T done = 0;
  if (!rd(at + 0x10, &id, 2) || id != people[slot].id || !rd(cell, &now, 2) || now != want) return 0;
  if (!WriteProcessMemory(GetCurrentProcess(), (LPVOID)cell, &v, 2, &done) || done != 2) return 0;
  if (!rd(cell, &now, 2) || now != v) return 0;
  (kind ? people[slot].hate : people[slot].like)[k] = v;
  return 1;
}
static int put_cells(int slot, int kind, const uint16_t *was, const uint16_t *to) {  // 무장 slot 의 친애(0)나 혐오(1) 여덟 칸이 was 와 똑같을 때만 to 로. 쓴 뒤 되읽어 다르면 되돌린다
  uintptr_t at = rq(rq(base + RVA_ROOT) + OFF_PEOPLE) + (uintptr_t)slot * REC, cell = at + (kind ? 0xD0 : 0xC0); uint16_t who = 0, now[8]; SIZE_T done = 0;
  if (!rd(at + 0x10, &who, 2) || who != people[slot].id || !rd(cell, now, 16) || memcmp(now, was, 16)) return 0;
  if (WriteProcessMemory(GetCurrentProcess(), (LPVOID)cell, to, 16, &done) && done == 16 && rd(cell, now, 16) && !memcmp(now, to, 16)) { memcpy(kind ? people[slot].hate : people[slot].like, to, 16); return 1; }
  note("%s 지우기: 쓴 값이 달라 되돌림 %d", kind ? "혐오" : "친애", WriteProcessMemory(GetCurrentProcess(), (LPVOID)cell, was, 16, &done) && done == 16);
  return 0;
}
// 무장 slot 의 친애나 혐오에서 id 를 빼고 뒤를 앞으로 당긴다. 게임 칸이 우리가 읽은 것과 똑같을 때만. really = 0 이면 될지만 본다
static int drop(int slot, int kind, uint16_t id, int really) {
  uintptr_t at = rq(rq(base + RVA_ROOT) + OFF_PEOPLE) + (uintptr_t)slot * REC; uint16_t who = 0, was[8], now[8], to[8] = {0}; int n = 0, hit = 0;
  memcpy(was, kind ? people[slot].hate : people[slot].like, 16);
  if (!id || !rd(at + 0x10, &who, 2) || who != people[slot].id || !rd(at + (kind ? 0xD0 : 0xC0), now, 16) || memcmp(now, was, 16)) return 0;
  for (int i = 0; i < 8; i++) { if (now[i] && i && !now[i - 1]) return 0; if (now[i] == id) hit++; else if (now[i]) to[n++] = now[i]; }
  return hit == 1 && (!really || put_cells(slot, kind, was, to));
}
static void name_text(const wchar_t *w, char *u) { utf8(w, u, 100); }
// 뽑힌 쌍 i 를 장부와 게임에 적는다. 장부가 먼저: 게임에 못 넣은 줄은 어차피 안 보인다
#define TEST_WHY L"시험"
#define FAKE_WHY L"시험 배신"  // 한쪽이 배신한 것으로 치고 지워 볼 시험 친애
static int is_test(const Give *g) { return !wcsncmp(g->why, TEST_WHY, 2); }
#define CARD_WHY L"인연첩"
static int is_card(const Give *g) { return !wcscmp(g->why, CARD_WHY); }  // 인연첩으로 맺은 것은 모드가 지우지 않는다
static int put_link(const Pick *p, int owner, const wchar_t *why) {
  if (!tip || nbook >= MAX_GIVE || !can_give(p)) { note("넣기: 조건이 안 맞아 안 넣음 (순번 %d, %d, 기록 %d, 장부 %d)", p->a, p->b, tip, nbook); return 0; }
  int x = room(p->a, p->b, p->kind, p->extra), y = p->oneway ? -2 : room(p->b, p->a, p->kind, p->extra);
  uint16_t ia = people[p->a].id, ib = people[p->b].id;
  Give g = { tip, now_when, p->a, ia, p->b, ib, p->kind, p->oneway, owner, owner == player || my_pair(p->a, p->b), p->gen < 1 ? 1 : p->gen, p->score, p->meet, p->fit, p->story, L"", L"", L"", L"", 0 };
  int kept = 0;  // 없던 방향만 채울 때, 원래 있던 방향도 모드가 넣은 것이면 함께 적어 둔다 (새 줄이 옛 줄을 대신함)
  for (int k = 0; k < npast; k++) {
    const Give *o = &book[past[k]]; int d = o->kind == p->kind ? here(o) : 0;
    if (o->a == p->a && o->b == p->b) kept |= d;
    if (o->a == p->b && o->b == p->a) kept |= d >> 1 | (d & 1) << 1;
  }
  g.flag = (p->oneway ? 0 : kept) | (x >= 0) | (y >= 0) << 1 | (wcsncmp(why, TEST_WHY, 2) && person_elite(&people[p->a]) && person_elite(&people[p->b])) << 2;
  copy_text(g.why, 20, why); ruler_name(owner, g.who); name_of(p->a, g.na); name_of(p->b, g.nb);
  char ua[100], ub[100]; name_text(g.na, ua); name_text(g.nb, ub);
  if (!write_book(&g)) { note("넣기: 장부를 못 적어 안 넣음"); return 0; }
  book[nbook++] = g;
  int ok = x < 0 || poke(p->a, p->kind, x, 0, ib);
  if (ok && y >= 0 && !poke(p->b, p->kind, y, 0, ia)) { ok = 0; if (x >= 0) note("넣기: 한쪽만 들어가 되돌림 %d", poke(p->a, p->kind, x, ib, 0)); }
  note("%s 넣기 %s: %s(순번 %d, 칸 %d) %s %s(순번 %d, 칸 %d), 기록 %d번", p->kind ? "혐오" : "친애", ok ? "됨" : "실패", ua, p->a, x + 1, p->oneway ? "->" : "<->", ub, p->b, y < 0 ? 0 : y + 1, tip);
  if (!ok) return 0;
  add_past(nbook - 1);
  mark_people();
  return 1;
}
static int put_pair(int i, int owner) { return put_link(&res.pick[i], owner, pick_why(&res.pick[i])) ? given[i] = 1 : 0; }

// 뽑힌 쌍 전체를 글 파일에도 남긴다 (밸런스를 나중에 볼 때 씀)
static void save_pairs(void) {
  FILE *f = open_out(L"t58_pairs.txt");
  if (!f) return;
  char u[400]; wchar_t w[CELL], who[17];
  fprintf(f, "\r\n== %d년 %d월 %d일, 새로 뽑음 ==\r\n", year, month, day);
  for (int k = 0; k < res.nfaction; k++) {
    const Faction *fc = &res.faction[k];
    ruler_name(fc->id, who); utf8(who, u, sizeof u);
    fprintf(f, "[%s%s] %d명, 정원 친애 %d 혐오 %d, 결과 %d, 속도 %.2f·%.2f\r\n", u, fc->id == player ? " (우리)" : "", fc->members, fc->like_quota, fc->hate_quota, fc->npick, fc->pace[0], fc->pace[1]);
    for (int i = 0; i < fc->npick; i++) {
      const Pick *p = &res.pick[fc->first + i];
      pair_text(p, w); utf8(w, u, sizeof u);
      fprintf(f, "  %s  (만남 %g, %s %g, %s %g)\r\n", u, p->meet, p->kind ? "불화" : "궁합", p->fit, p->kind ? "원한" : "사연", p->story);
    }
  }
  fclose(f);
}

// 이름 위치와 세력 연결이 맞는지 확인할 기록
static void check_log(void) {
  int named = 0, member = 0, lost = 0, rulers = 0, twice = 0;
  for (int f = 0; f < MAX_FACTION; f++) ruler[f] = -1;
  for (int i = 0; i < MAX_PEOPLE; i++) {
    const Person *p = &people[i];
    if (!p->id) continue;
    named++;
    if (p->status >= 1 && p->status <= 4) { member++; if (p->faction < 0) lost++; }
    if (p->status == 1 && p->faction >= 0) { if (ruler[p->faction] >= 0) twice++; else { ruler[p->faction] = i; rulers++; } }
  }
  note("날짜 %d.%d.%d, 내 세력 %d, 무장 %d, 소속 %d (세력 못 찾음 %d), 군주 %d (겹침 %d)", year, month, day, player, named, member, lost, rulers, twice);
  static int told = -1; if (told == now_when * 100 + player) return;  // 다시 뽑기를 여러 번 해도 한 턴에 한 번만 적음
  told = now_when * 100 + player;
  if (player >= 0 && ruler[player] >= 0) {
    wchar_t a[17], b[9] = {0}; char ua[100], ub[100];
    name_of(ruler[player], a); memcpy(b, raw + ruler[player] * REC + 0x34, 16);
    utf8(a, ua, sizeof ua); utf8(b, ub, sizeof ub);
    note("내 군주: 순번 %d, 성+명 '%s', +34 '%s'", ruler[player], ua, ub);
    const Person *r = &people[ruler[player]];
    note("내 군주 통%d 무%d 지%d 정%d 매%d (게임 화면과 같아야 함)", r->ldr, r->war, r->intl, r->pol, r->chm);
    for (int i = 0; i < MAX_PEOPLE; i++)
      if (people[i].id && people[i].status == 2 && people[i].faction == player) {
        name_of(i, a); utf8(a, ua, sizeof ua); note("우리 도독: %s", ua);
      }
  } else note("내 군주를 못 찾음");
}

static int find_people(const wchar_t *name, int *out, int max) {
  int n = 0; wchar_t w[17];
  for (int i = 0; i < MAX_PEOPLE && n < max; i++) if (people[i].id) { name_of(i, w); if (!wcscmp(w, name)) out[n++] = i; }
  return n;
}
static void apply_block(int kind) {
  static wchar_t buf[1024];
  int pair[MAX_BLOCK][2], n = 0;
  wcscpy(buf, block_names[kind]);
  for (wchar_t *p = buf, *next; p && *p; p = next) {
    next = wcschr(p, L','); if (next) *next++ = 0;
    wchar_t *dash = wcschr(p, L'-');
    if (!dash) continue;
    *dash = 0;
    int a[4], b[4], na = find_people(p, a, 4), nb = find_people(dash + 1, b, 4);  // 동명이인은 모두
    if (!na || !nb) { char u[100], v[100]; utf8(p, u, sizeof u); utf8(dash + 1, v, sizeof v); note("쌍 막기: 이름을 못 찾음 '%s-%s'", u, v); }
    for (int i = 0; i < na; i++) for (int j = 0; j < nb && n < MAX_BLOCK; j++) { pair[n][0] = a[i]; pair[n][1] = b[j]; n++; }
  }
  rules_set_block(kind, (const int (*)[2])pair, n);
  if (n) note("%s 막기 %d쌍", kind ? "혐오" : "친애", n);
}

// ---- 떨어진 쌍과 새 친애가 없던 세력 (지난 반기들의 기억) ----
// missed_시드.bin: 반기마다 한 덩어리 { 표시, 기록 번호, 순, 개수 } + 순번 두 개씩. 지금 갈래의 지난 반기 것만 쓴다
#define MISS_MAGIC 0x3153494D  // 'MIS1'
#define MAX_MISS 20000
static uint16_t missed[MAX_MISS][2];
static void missed_path(wchar_t *p) { keep_path(p, L"missed_%u.bin"); }
static void save_missed(void) {
  int n = rules_missed(&res, missed, MAX_MISS), h[4] = { MISS_MAGIC, tip, now_when, n };
  wchar_t p[MAX_PATH + 100]; missed_path(p);
  FILE *f = _wfopen(p, L"ab");
  int ok = f && fwrite(h, sizeof h, 1, f) == 1 && (int)fwrite(missed, 4, n, f) == n;
  if (f && fclose(f)) ok = 0;
  note("떨어진 쌍 %d개 기억 %s", n, ok ? "" : "실패");
}
static int card_spent(const Give *g);
static void cut_mark(const Give *g) { int bit = is_far(g) ? B_FADED : B_CUT; facts.bond[g->a][g->b] |= bit; facts.bond[g->b][g->a] |= bit; }  // 소원으로 끊긴 쌍은 그 반기만 지나면 다시 맺을 수 있음
static void note_left(void) {  // 스스로 적에게 옮긴 사람을 실제로 알아냈는지 로그에 남긴다. 턴마다 한 번
  static int said = -1; int n = 0;
  if (said == now_when) return;
  for (int b = 1; b < MAN && n < 8; b++) {
    int k = 0, one = 0; wchar_t w[17]; char u[100], v[100], x[100];
    for (int a = 1; a < MAN; a++) if (facts.bond[a][b] & B_LEFT) { k++; one = a; }
    if (!k) continue;
    said = now_when; n++; name_of(b, w); utf8(w, u, sizeof u); name_of(one, w); utf8(w, v, sizeof v); ruler_name(people[b].faction, w); utf8(w, x, sizeof x);
    note("배신 알아냄: %s 가 %s 세력으로 (%d순 전). 남은 동료 %d명, 예: %s", u, x, now_when - facts.left_at[b], k, v);
  }
}
static void read_memory(void) {  // read_facts, read_book 뒤
  note_left();
  static struct { long at; int when, n; } b[400]; int nb = 0, h[4], half = now_when / span;
  memset(facts.miss, 0, sizeof facts.miss); memset(facts.dry, 0, sizeof facts.dry); memset(facts.slain, 0, sizeof facts.slain);
  for (int k = 0; k < nbook; k++) {
    const Give *g = &book[k];
    if (g->kind == 3 && g->a < MAN && g->faction > 0 && g->faction < MAX_FACTION && g->when > now_when - span && g->when <= now_when && on_chain(g->node)) facts.slain[g->a] |= 1ull << g->faction;
  }
  for (int i = 0; i < nact; i++) { const Give *g = &book[act[i]]; if (g->kind == 7 && g->a < MAN && g->b < MAN && (!is_far(g) || g->when / span == half)) cut_mark(g); }
  for (int i = 0; i < npeace_row; i++) { const Give *g = &book[peace_row[i]]; if (g->a < MAN && g->b < MAN && card_spent(g)) { facts.bond[g->a][g->b] |= B_PEACE; facts.bond[g->b][g->a] |= B_PEACE; } }
  wchar_t p[MAX_PATH + 100]; missed_path(p);
  FILE *f = _wfopen(p, L"rb");
  if (f) {
    while (fread(h, sizeof h, 1, f) == 1 && h[0] == MISS_MAGIC && h[3] >= 0 && h[3] <= MAX_MISS) {
      long at = ftell(f);
      if (on_chain(h[1]) && h[2] / span < half) {
        while (nb && b[nb - 1].when / span >= h[2] / span) nb--;  // 같은 반기를 다시 했으면 나중 것만
        if (nb == 400) { memmove(b, b + 1, sizeof b - sizeof *b); nb--; }
        b[nb].at = at; b[nb].when = h[2]; b[nb++].n = h[3];
      }
      if (fseek(f, at + 4L * h[3], SEEK_SET)) break;
    }
    int g = 0;
    for (int i = 0; i <= nb; i++) {
      for (; g < npast && (i == nb || book[past[g]].when <= b[i].when); g++) {  // 맺어졌던 쌍은 처음부터
        const Give *v = &book[past[g]];
        if (!v->kind && v->a < MAN && v->b < MAN) facts.miss[v->a][v->b] = facts.miss[v->b][v->a] = 0;
      }
      if (i == nb || fseek(f, b[i].at, SEEK_SET) || (int)fread(missed, 4, b[i].n, f) != b[i].n) continue;
      for (int k = 0; k < b[i].n; k++) {
        int x = missed[k][0], y = missed[k][1];
        if (x < MAN && y < MAN && facts.miss[x][y] < 9) facts.miss[x][y] = ++facts.miss[y][x];
      }
    }
    fclose(f);
  }
  // 세력마다: 자동으로 처리한 반기를 최근 것부터 되짚어 새 친애가 없던 수
  static char stop[MAX_FACTION]; memset(stop, 0, sizeof stop); int last = half;
  for (int k = nbook - 1; k >= 0; k--) {
    const Give *m = &book[k];
    if (m->kind != 2 || !on_chain(m->node) || m->when / span >= last) continue;
    last = m->when / span;
    char got[MAX_FACTION] = {0}, alive[MAX_FACTION] = {0};
    for (int i = 0; i < npast; i++) { const Give *g = &book[past[i]]; if (!g->kind && g->when / span == last && g->faction > 0 && g->faction < MAX_FACTION) got[g->faction] = 1; }
    const Snap *s = hist_at(m->when);
    for (int i = 1; s && i < MAN; i++) if (s->man[i].faction < MAX_FACTION) alive[s->man[i].faction] = 1;
    for (int x = 1; x < MAX_FACTION; x++) if (!alive[x] || got[x]) stop[x] = 1; else if (!stop[x] && facts.dry[x] < 200) facts.dry[x]++;
  }
}

// ---- 비우고 시작: 새 게임 첫 턴에 원래 친애·혐오를 한 번 지운다 ----
// 장부에 남긴 줄(G_START)과 지금 게임의 칸을 함께 본다: 비우고도 저장하지 않은 세이브는 원래 친애가 그대로 있어 비운 판으로 안 침
#define G_START 13  // 점수·만남 = 지운 친애·혐오 칸, 궁합 = 지운 이민족 칸, 차수 = 시작 방식
static const Give *start_row(void) { for (int i = nbook - 1; i >= 0; i--) if (book[i].kind == G_START && on_chain(book[i].node)) return &book[i]; return NULL; }
static int tribe(int i) { return i >= OLD_MAN && i < 1301; }  // 이민족과 범용 도적의 순번
static int first_ones(int i, int kind) {  // 모드가 넣지 않은 칸 수 (read_book, mark_people 뒤)
  const Person *p = &people[i]; int n = 0;
  for (int k = 0; k < 8; k++) n += kind ? p->hate[k] != 0 : p->like[k] && !p->like_gen[k];
  return kind ? (n > p->made_hate ? n - p->made_hate : 0) : n;
}
static int emptied(void) {  // 비우고 시작한 판인가: 0 아님, 아니면 그때의 방식
  const Give *m = start_row(); int n = 0;
  if (!m) return 0;
  for (int i = 1; i < MAN; i++) if (person_related(&people[i])) n += first_ones(i, 0);
  return n > m->score / 2 + 50 ? 0 : m->gen;
}
static int quick(void) {
  wiped = emptied();
  return wiped && (start_mode == 2 || (!start_mode && wiped == 2));
}
static Config rules_now(void) {  // 이번에 쓸 규칙 값. 비우고 시작한 판은 4번 묶음의 값으로. 느려지는 것은 rules 의 slow_down
  Config c = cfg;
  if (quick()) {
    c.like_mine *= quick_like; c.like_ai *= quick_like; c.hate_mine *= quick_hate; c.hate_ai *= quick_hate; c.chained = 1;
    c.like_from = quick_from; c.like_end = quick_like > 0 ? quick_like_end / quick_like : 1; c.hate_end = quick_hate > 0 ? quick_hate_end / quick_hate : 1;
  }
  c.mod_like = like_room();
  return c;
}

static int cut_pairs(int only);
static int cuts_mine;  // 이번에 우리 세력 사람이 낀 끊김·예고·처형 원한 수
static int judging;    // 반기 처리 중: 새로 뽑기 전에 삭제부터
static void prepare(int reroll) {
  uint64_t h = 0;
  if (!read_game(&h)) { have = 0; return; }
  if (have && !reroll && h == stamp) return;  // 같은 자료면 앞 결과를 그대로 보여줌
  stamp = h; page = 0; memset(given, 0, sizeof given);
  check_log();
  read_facts();
  apply_block(0); apply_block(1);
  read_book(); if (judging) read_acts(now_when / span);  // 되돌아와 다시 하는 반기면 앞서 한 것은 없던 일
  mark_people(); read_memory();
  const Config use = rules_now(); if (wiped) note("비우고 시작한 판: 빨리 쌓기 %d, 친애 %.0f -> %.0f%%, 평균 %.1f명부터 느려짐, 혐오 %.0f -> %.0f%%, 한 사람 %d명까지", use.chained, use.like_ai * 100, use.like_ai * use.like_end * 100, use.like_from, use.hate_ai * 100, use.hate_ai * use.hate_end * 100, use.mod_like);
  if (judging) { rules_begin(people, MAX_PEOPLE, &world, &facts, &use); cuts_mine = cut_pairs(0); }
  LARGE_INTEGER t0, t1, freq; QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&t0);
  rules_run(people, MAX_PEOPLE, &world, &facts, &use, player, (uint64_t)t0.QuadPart ^ (GetTickCount64() << 32), &res);
  QueryPerformanceCounter(&t1);
  have = 1;
  int like = 0, war = 0, cand = 0, all = 0;
  for (int i = 0; i < res.npick; i++) if (!res.pick[i].kind) { like++; war += res.pick[i].war != 0; }
  for (int k = 0; k < res.nfaction; k++) { cand += res.faction[k].war_cand; all += res.faction[k].like_cand; }
  note("뽑기: 세력 %d, 쌍 %d, %d ms. 친애 %d쌍 중 전장 쪽 %d쌍 (16점 넘은 후보 %d쌍 중 전장 쪽 %d쌍)", res.nfaction, res.npick, (int)((t1.QuadPart - t0.QuadPart) * 1000 / freq.QuadPart), like, war, all, cand);
  { int roam = 0; for (int k = 0; k < res.nfaction; k++) if (!res.faction[k].id) roam += res.faction[k].npick;
    if (res.roam_men) note("재야: 쓸 만한 %d명, 통과한 후보 %d쌍, 뽑은 %d쌍", res.roam_men, res.roam_pairs, roam); }
  { int who = 0; for (int i = 1; i < MAN; i++) who += facts.slain[i] != 0; if (who) note("사건 우선: 이번 반기에 아끼는 사람을 처형당한 %d명은 그 세력과 친애 안 만듦", who); }
  save_pairs();
}

// ---- 창에 놓을 줄 만들기 ----
// 세력마다 이름 줄 아래에 두 쌍씩. 세 줄이 넘는 세력은 쪽을 따로 쓰고, 두 줄 이하인 세력끼리는 한 쪽에 모은다
#define HEAD_PAST 1000  // Row.head 가 이 이상이면 지난 발표의 세력 이름 줄 (book 번호)
enum { ROW_PICK = -1, ROW_NONE = -2, ROW_BOOK = -3, HEAD_OURS = -4, ROW_SAY = -5 };  // 뽑은 쌍, 빈 줄, 장부의 쌍, 우리 세력 이름 줄, 없다는 말
static void add_row(int head, int a, int b) {
  if (nrow >= MAX_ROWS) return;
  Row r = { (short)head, (short)a, (short)b }; rows[nrow++] = r;
}
static int half_of(const Give *g) { return g->when / span; }
static int seek_period(int from, int step) {  // from 에서 step 쪽으로 가장 가까운 발표의 반기, 없으면 -1
  int best = -1;
  for (int k = 0; k < npast + nbook; k++) {  // 넣은 쌍이 있거나, 새 인연이 없었어도 처리한 반기
    const Give *g = &book[k < npast ? past[k] : k - npast]; int h = half_of(g);
    if (k >= npast && (g->kind != 2 || !on_chain(g->node))) continue;
    if (step < 0 ? h < from && h > best : h > from && (best < 0 || h < best)) best = h;
  }
  return best;
}
static void block(int head, int kind, const short *it, int n, int alone) {  // 세력 하나. alone: 새 쪽에서 시작
  int need = 1 + (n + 1) / 2;
  if (nrow % ROWS) {
    if (alone || nrow % ROWS + 1 + need > ROWS) while (nrow % ROWS && nrow < MAX_ROWS) add_row(ROW_NONE, -1, -1);
    else add_row(ROW_NONE, -1, -1);  // 세력 사이 한 줄 (무늬 줄이 들어감)
  }
  for (int i = 0; i < n; i += 2) {
    if (!i || nrow % ROWS == 0) add_row(head, i > 0, -1);
    add_row(kind, it[i], i + 1 < n ? it[i + 1] : -1);
  }
}
static int shown_past(const Give *g) { return half_of(g) == period && g->mine != side; }
static int shown_act(const Give *g) { return shown_past(g) && (g->kind == 7 || (g->kind == 8 && !side)); }  // 끊김, 예고(우리 것만)
static int faction_items(int from, short *it) {  // past[from] 과 같은 세력의 쌍들
  int n = 0;
  for (int j = from; j < npast; j++) if (shown_past(&book[past[j]]) && book[past[j]].faction == book[past[from]].faction) it[n++] = past[j];
  return n;
}
static int pick_here(const Pick *p) { return my_pair(p->a, p->b) != side; }  // 미리보기의 쌍이 지금 보는 쪽 것인가. 진짜 발표처럼 우리 사람이 끼면 누구 몫이든 자세력
static int pick_items(const Faction *f, short *it, int n) {
  for (int i = f->first; i < f->first + f->npick; i++) if (pick_here(&res.pick[i])) it[n++] = (short)i;
  return n;
}
static void layout(void) {
  static short it[MAX_GIVE + 2]; int n = 0; nrow = 0;
  if (period < 0 && !side) {
    int ours = -1;
    for (int k = 0; have && k < res.nfaction; k++) { if (res.faction[k].id == player) ours = k; n = pick_items(&res.faction[k], it, n); }
    if (n && ours >= 0) block(ours, ROW_PICK, it, n, 1);
  } else if (period < 0) {
    for (int big = 1; big >= 0; big--) for (int k = 0, first = 1; have && k < res.nfaction; k++) {
      n = pick_items(&res.faction[k], it, 0);
      if (n && (n > 4) == big) { block(k, ROW_PICK, it, n, big || first); first = 0; }
    }
  } else if (!side) {  // 우리: 누구 몫이든 한 묶음, 끊김과 예고는 새 줄부터
    for (int k = 0; k < npast; k++) if (shown_past(&book[past[k]])) it[n++] = past[k];
    for (int i = 0, first = 1; i < nact; i++) if (shown_act(&book[act[i]])) { if (first && n % 2) it[n++] = -1; first = 0; it[n++] = act[i]; }
    if (n) block(HEAD_OURS, ROW_BOOK, it, n, 1);
  } else {
    int first;  // 작은 세력들은 큰 세력의 쪽에 끼지 않고 새 쪽부터
    for (int big = 1; big >= 0; big--) {
      first = 1; char done[MAX_FACTION] = {0};
      for (int k = 0; k < npast; k++) {
        const Give *g = &book[past[k]]; int f = g->faction > 0 && g->faction < MAX_FACTION ? g->faction : 0;
        if (!shown_past(g) || done[f]) continue;
        done[f] = 1; n = faction_items(k, it);
        if ((n > 4) == big) { block(HEAD_PAST + past[k], ROW_BOOK, it, n, big || first); first = 0; }
      }
    }
    n = 0; for (int i = 0; i < nact; i++) if (shown_act(&book[act[i]])) it[n++] = act[i];
    if (n) block(HEAD_PAST + it[0], ROW_BOOK, it, n, n > 4 || first);
  }
  if (!nrow) { if (period >= 0 && !side && seek_period(1 << 28, -1) >= 0) add_row(HEAD_OURS, 0, -1); while (nrow < 3) add_row(ROW_NONE, -1, -1); add_row(ROW_SAY, 0, -1); }
  pages = (nrow + ROWS - 1) / ROWS;
  if (page >= pages) page = 0;
}
static void past_text(int i, int k) {
  const Give *g = &book[i];
  int d = g->flag & 3, turn = 0, one = g->oneway;
  if (g->kind >= 7) { one = d != 3; turn = d == 2; }
  else if (d == 3 && here(g) && here(g) != 3) { one = 1; turn = here(g) == 2; }  // 한쪽만 끊기고 남은 것
  show_pair(k, g->kind == 7 ? L"^00[끊김] " : g->kind == 8 ? L"^00[예고] " : L"", g->kind == 1, g->when, side ? g->faction : player, turn ? g->b : g->a, turn ? g->nb : g->na, turn ? g->a : g->b, turn ? g->na : g->nb, one, g->why, g->kind >= 7 ? -1 : g->score);
}
static void month_name(int half, wchar_t *out) {  // out 은 30칸
  if (fast) _snwprintf(out, 29, L"%d년 %d월", half / 4, half % 4 * 3 + 1); else _snwprintf(out, 29, L"%d년 %d월", half / 2, half & 1 ? 7 : 1);
}
static int men_at(int when, int f) {  // 그 발표 때 세력의 사람 수. 기록이 없으면(5년보다 옛날) 0
  const Snap *s = hist_at(when); int n = 0;
  for (int i = 1; s && f > 0 && i < MAN; i++) n += s->man[i].faction == f && s->man[i].status >= 1 && s->man[i].status <= 4;
  return n;
}
static void head_text(wchar_t *out, const Row *w) {  // 세력 이름 줄
  wchar_t who[17], num[16] = L""; int f, men;
  if (w->head >= HEAD_PAST && book[w->head - HEAD_PAST].kind == 7) { wcscpy(out, L"[ 끊어진 친애 ]"); return; }
  if (w->head >= HEAD_PAST) { const Give *g = &book[w->head - HEAD_PAST]; copy_text(who, 17, g->who); f = g->faction; men = men_at(g->when, f); }
  else if (w->head == HEAD_OURS) {
    int when = now_when / span == period ? now_when : period * span; f = player; ruler_name(f, who);  // 그 발표에 적어 둔 이름이 있으면 그것으로
    for (int k = 0; k < npast; k++) { const Give *g = &book[past[k]]; if (half_of(g) == period && g->faction == f) { copy_text(who, 17, g->who); when = g->when; break; } }
    men = men_at(when, f);
  } else { f = res.faction[w->head].id; ruler_name(f, who); men = res.faction[w->head].members; }
  if (men) _snwprintf(num, 15, L"  총 %d명", men);
  _snwprintf(out, CELL - 1, L"[ %ls%ls ]%ls", who, f ? L" 세력" : L"", num);
}
static void say_text(wchar_t *out) {  // 보여줄 줄이 없을 때
  wchar_t when[30] = {0};
  if (period < 0) wcscpy(out, have ? L"새로 생길 인연이 없습니다" : L"게임 자료를 아직 읽지 못했습니다");
  else if (seek_period(1 << 28, -1) < 0) { month_name(now_when / span + 1, when); _snwprintf(out, CELL - 1, L"첫 발표는 %ls입니다", when); }
  else wcscpy(out, side ? L"이번 발표에는 다른 세력의 새 인연이 없습니다" : L"이번 발표에는 우리 세력의 새 인연이 없습니다");
}

// ---- 1월과 7월 첫 달에 한 번, 모든 세력의 새 친애·혐오를 넣는다 ----
// 처리했다는 줄(kind 2)이 이 갈래에 있어도, 그때 넣은 쌍이 지금 세이브에 절반도 없으면 저장 전으로 되돌아간 것이므로 다시 한다
static int made_now, auto_from;  // 방금 자동으로 만듦: 소식을 띄울 차례 / 이번 반기에 적은 장부의 첫 줄
static int half_done(int half) {
  for (int k = nbook - 1; k >= 0; k--) {
    const Give *m = &book[k];
    if (m->kind != 2 || half_of(m) != half || !on_chain(m->node)) continue;
    if (!m->b) {  // 새 인연이 없던 반기: 그때 끊은 친애가 모두 되살아나 있으면 저장 전으로 되돌아간 것
      int cuts = 0, back = 0;
      for (int i = k; i > 0 && book[i - 1].kind != 2 && book[i - 1].node == m->node; i--) if (book[i - 1].kind == 7) { cuts++; back += here(&book[i - 1]) != 0; }
      return !cuts || back < cuts;
    }
    int all = 0, now = 0;  // 다른 갈래에서 만든 같은 쌍이 우연히 한둘 있을 수 있어 절반을 기준으로 봄
    for (int i = k + 1; i < nbook && all < m->b && book[i].node == m->node && book[i].kind < 2; i++) {
      const Give *g = &book[i];
      all++; now += people[g->a].id == g->aid && people[g->b].id == g->bid && here(g);
    }
    if (now && now * 2 >= all) return 1;
  }
  return 0;
}
// ---- 친애 삭제: 모드가 넣은 방향만. 반기마다 새로 뽑기 전에 한 번 ----
static double chance(void) {
  static uint64_t s; if (!s) { LARGE_INTEGER t; QueryPerformanceCounter(&t); s = ((uint64_t)t.QuadPart ^ GetTickCount64() << 32) | 1; }
  s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (double)(s >> 11) / 9007199254740992.0;
}
#define GRUDGE_WHY L"처형의 원한"
static int hate_killer(int a, int b) {  // 내 사람을 처형한 세력에 있는 옛 친애 상대를 혐오. 칸이 없거나 혐오를 만들면 안 되는 사이면 안 넣음
  const Person *p = &people[a]; int own = p->faction == player, k = room(a, b, 1, 0);
  if (k < 0 || !rules_may_hate(a, b) || (own ? cfg.hate_mine : cfg.hate_ai) <= 0 || nbook >= MAX_GIVE) return 0;
  Give g = { .node = tip, .when = now_when, .a = a, .aid = p->id, .b = b, .bid = people[b].id, .kind = 1, .oneway = 1, .faction = p->faction > 0 ? p->faction : 0, .mine = my_pair(a, b), .gen = 1, .score = -1, .why = GRUDGE_WHY, .flag = 1 };
  ruler_name(g.faction, g.who); name_of(a, g.na); name_of(b, g.nb);
  if (!write_book(&g)) return 0;
  book[nbook++] = g;
  if (!poke(a, 1, k, 0, people[b].id)) return 0;
  people[a].made_hate++;
  return 1;
}
static int act_line(Give g, int kind, const wchar_t *why, int flag, double score) {  // g 를 본떠 삭제에 관한 줄 하나
  const Person *a = &people[g.a], *b = &people[g.b];
  g.node = tip; g.when = now_when; g.kind = kind; g.flag = (g.flag & 4) | flag; g.score = score; copy_text(g.why, 20, why);
  g.mine = my_pair(g.a, g.b);
  g.faction = a->faction > 0 ? a->faction : b->faction > 0 ? b->faction : 0; ruler_name(g.faction, g.who);
  if (nbook >= MAX_GIVE || !write_book(&g)) { note("친애 삭제: 장부를 못 적어 넘어감"); return 0; }
  book[nbook++] = g;
  return 1;
}
#define NEWS_LEN 50  // 게임 칸은 54자까지
static wchar_t told_test[12][NEWS_LEN + 1]; static int ntold;  // 기록 창에 띄울 시험 결과 (on_frame 이 띄움)
static void tell(const wchar_t *form, ...) {
  if (ntold >= 12) return;
  va_list v; va_start(v, form); _vsnwprintf(told_test[ntold], NEWS_LEN, form, v); va_end(v); told_test[ntold++][NEWS_LEN] = 0;
}
static int read_cells(int slot, uint16_t *to) { return rd(rq(rq(base + RVA_ROOT) + OFF_PEOPLE) + (uintptr_t)slot * REC + 0xC0, to, 32); }  // 친애 8칸, 혐오 8칸
// 무장 slot 의 친애 8칸과 혐오 8칸을 모두 비운다. 게임 칸이 우리가 읽은 것과 똑같을 때만, 쓴 뒤 되읽어 다르면 되돌린다
static int blank(int slot) {
  uintptr_t at = rq(rq(base + RVA_ROOT) + OFF_PEOPLE) + (uintptr_t)slot * REC, cell = at + 0xC0; uint16_t who = 0, was[16], now[16]; static const uint16_t none[16]; SIZE_T done = 0; Person *p = &people[slot];
  if (!rd(at + 0x10, &who, 2) || who != p->id || !read_cells(slot, was) || memcmp(was, p->like, 16) || memcmp(was + 8, p->hate, 16)) return 0;
  if (WriteProcessMemory(GetCurrentProcess(), (LPVOID)cell, none, 32, &done) && done == 32 && read_cells(slot, now) && !memcmp(now, none, 32)) {
    memset(p->like, 0, 16); memset(p->hate, 0, 16); memset(old_like[slot], 0, 16);  // 앞 턴의 친애로 처형 관계자를 세지 않게
    return 1;
  }
  note("비우기: 쓴 값이 달라 되돌림 %d", WriteProcessMemory(GetCurrentProcess(), (LPVOID)cell, was, 32, &done) && done == 32);
  return 0;
}
static void fresh_start(void) {  // 날짜가 바뀌거나 세이브를 불러온 뒤 한 번
  uintptr_t g = rq(rq(base + RVA_ROOT) + OFF_GAME); int past_ = -1, days = -1, like = 0, hate = 0, wild = 0, early = 0; uint64_t h;
  static int told = -1, left_[2] = { -1, -1 };
  if (!g || !tip || !rd(g + OFF_TURNS, &past_, 4) || !rd(g + 0x450, &days, 4)) return;
  if (told != now_seed) { told = now_seed; left_[0] = left_[1] = -1; note("이 판의 지난 턴 %d, 지난 날 %d. 시작 방식 %d, 이민족 %d", past_, days, start_mode, start_tribe); }
  for (int w = now_when - 1; w > now_when - HIST; w--) early += hist_at(w) != 0;
  int first = past_ >= 0 && past_ <= 1 && !early;
  if (!(first && start_mode) && !start_row()) return;
  if (!read_game(&h)) return;
  read_book(); mark_people();
  const Give *m = start_row();
  for (int i = 1; i < MAX_PEOPLE; i++) {
    int k = first_ones(i, 0), x = first_ones(i, 1);
    if (person_related(&people[i])) { like += k; hate += x; } else if (tribe(i) && start_tribe && people[i].id) wild += k + x;
  }
  if (first && start_mode && !(m && (like + hate) * 2 <= m->score + m->meet)) {  // 이미 비운 첫 턴을 다시 불러온 것이 아님
    if (npast) { note("비우기: 이 턴에 모드가 넣은 것이 %d쌍 있어 안 비움", npast); tell(L"친애·혐오를 비우지 않음: 이미 모드가 넣은 것이 있음"); return; }
    Give r = { .node = tip, .when = now_when, .kind = G_START, .faction = player > 0 ? player : 0, .mine = 1, .gen = start_mode, .score = like, .meet = hate, .fit = wild, .why = L"비움" };
    if (nbook >= MAX_GIVE || !write_book(&r)) { note("비우기: 장부를 못 적어 안 함"); tell(L"친애·혐오를 비우지 못함: 기록 파일을 못 씀"); return; }
    book[nbook++] = r;
    int men = 0, fail = 0;
    for (int i = 1; i < MAX_PEOPLE; i++) {
      const Person *p = &people[i];
      if (!p->id || !(first_ones(i, 0) + first_ones(i, 1)) || !(person_related(p) || (tribe(i) && start_tribe))) continue;
      if (blank(i)) men++; else fail++;
    }
    stamp = 0; left_[0] = left_[1] = 0; quick();
    note("비우고 시작: %d명의 친애 %d칸, 혐오 %d칸, 이민족 %d칸을 지움. 못 지운 사람 %d명, 방식 %d", men, like, hate, wild, fail, start_mode);
    tell(L"원래 친애 %d개와 혐오 %d개를 비우고 시작합니다%ls", like + wild, hate, start_mode == 2 ? L" (빨리 쌓기)" : L"");
    if (fail) tell(L"비우지 못한 무장 %d명", fail);
    return;
  }
  // 비운 판을 지켜봄: 나중에 등장한 사람에게 게임이 원래 친애를 다시 넣는지
  if (!m || !emptied() || (left_[0] == like && left_[1] == hate)) return;
  left_[0] = like; left_[1] = hate; note("비운 판: 모드가 안 넣은 친애 %d칸, 혐오 %d칸", like, hate);
  for (int i = 1, line = 0; i < MAN && line < 12; i++) if (person_related(&people[i]) && first_ones(i, 0) + first_ones(i, 1)) { wchar_t w[17]; char u[100]; name_of(i, w); utf8(w, u, sizeof u); line++; note("  %s(순번 %d, 신분 %d): 친애 %d, 혐오 %d", u, i, people[i].status, first_ones(i, 0), first_ones(i, 1)); }
}
static int only_gone(const uint16_t *was, const uint16_t *is, int id) {  // was 에서 친애 id 하나만 빠졌는가 (id 0 = 그대로인가)
  uint16_t want[16] = {0}; int n = 0;
  for (int i = 0; i < 8; i++) if (!id || was[i] != id) want[n++] = was[i];
  memcpy(want + 8, was + 8, 16);
  return !memcmp(want, is, 32);
}
// 소원: 맺은 뒤로 한 번도 못 만난 채 이어진 반기 수. 턴 기록은 5년치라, 그보다 길어지면 장부 줄(9)에 적어 두고 거기서 이어 센다
static int far_count(const Give *g, int *note_) {
  int half = now_when / span, cap = HIST / span, n = hist_apart(g->a, g->b, now_when, span, &world), since = half - g->when / span;
  *note_ = 0;
  if (n < cap || since < n) return since < n ? since : n;
  const Give *e = 0; int old = 0;
  for (int i = 0; i < nact; i++) if (same_give(g, &book[act[i]]) && is_far(&book[act[i]])) { old = half - book[act[i]].when / span; if (old > 0 && old <= cap) e = &book[act[i]]; }
  if (e) { old = half - e->when / span; n = (int)e->score + old; }
  *note_ = !e || old >= cap;
  return n;
}
static void far_text(int n, wchar_t *out) {  // 예: 오래 못 만남 4년 6달
  int m = n * span / 3; wchar_t t[16] = L"";
  if (m % 12) _snwprintf(t, 15, L" %d달", m % 12);
  if (m / 12) _snwprintf(out, 19, L"%ls %d년%ls", FAR_WHY, m / 12, t); else _snwprintf(out, 19, L"%ls%ls", FAR_WHY, t);
  out[19] = 0;
}
static void fake_sides(const Give *g, int *home, int *left_) {  // 시험 배신: 우리 사람이 남은 쪽, 상대가 배신한 쪽 (우리 사람이 없으면 뒤가 남은 쪽)
  int ours = people[g->a].faction == player; *home = ours ? g->a : g->b; *left_ = ours ? g->b : g->a;
}
static int cut_pairs(int only) {  // 우리 세력 사람이 낀 것의 수. only: 앞 턴에 넣은 시험 친애만 (반기가 아닌 때)
  int live = 0, apart = 0, foe = 0, told_ = 0, unsure = 0, mine = 0, hates = 0, fail = 0, away = 0, cut[4] = {0}, n = npast;
  if (!cut_on || !tip) return 0;
  for (int k = 0; k < n; k++) {
    Give g = book[past[k]]; const Person *a = &people[g.a], *b = &people[g.b];
    int trial = is_test(&g), fake = !wcscmp(g.why, FAKE_WHY);  // 시험 친애: 조건만 맞으면 확률·예고 없이 지움
    if (g.kind || is_card(&g) || g.a >= MAN || g.b >= MAN || a->status > 6 || b->status > 6 || (only && (!trial || g.when >= now_when))) continue;
    live++; apart += a->faction != b->faction;
    if (!(g.flag & 3)) { if (!g.oneway) { unsure += a->faction != b->faction; continue; } g.flag |= 1; }  // 0.22까지의 서로 친애는 어느 쪽이 원래 것인지 몰라 안 지움
    int elites = g.flag & 4 || (!(book[past[k]].flag & 3) && person_elite(a) && person_elite(b)), strong = g.score >= 20 || elites, dir = here(&g);
    int need = elites ? field_need * 2 : g.score >= 20 ? field_need + 2 : field_need, count = 0, warned = 0, gone = 0, x = 0;  // x: 품고 있던 사람 1 a, 2 b
    const wchar_t *why = L"";
    if (trial) { char u[100], v[100]; utf8(g.na, u, sizeof u); utf8(g.nb, v, sizeof v); note("시험 친애 %s-%s: 적 세력 %d, 전장 마주침 %d, 처형 %d %d, 등 돌림 %d", u, v, rules_foes(a, b), !!(facts.fight[g.a][g.b] & F_FOE),
      b->faction > 0 && facts.slain[g.a] >> b->faction & 1, a->faction > 0 && facts.slain[g.b] >> a->faction & 1, !!(facts.bond[g.a][g.b] & B_TRAITOR)); }
    g.flag = elites ? 4 : 0;
    if (b->status <= 4 && b->faction > 0 && facts.slain[g.a] >> b->faction & 1) x |= 1;
    if (a->status <= 4 && a->faction > 0 && facts.slain[g.b] >> a->faction & 1) x |= 2;
    if (x && (trial || chance() < cut_slain * (strong ? 0.5 : 1))) { gone = dir; why = L"처형"; cut[0] += gone != 0; } else x = 0;
    int home, away_; fake_sides(&g, &home, &away_); short was_left = facts.left_at[away_]; uint8_t was_bond = facts.bond[home][away_];
    if (fake) { facts.left_at[away_] = (short)now_when; facts.bond[home][away_] |= B_TRAITOR; }  // 이 판정 동안만 배신한 것으로 치고, 아래의 진짜 규칙을 그대로 지나게 함
    for (int t = 0; t < 2 && !gone; t++) {  // t = 0 이면 b 가 떠난 사람
      int stay = t ? g.b : g.a, went = t ? g.a : g.b;
      if (!(dir >> t & 1) || !(facts.bond[stay][went] & B_TRAITOR) || facts.left_at[went] <= now_when - span || !rules_foes(a, b)) continue;
      if (trial || chance() < cut_left * (strong ? 0.5 : 1)) { gone = 1 << t; why = L"배신"; cut[1]++; }
    }
    if (fake) { facts.left_at[away_] = was_left; facts.bond[home][away_] = was_bond; }
    if (!gone && !fake && (trial || cut_field > 0)) {
      for (int i = 0; i < nact; i++) {
        const Give *e = &book[act[i]];
        if (!same_give(&g, e)) continue;
        if (e->kind == 4) count++;
        if (e->kind == 8 && !is_far(e) && !is_test(e)) { count++; warned = 1; }  // 시험 예고는 셈에 안 넣음
        if (e->kind == 5) count = warned = 0;
      }
      if (a->faction == b->faction && a->faction >= 0) { if (count) act_line(g, 5, L"같은 세력", 0, 0); }
      else if (rules_foes(a, b) && facts.fight[g.a][g.b] & F_FOE) {
        foe++;
        if (trial || warned || !field_need) { if (trial || chance() < cut_field) { gone = dir; why = L"전장 마주침"; cut[2]++; } }
        else if (count + 1 < need) act_line(g, 4, L"도장", 0, count + 1);
        else { wchar_t w[20]; _snwprintf(w, 19, L"전장 마주침 %d번", count + 1); w[19] = 0; if (act_line(g, 8, w, dir, count + 1)) { told_++; mine += book[nbook - 1].mine; } }
      }
    }
    if (!gone && !fake && far_on && !person_bound(a, b)) {
      int renew = 0, m = trial ? hist_apart(g.a, g.b, now_when, span, &world) : far_count(&g, &renew), full = far_years * 2 * (strong ? 2 : 1), told = 0; wchar_t w[20];
      away += m > 0;
      for (int i = 0; i < nact; i++) { const Give *e = &book[act[i]]; if (e->kind == 8 && is_far(e) && same_give(&g, e)) told = now_when / span - e->when / span < m; }  // 이번에 떨어져 있는 동안 한 예고인가
      if (trial ? m > 0 : told && m >= full && chance() < cut_far) { gone = dir; why = FAR_WHY; cut[3]++; }
      else if (!trial && !told && m >= full - 1 && cut_far > 0) { far_text(m, w); if (act_line(g, 8, w, dir, m)) { told_++; mine += book[nbook - 1].mine; } }
      else if (renew) act_line(g, 9, FAR_WHY, 0, m);
    }
    if (!gone) continue;
    char u[100], v[100], z[80]; utf8(g.na, u, sizeof u); utf8(g.nb, v, sizeof v); utf8(why, z, sizeof z);
    if ((gone & 1 && !drop(g.a, 0, (uint16_t)g.bid, 0)) || (gone & 2 && !drop(g.b, 0, (uint16_t)g.aid, 0)) || !act_line(g, 7, why, gone, g.score)) { fail++; note("친애 삭제: 칸이 예상과 달라 안 지움 %s, %s", u, v); continue; }
    mine += book[nbook - 1].mine;
    uint16_t was[2][16] = {{0}}, is[2][16] = {{0}}; if (trial) { read_cells(g.a, was[0]); read_cells(g.b, was[1]); }
    int done = (gone & 1 ? drop(g.a, 0, (uint16_t)g.bid, 1) : 1) && (gone & 2 ? drop(g.b, 0, (uint16_t)g.aid, 1) : 1);
    cut_mark(&book[nbook - 1]);
    note("친애 삭제 %s: %s %s %s, %s (점수 %g%s)", done ? "됨" : "실패", u, gone == 3 ? "<->" : gone == 1 ? "->" : "<-", v, z, g.score, elites ? ", 둘 다 정예" : "");
    if (!done) fail++;
    if (trial) {
      int good = done && read_cells(g.a, is[0]) && read_cells(g.b, is[1]) && only_gone(was[0], is[0], gone & 1 ? g.bid : 0) && only_gone(was[1], is[1], gone & 2 ? g.aid : 0), k_ = !wcscmp(why, L"처형") ? 1 : !wcscmp(why, L"배신") ? 2 : !wcscmp(why, FAR_WHY) ? 4 : 0;
      if (good) { tested[k_] = 1; if (!only) tested[3] = 1; }
      if (gone == 3) tell(L"[시험] %ls: %ls↔%ls 끊김 (%ls%ls)", good ? L"통과" : L"실패", g.na, g.nb, only ? L"" : L"반기 처리, ", why);
      else tell(L"[시험] %ls: %ls→%ls만 끊김 (%ls%ls)", good ? L"통과" : L"실패", gone == 1 ? g.na : g.nb, gone == 1 ? g.nb : g.na, only ? L"" : L"반기 처리, ", why);
      note("시험 결과 %s: %s-%s 끊김, %s%s. 두 사람의 다른 친애·혐오 칸은 %s", good ? "통과" : "실패", u, v, only ? "" : "반기 처리, ", z, good ? "그대로" : "예상과 다름");
    }
    for (int t = 0; t < 2; t++) if (x >> t & 1 && hate_killer(t ? g.b : g.a, t ? g.a : g.b)) { hates++; mine += book[nbook - 1].mine; note("처형의 원한: %s 가 %s 를 혐오", t ? v : u, t ? u : v); if (trial) tell(L"[시험] 통과: %ls→%ls 처형의 원한", t ? g.nb : g.na, t ? g.na : g.nb); }
  }
  int all = cut[0] + cut[1] + cut[2] + cut[3];
  if (all) { int from = now_when / span; read_book(); read_acts(from); mark_people(); }
  note("%s 셈: 모드 친애 %d쌍 중 갈라선 %d쌍(방향을 몰라 안 건드림 %d), 적으로 마주침 %d, 예고 %d. 끊음: 처형 %d, 배신 %d, 전장 %d, 오래 못 만남 %d, 못 지움 %d. 처형의 원한 %d%s", only ? "시험 삭제" : "친애 삭제", live, apart, unsure, foe, told_, cut[0], cut[1], cut[2], cut[3], fail, hates, far_on ? "" : " (오래 못 만남은 꺼 둠)");
  if (far_on) note("오래 못 만남: 한 반기 넘게 못 만난 모드 친애 %d쌍, 기간 %d년", away, far_years);
  return mine;
}

static int testing(void) { return fast && *wish && tip > 0; }
// 시험 '결과창': 진짜 반기 처리로 생긴 것은 그대로 두고, 드물게 나오는 [예고] 줄을 더한다(진짜 예고로 치지 않음). 상대 몫의 우리 쌍이 없을 때만 시험 친애 하나를 빈 칸에
static int test_warned;
static int wish_result(void) { return testing() && wcsstr(wish, L"결과창") && !tested[5]; }
static int find_test(int k, int ours, int *pa, int *pb);
static void test_warn(void) {  // 예고 줄은 반기 표시 줄보다 먼저 적혀야 창에 나온다. 전에 맺은 우리 쌍, 모자라면 이번에 뽑힌 쌍으로. 휠도 볼 수 있게 두 쪽이 될 만큼
  int want = ROWS * 2 + 1; test_warned = 0;
  for (int i = 0; i < res.npick; i++) want -= my_pair(res.pick[i].a, res.pick[i].b);
  want = want < 1 ? 1 : want;
  for (int k = npast - 1; k >= 0 && test_warned < want; k--) {
    const Give *e = &book[past[k]];
    if (!e->kind && !is_test(e) && my_pair(e->a, e->b) && here(e)) test_warned += act_line(*e, 8, L"시험 예고", here(e), 0);
  }
  for (int i = 0; i < res.npick && test_warned < want; i++) {
    const Pick *q = &res.pick[i];
    if (q->kind || !my_pair(q->a, q->b)) continue;
    Give g = { .a = q->a, .aid = people[q->a].id, .b = q->b, .bid = people[q->b].id }; name_of(q->a, g.na); name_of(q->b, g.nb);
    test_warned += act_line(g, 8, L"시험 예고", 3, 0);
  }
}
static int test_result(int mine) {  // 더 넣은 쌍 수
  int other = 0, ex = -1, more = 0, a, b;
  for (int i = auto_from; i < nbook; i++) if (book[i].kind < 2 && book[i].mine && book[i].faction != player) { other++; ex = i; }
  if (!other && find_test(4, 1, &a, &b)) {  // 저절로 생긴 것이 없으면 적 세력 몫으로 시험 친애 하나
    Pick q = { .a = a, .b = b, .reason = R_CITY, .score = 16, .gen = 1, .extra = 1 };
    if (put_link(&q, people[a].faction == player ? people[b].faction : people[a].faction, TEST_WHY)) { other = more = 1; ex = nbook - 1; }
  }
  tested[5] = other && test_warned;
  tell(L"[시험] 결과 창: 우리 %d쌍, 그중 상대 몫 %d쌍, 예고 %d줄", mine + more, other, test_warned);
  if (ex >= 0) tell(L"[시험] 상대 몫의 예: %ls, %ls", book[ex].na, book[ex].nb);
  note("시험 결과 창: 우리 %d쌍, 상대 몫 %d쌍(시험용 %d), 예고 %d줄, 우리 세력 소식 %d", mine + more, other, more, test_warned, news_mine);
  return more;
}
// ---- 인연첩: 1월·7월 발표 뒤 떨어진 우리 쌍 가운데 하나를 골라 한 장으로 바로 맺기. 플레이어만 쓴다 ----
// 장부 줄로만 기억하므로 세이브 갈래를 따라간다. 이번 반기 목록 = 이 갈래의 마지막 G_CARD 줄과 바로 뒤에 붙은 G_ROW 줄들
// 운은 '몇 번째로 쓰는 장인가'로 정해져 있어, 다시 불러와도 다른 줄을 골라도 그 장의 결과는 같다
enum { G_CARD = 10,  // 받음: 점수 = 받은 뒤 남은 장, 만남 = 우리 도시 수, 궁합 = 가장 큰 다른 세력의 도시 수
       G_ROW,        // 목록의 한 쌍: 방향 칸 1 = 칸 넘기 +1, 2 = 함께 싸움
       G_USE };      // 한 장 씀: 방향 칸 1 = 맺어짐, 0 = 꽝
static int card_tier(int ours, int rival) { return ours <= 3 || ours * 2 <= rival ? 0 : ours <= rival ? 1 : ours < rival * 2 ? 2 : 3; }
static int hates(int a, int b) { return listed(people[a].hate, people[b].id) | listed(people[b].hate, people[a].id) << 1; }  // 1 a가 b를, 2 b가 a를
static int card_spent(const Give *g) {  // 맺어졌다는 줄은 지금 게임에 그 친애가 있을 때만 쓴 것: 저장 안 하고 되돌아왔으면 장도 돌아온다
  if ((g->kind != G_USE && g->kind != G_PEACE) || !on_chain(g->node)) return 0;
  if (!g->flag || people[g->a].status == 9 || people[g->b].status == 9) return 1;
  return g->kind == G_USE ? here(g) != 0 : (hates(g->a, g->b) & g->flag) != g->flag;  // 혐오를 지웠다는 줄은 거꾸로: 지운 혐오가 그대로 다 있으면 되돌아온 것
}
static int cards_before(int half) {  // half 보다 앞선 반기까지에서 남은 장
  int last = -1, n;
  for (int i = 0; i < nbook; i++) if (book[i].kind == G_CARD && on_chain(book[i].node) && half_of(&book[i]) < half && (last < 0 || half_of(&book[i]) >= half_of(&book[last]))) last = i;
  if (last < 0) return 0;
  n = (int)book[last].score;
  for (int i = last + 1; i < nbook; i++) n -= half_of(&book[i]) < half && card_spent(&book[i]);
  return n < 0 ? 0 : n;
}
static void deal_cards(void) {  // auto_half 가 새 쌍을 다 넣은 바로 뒤에: 장을 받고 목록을 정해 장부에 적는다
  static Pick all[4000], row[ROWS]; static char took[MAN]; int city[MAX_FACTION] = {0}, rival = 0, half = now_when / span, n, k = 0, war = 0;
  if (!card_give || player < 1 || player >= MAX_FACTION) return;
  uintptr_t root = rq(base + RVA_ROOT); uint64_t salt = ((uint64_t)now_seed << 32 | (unsigned)half) * 0x9E3779B97F4A7C15ull;
  for (int c = 1; c <= 51; c++) { int f = base_owner(root, c); if (f > 0 && f < MAX_FACTION) city[f]++; }
  for (int f = 1; f < MAX_FACTION; f++) if (f != player && city[f] > rival) rival = city[f];
  n = rules_losers(&res, player, salt, all, 4000); memset(took, 0, sizeof took);
  int want = fixed_luck(salt ^ 0xF1E1D) < 0.5 ? 2 : 1;  // 함께 싸운 쌍의 줄: 하나, 반반으로 둘
  for (int pass = 0; pass < 3; pass++)  // 싸운 쌍 -> 나머지 -> 그래도 비면 싸운 쌍도
    for (int i = 0; i < n && k < card_rows; i++) {
      Pick *p = &all[i];
      if (took[p->a] || took[p->b] || !can_give(p) || (pass == 0 && (!p->war || war >= want)) || (pass == 1 && p->war)) continue;
      took[p->a] = took[p->b] = 1; war += p->war != 0; row[k++] = *p;
    }
  for (int i = 1; i < k; i++) for (int j = i; j > 0 && row[j].score > row[j - 1].score; j--) { Pick x = row[j]; row[j] = row[j - 1]; row[j - 1] = x; }
  int had = cards_before(half), now = had >= card_max ? had : had + card_give > card_max ? card_max : had + card_give;
  Give g = { .node = tip, .when = now_when, .kind = G_CARD, .faction = player, .mine = 1, .gen = 1, .score = now, .meet = city[player], .fit = rival, .story = k, .why = CARD_WHY };
  ruler_name(player, g.who);
  if (nbook + k + 1 >= MAX_GIVE || !write_book(&g)) { note("인연첩: 장부를 못 적어 이번은 없음"); return; }
  book[nbook++] = g;
  for (int i = 0; i < k; i++) {
    const Pick *p = &row[i];
    Give o = { .node = tip, .when = now_when, .a = p->a, .aid = people[p->a].id, .b = p->b, .bid = people[p->b].id, .kind = G_ROW, .faction = player, .mine = 1, .gen = p->gen < 1 ? 1 : p->gen,
               .score = p->score, .meet = p->meet, .fit = p->fit, .story = p->story, .flag = !!p->extra | (p->war ? 2 : 0) };
    copy_text(o.why, 20, pick_why(p)); copy_text(o.who, 17, g.who); name_of(p->a, o.na); name_of(p->b, o.nb);
    if (!write_book(&o)) break;
    book[nbook++] = o;
  }
  note("인연첩: %d장 -> %d장, 떨어진 후보 %d쌍 중 %d줄(함께 싸운 줄 %d). 도시 우리 %d, 가장 큰 다른 세력 %d, 확률 %.0f%%", had, now, n, k, war, city[player], rival, card_odds[card_tier(city[player], rival)] * 100);
}
static int find_cards(void) {  // 이번 반기 목록과 남은 장. 돌려주는 값은 G_CARD 줄 번호, 없으면 -1
  int half = now_when / span, at = -1; ncard = -1;
  for (int i = 0; i < nbook; i++) if (book[i].kind == G_CARD && on_chain(book[i].node) && half_of(&book[i]) == half) at = i;
  if (at >= 0) for (ncard = 0; ncard < ROWS && at + 1 + ncard < nbook && book[at + 1 + ncard].kind == G_ROW && book[at + 1 + ncard].node == book[at].node; ncard++) card_row[ncard] = at + 1 + ncard;
  card_held = cards_before(half + 1);
  return at;
}
static int cards_open(void) { return card_give && look == 3 && find_cards() >= 0 && ncard > 0 && card_held > 0; }  // 지금 도전할 수 있나
static const wchar_t *card_stop(const Give *g) {  // 지금 못 고르는 까닭, 되면 NULL
  const Person *a = &people[g->a], *b = &people[g->b]; Pick p = { .a = g->a, .b = g->b, .extra = g->flag & 1 };
  if (a->id != g->aid || b->id != g->bid) return L"자료가 다름";
  if (a->status == 9 || b->status == 9) return L"사망";
  if (listed(a->like, b->id) && listed(b->like, a->id)) return L"맺음";
  if (a->status == 6 || b->status == 6) return L"포로";
  if (a->faction != player || b->faction != player || !can_be(a, 0) || !can_be(b, 0)) return L"세력을 떠남";
  return can_give(&p) ? NULL : L"칸이 참";
}
static int card_missed(const Give *g) {  // 이번 목록에서 이 쌍에 쓴 장이 꽝이었나
  for (int i = card_row[0]; i < nbook; i++) if (book[i].kind == G_USE && !book[i].flag && book[i].a == g->a && book[i].b == g->b && on_chain(book[i].node)) return 1;
  return 0;
}
static int pair_line(int f, int kind, int face, const wchar_t *a, const wchar_t *b, int oneway, const wchar_t *why);
static int draw_card(int at, int *serial, double *odds, double *luck) {  // 다음 한 장의 결과. 맺기든 혐오 지우기든 같은 운을 차례로 씀
  *serial = 0;
  for (int i = 0; i < nbook; i++) *serial += card_spent(&book[i]);
  *odds = card_odds[card_tier((int)book[at].meet, (int)book[at].fit)]; *luck = fixed_luck(((uint64_t)now_seed << 24 | (unsigned)*serial) * 0xD6E8FEB86659FD93ull);
  return all_test ? !(*serial & 1) : *luck < *odds;
}
static void use_card(int r) {  // on_frame 에서만. 장부에 결과를 먼저 적고 게임에 넣는다
  uint64_t h; int at, serial = 0;
  wcscpy(card_told, L"쓰지 못함");
  if (!tip || left || tip != card_seen || !read_game(&h)) { note("인연첩: 그 사이 세이브나 날짜가 바뀌어 안 씀"); return; }  // 보던 목록과 다른 목록에 쓰지 않게
  read_book(); mark_people(); at = find_cards();
  if (at < 0 || r < 0 || r >= ncard || card_held < 1 || card_stop(&book[card_row[r]]) || nbook + 2 >= MAX_GIVE) { note("인연첩: 쓸 수 없는 상태 (줄 %d/%d, 남은 장 %d)", r + 1, ncard, card_held); return; }
  double odds, luck; int win = draw_card(at, &serial, &odds, &luck); char u[100], v[100];
  Give g = book[card_row[r]], o = g; o.node = tip; o.when = now_when; o.kind = G_USE; o.flag = win;
  if (!write_book(&o)) { note("인연첩: 장부를 못 적어 안 씀"); return; }
  book[nbook++] = o;
  if (win) {
    Pick p = { .a = g.a, .b = g.b, .reason = R_CITY, .score = (float)g.score, .meet = (float)g.meet, .fit = (float)g.fit, .story = (float)g.story, .gen = g.gen, .extra = g.flag & 1 };
    if (!put_link(&p, player, CARD_WHY)) return;  // 게임에 안 들어갔으므로 card_spent 가 장을 쓴 것으로 치지 않음
    if (news_mine) { find_rulers(); pair_line(player, 0, g.a, g.na, g.nb, 0, CARD_WHY); }
  }
  find_cards();
  utf8(g.na, u, sizeof u); utf8(g.nb, v, sizeof v);
  note("인연첩: %s-%s %s (%d번째 장, 운 %.2f, 확률 %.0f%%%s), 남은 장 %d", u, v, win ? "맺어짐" : "꽝", serial + 1, luck, odds * 100, all_test ? ", 시험이라 번갈아" : "", card_held);
  _snwprintf(card_told, 79, win ? L"%ls ↔ %ls, 맺어졌습니다!" : L"%ls ↔ %ls, 꽝! 인연이 닿지 않았습니다", g.na, g.nb); card_told[79] = 0;
  if (read_game(&h)) stamp = h;  // 미리보기 목록은 그대로 둔다
  read_book(); mark_people();
}
// 혐오 지우기: 우리 세력 안에서 혐오하는 쌍을 그때그때 세어 보여 준다(장부에 목록을 안 적음). 원래 있던 혐오도 지운다
typedef struct { int a, b, dir, made, rank; wchar_t why[20]; } Foe;  // a: 혐오하는 쪽(한쪽만이면), dir: hates 와 같음, made: 모드가 만든 혐오인가
static Foe foe[ROWS]; static int nfoe, foe_all;  // 화면에 나온 쌍 / 세력 안의 모든 쌍
static int top_skill(const Person *p) { int v[5] = { p->ldr, p->war, p->intl, p->pol, p->chm }, m = 0; for (int i = 0; i < 5; i++) if (v[i] > m) m = v[i]; return m; }
static void find_foes(void) {  // read_book, mark_people 뒤. 처형의 원한과, 게임 칸이 예상과 달라 못 지우는 쌍은 뺀다
  nfoe = foe_all = 0;
  for (int i = 1; player > 0 && i < MAN; i++) {
    const Person *p = &people[i];
    if (p->faction != player || !can_be(p, 0)) continue;
    for (int j = i + 1; j < MAN; j++) {
      const Person *q = &people[j]; int d, bad = 0;
      if (q->faction != player || !can_be(q, 0) || !(d = hates(i, j))) continue;
      Foe f = { .a = i, .b = j, .dir = d, .rank = top_skill(p) + top_skill(q), .why = L"원래 혐오" };
      for (int k = 0; k < npast; k++) {
        const Give *g = &book[past[k]];
        if (g->kind != 1 || !((g->a == i && g->b == j) || (g->a == j && g->b == i))) continue;
        if (!wcscmp(g->why, GRUDGE_WHY)) bad = 1;
        f.made = 1; copy_text(f.why, 20, g->why);
      }
      if (bad || (d & 1 && !drop(i, 1, q->id, 0)) || (d & 2 && !drop(j, 1, p->id, 0))) continue;
      if (d == 2) { f.a = j; f.b = i; f.dir = 1; }
      foe_all++;
      int at = nfoe < card_rows ? nfoe++ : card_rows - 1;
      if (foe_all > card_rows && f.rank <= foe[at].rank) continue;
      while (at > 0 && foe[at - 1].rank < f.rank) { foe[at] = foe[at - 1]; at--; }
      foe[at] = f;
    }
  }
}
static int foe_missed(const Foe *f) {  // 이번 반기에 이 쌍에 쓴 장이 꽝이었나
  for (int i = nbook - 1; i >= 0; i--) { const Give *g = &book[i]; if (g->kind == G_PEACE && !g->flag && g->a == f->a && g->b == f->b && half_of(g) == now_when / span && on_chain(g->node)) return 1; }
  return 0;
}
static void use_peace(int r) {  // on_frame 에서만. use_card 처럼 장부가 먼저
  uint64_t h; int at, serial = 0, same = -1; Foe f;
  wcscpy(card_told, L"쓰지 못함");
  if (!tip || left || tip != card_seen || r < 0 || r >= nfoe) { note("혐오 지우기: 그 사이 세이브나 날짜가 바뀌어 안 씀"); return; }
  f = foe[r];  // 보고 고른 쌍. 다시 세어도 그대로일 때만
  if (!read_game(&h)) return;
  read_book(); mark_people(); at = find_cards(); find_foes();
  for (int i = 0; i < nfoe; i++) if (foe[i].a == f.a && foe[i].b == f.b && foe[i].dir == f.dir) same = i;
  if (at < 0 || same < 0 || card_held < 1 || nbook + 2 >= MAX_GIVE) { note("혐오 지우기: 쓸 수 없는 상태 (줄 %d/%d, 남은 장 %d)", r + 1, nfoe, card_held); return; }
  double odds, luck; int win = draw_card(at, &serial, &odds, &luck); char u[100], v[100], w[80];
  Give g = { .node = tip, .when = now_when, .a = f.a, .aid = people[f.a].id, .b = f.b, .bid = people[f.b].id, .kind = G_PEACE, .oneway = f.dir != 3, .faction = player, .mine = 1, .gen = 1, .score = f.made, .flag = win ? f.dir : 0 };
  copy_text(g.why, 20, f.why); ruler_name(player, g.who); name_of(f.a, g.na); name_of(f.b, g.nb);
  if (!write_book(&g)) { note("혐오 지우기: 장부를 못 적어 안 씀"); return; }
  book[nbook++] = g; utf8(g.na, u, sizeof u); utf8(g.nb, v, sizeof v); utf8(f.why, w, sizeof w);
  if (win) {
    uint16_t was[8], now[8]; memcpy(was, people[f.a].hate, 16);
    int done = drop(f.a, 1, (uint16_t)g.bid, 1);  // f.dir 은 1 이나 3: a 쪽은 늘 있음
    if (done && f.dir & 2 && !drop(f.b, 1, (uint16_t)g.aid, 1)) { done = 0; memcpy(now, people[f.a].hate, 16); note("혐오 지우기: 한쪽만 지워져 되돌림 %d", put_cells(f.a, 1, now, was)); }
    if (!done) { note("혐오 지우기 실패: %s, %s", u, v); return; }  // 혐오가 그대로라 card_spent 가 장을 쓴 것으로 치지 않음
    if (news_mine) { find_rulers(); pair_line(player, 4, f.a, g.na, g.nb, 0, CARD_WHY); }
  }
  read_book(); mark_people(); find_cards();
  note("혐오 지우기: %s %s %s (%s) %s (%d번째 장, 운 %.2f, 확률 %.0f%%%s), 남은 장 %d", u, f.dir == 3 ? "<->" : "->", v, w, win ? "지워짐" : "꽝", serial + 1, luck, odds * 100, all_test ? ", 시험이라 번갈아" : "", card_held);
  _snwprintf(card_told, 79, win ? L"%ls %ls %ls, 혐오가 사라졌습니다!" : L"%ls %ls %ls, 꽝! 혐오가 그대로입니다", g.na, f.dir == 3 ? L"↔" : L"→", g.nb); card_told[79] = 0;
  if (read_game(&h)) stamp = h;
  read_book(); mark_people();
}
static int auto_half(void) {  // 우리 세력에 생긴 쌍 수
  int start = now_when / span * span, before = 0, put = 0, mine = 0, trying = wish_result();  // 시험 '결과창'은 아무 턴에나, 게임을 켠 뒤 한 번
  if (!auto_on || !tip || (now_when - start >= 3 && !trying)) return 0;
  for (int w = start - span; w < start; w++) before += hist_at(w) != 0;
  if (!before && !trying) { note("자동 생성: 지난 반기 기록이 없어 이번은 건너뜀"); return 0; }  // 새 게임이나 모드를 막 넣은 때
  if (!trying && half_done(half_of(&(Give){ .when = now_when }))) { note("자동 생성: 이번 반기는 이미 함"); return 0; }
  auto_from = nbook;
  judging = 1; prepare(1); judging = 0;
  if (!have) return 0;
  if (trying) test_warn();
  Give m = { .node = tip, .when = now_when, .b = res.npick, .kind = 2, .faction = player, .gen = 1 };
  if (nbook >= MAX_GIVE || !write_book(&m)) { note("자동 생성: 장부를 못 적어 안 함 (장부 %d줄)", nbook); return 0; }
  book[nbook++] = m;
  for (int k = 0; k < res.nfaction; k++) {
    const Faction *f = &res.faction[k];
    for (int i = f->first; i < f->first + f->npick; i++) if (put_pair(i, f->id)) { put++; mine += book[nbook - 1].mine; }
  }
  save_missed(); deal_cards();
  if (trying) mine += test_result(mine);
  for (int k = 0; k < res.nfaction; k++) if (res.faction[k].helped) { wchar_t w[17]; char u[100]; ruler_name(res.faction[k].id, w); utf8(w, u, sizeof u); note("바닥 보장: %s 세력 (새 친애 없던 반기 %d)", u, facts.dry[res.faction[k].id]); }
  uint64_t h; if (read_game(&h)) stamp = h;
  made_now = 1; read_acts(now_when / span + 1);
  note("자동 생성: %d.%d.%d, 뽑은 %d쌍 중 %d쌍 넣음, 우리 세력 %d쌍, 끊김·예고 %d (지난 반기 기록 %d턴)", year, month, day, res.npick, put, mine, cuts_mine, before);
  return mine + cuts_mine;
}

// ---- 다른 세력 소식: 게임이 자기 소식을 적는 함수로 왼쪽 아래 기록 창에 한 쌍에 한 줄 ----
static int news_line(int f, int face, const wchar_t *w) {
  uintptr_t g = rq(rq(base + RVA_ROOT) + OFF_GAME); uint32_t day_ = 0; char u[300];
  int corps = f > 0 && f < MAX_FACTION && ruler[f] >= 0 ? raw[ruler[f] * REC + 0xE0] : 0;
  if (corps < 1 || corps >= MAX_FACTION || corps_of[corps] != f || !g || !rd(g + 0x450, &day_, 4)) return 0;
  utf8(w, u, sizeof u); note("기록 창 소식 (세력 %d, 군단 %d): %s", f, corps, u);  // 부르기 전에 적어, 튕기면 어디서인지 남게
  ((News)(base + RVA_NEWS))(((App)(base + RVA_NEWSROOT))(), f == player ? 2 : 3, corps, 0, 0, (int)day_, w, L"", people[face].id, 0, 0, 0, 0);  // 분류 2 우리, 3 그 밖
  return 1;
}
// 모양을 바꾸지 말 것: 기록을 모아 보여 주는 다른 모드가 맨 앞 [ ]로 알아볼 수 있다. '[종류] 갑↔을 (이유)', 한쪽이면 갑→을
static int pair_line(int f, int kind, int face, const wchar_t *a, const wchar_t *b, int oneway, const wchar_t *why) {
  static const wchar_t *head[5] = { L"[친애]", L"[혐오]", L"[친애 끊김]", L"[친애 예고]", L"[혐오 지움]" }, *ink[5] = { L"^02", L"^03", L"", L"", L"" };
  const wchar_t *c = news_ink ? ink[kind] : L"", *e = *c ? L"^00" : L"", *arrow = oneway ? L"→" : L"↔"; wchar_t w[120];
  int n = _snwprintf(w, 119, L"%ls %ls%ls%ls%ls%ls%ls%ls (%ls)", head[kind], c, a, e, arrow, c, b, e, why);
  if (n < 0 || n > NEWS_LEN) _snwprintf(w, 119, L"%ls %ls%ls%ls (%ls)", head[kind], a, arrow, b, why);  // 색 코드도 글자 수를 차지함: 넘치면 색 없이
  w[NEWS_LEN] = 0;
  return news_line(f, face, w);
}
static void send_news(void) {  // auto_half 바로 뒤, 게임 화면 스레드에서만. 세력마다 새 친애 / 혐오 / 끊긴 친애 / 예고(우리 것만)
  int lines = 0;
  if ((!news_on && !news_mine) || !have) return;
  for (int f = 1; f < MAX_FACTION; f++) for (int kind = 0; kind < 4; kind++) {
    for (int k = 0; k < res.nfaction; k++) {  // 재야(세력 0)는 군단이 없어 뺌
      const Faction *q = &res.faction[k];
      if (q->id != f) continue;
      for (int i = q->first; i < q->first + q->npick; i++) {
        const Pick *p = &res.pick[i]; wchar_t a[17], b[17];
        if (!given[i] || p->kind != kind || !(my_pair(p->a, p->b) ? news_mine : news_on)) continue;
        name_of(p->a, a); name_of(p->b, b);
        lines += pair_line(f, kind, p->a, a, b, p->oneway, pick_why(p));
      }
    }
    for (int i = auto_from; i < nbook; i++) {  // 이번 반기에 끊긴 것과 처형의 원한
      const Give *g = &book[i]; int what = g->kind == 7 ? 2 : g->kind == 8 ? 3 : g->kind == 1 && !wcscmp(g->why, GRUDGE_WHY) ? 1 : -1, d = g->flag & 3, turn = what > 1 && d == 2;
      if (g->faction != f || what != kind || !(g->mine ? news_mine : news_on) || (what == 3 && !g->mine)) continue;
      lines += pair_line(f, kind, turn ? g->b : g->a, turn ? g->nb : g->na, turn ? g->na : g->nb, what == 1 || d != 3, g->why);
    }
  }
  if (lines) note("기록 창 소식 %d줄 끝", lines);
}

// ---- 시험 친애 (빠른 시험 때만): 단추·자동 생성과 같은 put_link 로 빈 칸에 넣고, 다음 턴에 조건이 맞으면 지워 본다 ----
// '자동'이면 전장에서 마주쳤거나, 처형·배신이 있었던 적 세력의 두 사람을 알아서 고른다. 통과한 시험은 게임을 다시 켤 때까지 또 안 함
static const wchar_t *test_name[4] = { L"전장 마주침", L"처형", L"배신", FAR_WHY };
static void judge(void) { read_facts(); read_book(); mark_people(); read_memory(); const Config use = rules_now(); rules_begin(people, MAX_PEOPLE, &world, &facts, &use); }
static int griever(int a, int b) { const Person *q = &people[b]; return q->status <= 4 && q->faction > 0 && facts.slain[a] >> q->faction & 1; }  // a 가 아끼는 사람을 b 네 세력이 처형
static int left_me(int a, int b) { return facts.bond[a][b] & B_TRAITOR && facts.left_at[b] > now_when + 1 - span; }
static int fits(int a, int b, int k) {  // 다음 턴에 이 이유로 끊길 두 사람인가
  if (k == 1) return griever(a, b) || griever(b, a);
  if (k == 4) return people[a].status != 1 && people[b].status != 1 && rules_foes(&people[a], &people[b]);  // 배신한 것으로 칠 두 사람: 지금 적이면 됨. 군주는 배신할 수 없으니 뺌
  if (k == 3) return !facts.same[a][b] && !facts.near_[a][b] && !facts.fight[a][b] && !person_bound(&people[a], &people[b]) && hist_apart(a, b, now_when, span, &world) > 0;
  return (k ? left_me(a, b) || left_me(b, a) : facts.fight[a][b] & F_FOE) && rules_foes(&people[a], &people[b]);
}
static int test_cut(int a, int b) {  // 이 갈래에서 시험이 끝나 끊긴 쌍
  for (int i = nbook - 1; i >= 0; i--) { const Give *g = &book[i]; if (g->kind == 7 && on_chain(g->node) && ((g->a == a && g->b == b) || (g->a == b && g->b == a))) return 1; }
  return 0;
}
static int find_test(int k, int ours, int *pa, int *pb) {  // 칸이 가장 많이 빈 두 사람
  int best = 99;
  for (int a = 1; a < MAN; a++) {
    if (!can_be(&people[a], 0)) continue;
    for (int b = a + 1; b < MAN; b++) {
      if (!can_be(&people[b], 0) || (people[a].faction == player || people[b].faction == player) != ours || (k == 3 && room(a, b, 0, 1) + room(b, a, 0, 1) >= best) || !fits(a, b, k)) continue;  // 못 만난 두 사람은 아주 많아 빈 칸부터 봄
      if (k == 1 && !(griever(a, b) ? room(a, b, 1, 0) >= 0 : room(b, a, 1, 0) >= 0)) continue;  // 원한도 볼 수 있게
      if (k == 1 && !rules_may_hate(a, b)) continue;
      int x = room(a, b, 0, 1), y = room(b, a, 0, 1);
      if (x < 0 || y < 0 || x + y >= best || test_cut(a, b)) continue;
      best = x + y; *pa = a; *pb = b;
    }
  }
  return best < 99;
}
static void why_not(int a, int b, wchar_t *out) {  // 왜 못 넣었나 (기록 창에 한마디)
  for (int t = 0; t < 2; t++) {
    const Person *p = &people[t ? b : a]; const Person *q = &people[t ? a : b]; wchar_t w[17]; int n = 0;
    name_of(t ? b : a, w); while (n < 8 && p->like[n]) n++;
    const wchar_t *r = !can_be(p, 0) ? p->status == 6 ? L"포로" : p->status == 9 ? L"사망" : L"세력 없음" : listed(p->hate, q->id) ? L"상대를 혐오" : listed(p->like, q->id) ? NULL : n >= cfg.slots ? L"친애 칸이 참" : p->made_like > like_room() ? L"모드 칸이 참" : NULL;
    if (r) { _snwprintf(out, 39, L"%ls: %ls", w, r); out[39] = 0; return; }
  }
  wcscpy(out, L"칸 확인 실패");
}
static int put_test(int a, int b, const wchar_t *why, const wchar_t *tail) {
  Pick q = { .a = a, .b = b, .reason = R_CITY, .score = 16, .gen = 1, .extra = 1 }; wchar_t x[17], y[17];
  if (!put_link(&q, people[a].faction > 0 ? people[a].faction : people[b].faction > 0 ? people[b].faction : 0, why)) return 0;
  int first = a, then = b; if (!wcscmp(why, FAKE_WHY)) fake_sides(&(Give){ .a = a, .b = b }, &first, &then);  // 배신 시험은 우리 사람(남은 쪽)을 앞에
  name_of(first, x); name_of(then, y); tell(L"[시험] %ls↔%ls 친애 넣음%ls", x, y, tail);
  return 1;
}
static void test_hint(void) {  // 처형하면 바로 시험이 되는 우리 포로를 알려 줌
  static wchar_t last[NEWS_LEN + 1]; wchar_t w[NEWS_LEN + 1] = L"[시험] 처형하면 시험되는 포로:", x[17]; int n = 0;
  uintptr_t root = rq(base + RVA_ROOT);
  for (int i = 1; i < MAN && n < 3; i++) {
    const Person *p = &people[i]; int who = 0;
    if (!p->id || p->status != 6 || p->city < 1 || p->city > 0x3D || base_owner(root, p->city) != player) continue;
    for (int j = 1; j < MAN && !who; j++) {
      const Person *q = &people[j]; int l = 0; while (l < 8 && q->like[l]) l++;
      who = can_be(q, 0) && q->faction > 0 && q->faction != player && l < cfg.slots && person_dear(q, p);
    }
    name_of(i, x);
    if (who && wcslen(w) + wcslen(x) + 2 <= NEWS_LEN) { wcscat(w, n++ ? L", " : L" "); wcscat(w, x); }
  }
  if (n && wcscmp(w, last)) { wcscpy(last, w); tell(L"%ls", w); }
}
// 배신 시험은 남은 사람 쪽만 끊으므로 상대 쪽 화살표가 남는다. 끊은 다음 턴에(한 턴은 볼 수 있게) 그것도 지워 세이브에 흔적이 없게 한다
// 시험 설정을 꺼도 한다. 시험이 새로 넣은 방향이고, 이 갈래에서 반대쪽을 시험으로 끊었고, 지금 딱 그 방향만 남아 있을 때만
#define CLEAN_WHY L"시험 뒷정리"
static void clean_tests(void) {
  uint64_t h; int n = 0, m, done = 0;
  if (!cut_on || !tip || now_when % span == 0) return;  // 반기 첫 턴의 장부에는 섞지 않고 다음 턴에
  for (int k = 0; k < npast; k++) n += !book[past[k]].kind && is_test(&book[past[k]]);
  if (!n || !read_game(&h)) return;
  find_rulers(); read_book(); mark_people(); m = npast;
  for (int k = 0; k < m; k++) {
    Give g = book[past[k]]; int cut = 0, real = 0, rest;
    if (g.kind || !is_test(&g) || !(g.flag & 3) || people[g.a].status > 6 || people[g.b].status > 6) continue;
    for (int i = 0; i < nbook; i++) {
      const Give *e = &book[i];
      if (!on_chain(e->node)) continue;
      if (i < past[k]) real |= !e->kind && !is_test(e) && ((e->a == g.a && e->b == g.b) || (e->a == g.b && e->b == g.a));  // 진짜로 맺은 적이 있는 두 사람은 안 건드림
      else if (e->kind == 7 && e->when < now_when && same_give(&g, e) && wcscmp(e->why, CLEAN_WHY)) cut |= e->flag & 3;
    }
    rest = g.flag & 3 & ~cut;
    if (real || !cut || !rest || here(&g) != rest) continue;
    int from = rest == 1 ? g.a : g.b; uint16_t to = (uint16_t)(rest == 1 ? g.bid : g.aid), was[16], is[16];
    if (!read_cells(from, was) || !drop(from, 0, to, 0) || !act_line(g, 7, CLEAN_WHY, rest, g.score)) continue;
    int good = drop(from, 0, to, 1) && read_cells(from, is) && only_gone(was, is, to); char u[100], v[100];
    utf8(rest == 1 ? g.na : g.nb, u, sizeof u); utf8(rest == 1 ? g.nb : g.na, v, sizeof v); done++;
    note("시험 뒷정리 %s: %s -> %s", good ? "됨" : "실패", u, v);
    tell(L"[시험] 뒷정리%ls: 남은 %ls→%ls도 지움", good ? L"" : L" 실패", rest == 1 ? g.na : g.nb, rest == 1 ? g.nb : g.na);
  }
  if (done) { read_book(); mark_people(); stamp = 0; }
}
static void cut_tests(void) {  // 앞 턴에 넣은 시험 친애 중 조건이 맞는 것을 지워 봄. 반기 첫 턴에는 자동 생성이 이미 했음
  uint64_t h; int n = 0;
  if (!testing() || !cut_on) return;
  for (int k = 0; k < npast; k++) n += !book[past[k]].kind && is_test(&book[past[k]]) && book[past[k]].when < now_when;
  if (!n || !read_game(&h)) return;
  find_rulers(); judge(); cut_pairs(1); read_book(); mark_people();
  stamp = 0;  // 미리보기는 다시 계산
}
static void give_wish(void) {
  static wchar_t buf[256]; uint64_t h; int n = 0, self = 0, fake = 0;
  if (!testing() || !read_game(&h)) return;
  find_rulers(); read_book(); mark_people(); wcscpy(buf, wish);
  if (!cut_on) note("시험 친애: '친애 삭제'가 꺼져 있어 넣기만 하고 안 지움");
  for (wchar_t *p = buf, *next; p && *p && n < 10; p = next, n++) {
    next = wcschr(p, L','); if (next) *next++ = 0;
    wchar_t *dash = wcschr(p, L'-'), r[40]; int a, b; char u[200], z[160];
    if (!wcscmp(p, L"자동")) { self = 1; continue; }
    if (!wcscmp(p, L"배신")) { fake = 1; continue; }
    if (!dash) continue;
    utf8(p, u, sizeof u); *dash = 0;
    if (!find_people(p, &a, 1) || !find_people(dash + 1, &b, 1)) { if (!(wish_said >> n & 1)) { note("시험 친애: 이름을 못 찾음 '%s'", u); tell(L"[시험] %ls-%ls: 이름을 못 찾음", p, dash + 1); } wish_said |= 1 << n; continue; }
    if ((listed(people[a].like, people[b].id) && listed(people[b].like, people[a].id)) || test_cut(a, b)) continue;  // 이미 서로 친애거나 시험이 끝남
    if (put_test(a, b, TEST_WHY, L"") || wish_said >> n & 1) continue;
    wish_said |= 1 << n; why_not(a, b, r); utf8(r, z, sizeof z);
    tell(L"[시험] %ls↔%ls 못 넣음 (%ls)", p, dash + 1, r); note("시험 친애 못 넣음 '%s': %s", u, z);
  }
  int last = now_when % span == span - 1, want[4] = { !tested[0] || (last && !tested[3]), !tested[1], !tested[2], far_on && !tested[4] };
  if (self && cut_on && (want[0] || want[1] || want[2] || want[3])) {
    static int waited[4];
    judge();
    for (int k = 0; k < 4; k++) {
      int a = 0, b = 0, have_ = 0; wchar_t w[40];
      for (int i = 0; i < npast; i++) { const Give *g = &book[past[i]]; have_ |= !g->kind && !wcscmp(g->why, TEST_WHY) && fits(g->a, g->b, k); }
      if (!want[k] || have_) continue;
      if (!find_test(k, 1, &a, &b) && !find_test(k, 0, &a, &b)) { if (k % 3 == 0 && waited[k] != now_seed + 1) { waited[k] = now_seed + 1; tell(k ? L"[시험] 한 반기 내내 못 만난 두 사람이 아직 없음" : L"[시험] 전장에서 적과 마주친 사람이 아직 없음"); } continue; }
      _snwprintf(w, 39, L", 다음 턴에 끊김 (%ls)", test_name[k]); w[39] = 0; put_test(a, b, TEST_WHY, w);
    }
    if (want[1]) test_hint();
  }
  if (fake && cut_on && !tested[2]) {  // 실제 배신을 기다리지 않고: 적 세력의 두 사람을 골라 다음 턴에 한쪽이 배신한 것으로 침
    int a = 0, b = 0, waiting = 0, home, away_; wchar_t w[40], x[17];
    judge();
    for (int i = 0; i < npast; i++) { const Give *g = &book[past[i]]; waiting |= !g->kind && !wcscmp(g->why, FAKE_WHY) && here(g) == 3; }
    if (waiting) ;
    else if (!find_test(4, 1, &a, &b) && !find_test(4, 0, &a, &b)) { if (!(wish_said >> 30 & 1)) tell(L"[시험] 배신: 적 세력에 칸이 빈 사람이 없음"); wish_said |= 1 << 30; }
    else {
      fake_sides(&(Give){ .a = a, .b = b }, &home, &away_); name_of(away_, x);
      _snwprintf(w, 39, L", 다음 턴에 배신한 셈 (%ls)", x); w[39] = 0; put_test(a, b, FAKE_WHY, w);
    }
  }
  stamp = 0;
}

// ---- 속도 재기: 우리 코드가 쓴 시간(늘 셈)과, 3초씩 번갈아 쉬며 켰을 때와 껐을 때의 초당 화면 수 ----
#define LAPS 22  // 한 바퀴 3초. 처음 두 바퀴는 버림. 홀수 바퀴가 쉬는 차례
static double lap_sec = 3;
static struct { int64_t from, last; int lap, n; double fps[LAPS]; } race;
static struct { int64_t last, spent, worst, span; int n, when; } load_;
static wchar_t race_told[NEWS_LEN + 1];  // 기록 창에 알릴 결과
static int64_t ticks(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
static int race_when;  // 잰 턴. 끝나면 다음 턴부터 다시 잼
static void race_reset(void) { memset(&race, 0, sizeof race); }
static int race_done(void) { return race.lap >= LAPS; }
static int by_size(const void *x, const void *y) { double a = *(const double *)x, b = *(const double *)y; return (a > b) - (a < b); }
static void race_step(int64_t now, int rested, int still, double hz) {
  if (!speed_on || race.lap >= LAPS) return;
  if (!race.from || now - race.last > hz * 0.3 || !still || (race.lap & 1) != rested) { race.from = race.last = now; race.n = 0; return; }  // 끊기면 이 바퀴는 처음부터
  race.last = now; race.n++;
  if (now - race.from < hz * lap_sec) return;
  race.fps[race.lap++] = race.n * hz / (double)(now - race.from); race.from = 0;
  if (race.lap < LAPS) return;
  double v[2][LAPS / 2], sum[2], us = load_.n ? load_.spent * 1e6 / hz / load_.n : 0; char u[300] = ""; size_t len = 0; int m = (LAPS - 2) / 2;
  for (int i = 2; i < LAPS; i++) { v[i & 1][(i - 2) / 2] = race.fps[i]; if (len < 280) len += (size_t)snprintf(u + len, sizeof u - len, " %s%.1f", i & 1 ? "쉼" : "켬", race.fps[i]); }
  for (int k = 0; k < 2; k++) { qsort(v[k], m, sizeof(double), by_size); sum[k] = (v[k][(m - 1) / 2] + v[k][m / 2]) / 2; }  // 가운데 값: 잠깐 튄 바퀴에 안 흔들리게
  race_when = now_when;
  note("속도 재기 끝: 켬 %.2f, 쉼 %.2f fps. 우리 코드는 화면마다 평균 %.1f us. 바퀴별%s", sum[0], sum[1], us, u);
  _snwprintf(race_told, NEWS_LEN, L"[속도] 모드 켬 %.1f / 쉼 %.1f fps, 화면당 %.3fms", sum[0], sum[1], us / 1000); race_told[NEWS_LEN] = 0;
  _snwprintf(race_last, 99, L"속도 재기 결과:  모드를 켰을 때 %.1f fps,  쉴 때 %.1f fps  (모드가 쓰는 시간은 화면마다 %.3fms)", sum[0], sum[1], us / 1000); race_last[99] = 0;
}
static void clock_frame(int64_t t0, int64_t t1, int rested, int still) {  // 매 화면 끝에. 턴이 바뀌면 로그에 한 줄
  static double hz; if (hz <= 0) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); hz = (double)f.QuadPart; }
  if (!rested) { load_.spent += t1 - t0; load_.n++; if (t1 - t0 > load_.worst) load_.worst = t1 - t0; }
  if (load_.last && t1 - load_.last < hz * 0.3) load_.span += t1 - load_.last;
  load_.last = t1;
  race_step(t1, rested, still, hz);
  if (load_.when == now_when) return;
  if (speed_on && load_.span > hz) note("속도: 지난 턴부터 전략 화면 %.0f초 %d번, 우리 코드 평균 %.1f us, 가장 오래 %.1f ms, 전체 시간의 %.3f%%", load_.span / hz, load_.n, load_.spent * 1e6 / hz / load_.n, load_.worst * 1e3 / hz, load_.spent * 100.0 / load_.span);
  int64_t last = load_.last; memset(&load_, 0, sizeof load_); load_.last = last; load_.when = now_when;
}

// ---- 자동 생성 결과 창의 차례: 이벤트와 보고가 다 끝나고 전략 화면이 잠깐 조용할 때 맨 나중에 연다 ----
#define MAX_AGAIN 2
static int due = -1;    // 결과를 보여줘야 할 순, 없으면 -1
static int shown = -1;  // 지금 저절로 열려 있는 결과의 순. 사용자가 닫으면 -1
static int cuts;        // 이번 결과가 끊긴 횟수
static int calm(int quiet, uint64_t t) {  // 매 화면 부른다. 조용한 채로 calm_sec 가 지났나
  static uint64_t from, last;
  if (!quiet || t - last > 500) from = t;  // 화면 갱신이 끊긴 것도 다른 일이 있었던 것으로 봄
  last = t;
  return quiet && t - from >= (uint64_t)(calm_sec * 1000);
}
static void cut_off(void) {  // 확인을 안 눌렀는데 창을 닫아야 함: 돌아오면 다시 연다
  if (shown < 0) return;
  if (++cuts <= MAX_AGAIN) { due = shown; note("결과 창이 끊김 %d번째: 조용해지면 다시 엶", cuts); }
  else note("결과 창이 %d번 끊겨 그만 엶 (단축키로 볼 수 있음)", cuts);
  shown = -1;
}
static int our_news(int half) {  // 결과 창에 보여줄 우리 것이 있나
  for (int k = 0; k < npast; k++) if (book[past[k]].mine && half_of(&book[past[k]]) == half) return 1;
  for (int i = 0; i < nact; i++) if (book[act[i]].kind >= 7 && book[act[i]].mine && half_of(&book[act[i]]) == half) return 1;
  return 0;
}
static int due_valid(int when) {  // 다른 세이브를 불러왔거나 반기가 지났으면 보여주지 않는다
  int half = half_of(&(Give){ .when = when });
  return auto_show && half == half_of(&(Give){ .when = now_when }) && (our_news(half) || cards_open());
}

// ---- 단추를 눌렀을 때 게임이 부르는 묶음. 여기서는 표시만 하고 처리는 다음 화면 갱신에서 ----
static void *fn_copy(Fn *f, Fn *where) { where->vt = f->vt; where->action = f->action; return where; }
static void fn_call(Fn *f) { pending = (int)f->action; }
static const void *fn_type(Fn *f) { static const void *none[4]; (void)f; return none; }
static void fn_delete(Fn *f, int heap) { (void)f; (void)heap; }
static void *fn_target(Fn *f) { return &f->action; }
static const void *fn_vt[6] = { (void *)fn_copy, (void *)fn_copy, (void *)fn_call, (void *)fn_type, (void *)fn_delete, (void *)fn_target };

static void put(int i, int type, int x, int y, int w, int h, const wchar_t *s) {
  Desc d = { type, x, y, w, h, 0, 0, 0, s, 0 };
  desc[i] = d;
}
static const wchar_t *title_mark = L"";
static char mute[BUTTONS];  // 눌러도 할 일이 없는 단추: 1 더 볼 발표가 없음(흐리게), 2 지금 보는 쪽(금줄)
static void fill(void) {
  static const short at[BUTTONS][2] = { { 70, 120 }, { 198, 120 }, { WIN_W - 190, 120 }, { WIN_W / 2 - 160, 130 }, { WIN_W / 2 - 22, 130 }, { WIN_W - 370, 172 } };  // 왼쪽 둘, 오른쪽 둘, 그 가운데 둘
  static wchar_t card_btn[32]; wchar_t pg[24] = L"", when[30] = {0}; int like = 0, hate = 0;
  layout();
  if (pages > 1) _snwprintf(pg, 23, L"  (%d/%d)", page + 1, pages);
  if (period >= 0) {
    for (int k = 0; k < npast; k++) { const Give *g = &book[past[k]]; if (shown_past(g)) { if (g->kind) hate++; else like++; } }
    month_name(period, when);
  } else {
    for (int i = 0; have && i < res.npick; i++) if (pick_here(&res.pick[i])) { if (res.pick[i].kind) hate++; else like++; }
    _snwprintf(when, 29, L"%d년 %d월", year, month);
  }
  title_mark = period < 0 ? L"[ 미리보기 ]" : L"[ 친애·혐오 ]"; const wchar_t *what = look == 3 ? L"" : title_mark, *gap = look == 3 ? L"" : L"  ";  // 새 모양은 표시를 따로, 더 크게 놓음
  if (period >= 0 && seek_period(1 << 28, -1) < 0) _snwprintf(title, 199, L"%ls%ls아직 발표가 없습니다", what, gap);
  else _snwprintf(title, 199, L"%ls%ls%ls · %ls,  친애 %d  혐오 %d%ls", what, gap, side ? L"타세력" : L"자세력", when, like, hate, pg);
  put(0, 8, 0, 0, WIN_W, WIN_H, L"");
  put(1, 2, 0, 0, WIN_W, WIN_H, NULL); desc[1].id = BG_ID;
  put(TITLE, 1, 60, 40, WIN_W - 120, 56, title);

  for (int r = 0; r < ROWS; r++) {
    wchar_t *l = text[r * 2], *rt = text[r * 2 + 1]; int n = page * ROWS + r, y = ROW_Y + r * ROW_GAP, one = 0;
    l[0] = 0; rt[0] = 0; memset(&trio[r * 2], 0, 2 * sizeof *trio); is_head[r * 2] = 0;
    if (n < nrow) {
      Row w = rows[n];
      if (w.head >= 0 || w.head == HEAD_OURS) { head_text(l, &w); is_head[r * 2] = one = 1; }
      else if (w.head == ROW_SAY) { say_text(l); one = 1; }
      else if (w.head == ROW_BOOK) { past_text(w.a, r * 2); if (w.b >= 0) past_text(w.b, r * 2 + 1); }
      else if (w.head == ROW_PICK) { row_text(w.a, r * 2); if (w.b >= 0) row_text(w.b, r * 2 + 1); }
    }
    put(CELL0 + r * 2, 1, 60, y, one ? WIN_W - 120 : WIN_W / 2 - 65, ROW_H, l);
    put(CELL0 + 1 + r * 2, 1, WIN_W / 2 + 5, y, one ? 10 : WIN_W / 2 - 65, ROW_H, rt);
  }

  const wchar_t *name[BUTTONS] = { L"이전", period < 0 ? L"다시 뽑기" : L"다음", L"닫기", L"자세력", L"타세력", card_btn };
  _snwprintf(card_btn, 31, card_held > 0 ? L"인연첩^05 %d^00/%d" : L"인연첩^07~8~ %d^00/%d", card_held, card_max);  // 남은 장/한도. 앞 숫자만 연두, 0이면 회색
  for (int i = 0; i < BUTTONS; i++) put(FIRST_BTN + i, 5, at[i][0], WIN_H - 108, at[i][1], 66, name[i]);
  if (!card_give || look != 3) put(FIRST_BTN + A_CARD - 1, 1, 0, 0, 10, 10, L"");
  mute[A_OLDER - 1] = seek_period(period < 0 ? 1 << 28 : period, -1) < 0;
  mute[A_NEWER - 1] = period >= 0 && !preview_on && seek_period(period, 1) < 0;
  mute[A_OURS - 1] = side ? 0 : 2; mute[A_OTHERS - 1] = side ? 2 : 0;
  if (pages > 1) {
    int bar = (ROWS - 1) * ROW_GAP + ROW_H, th = bar / pages < 30 ? 30 : bar / pages;
    put(BAR, 2, WIN_W - 42, ROW_Y, 12, bar, NULL); desc[BAR].id = BAR_ID;
    put(BAR + 1, 2, WIN_W - 42, ROW_Y + (bar - th) * page / (pages - 1), 12, th, NULL); desc[BAR + 1].id = THUMB_ID;
  } else { put(BAR, 1, 0, 0, 10, 10, L""); put(BAR + 1, 1, 0, 0, 10, 10, L""); }  // 쪽이 하나면 자리만 채움
}

// ---- 글 칸의 글씨 크기와 정렬. 예상한 글자 노드가 아니면 건드리지 않는다 ----
static void dump_format(BYTE *node, const char *when) {  // 다음 판에서 기본 크기를 알아내기 위한 기록
  void *fmt = ((void *(*)(void *, int))(*(void ***)node)[0x80 / 8])(node, 0);
  uint8_t b[0x70]; char hex[0x70 * 2 + 1];
  if (!rd((uintptr_t)fmt, b, sizeof b)) return;
  for (int i = 0; i < 0x70; i++) sprintf(hex + i * 2, "%02X", b[i]);
  note("글 형식(%s) %s", when, hex);
}
static void style_text(BYTE *p) {
  static int dumped;
  uintptr_t nodes = rq((uintptr_t)p + 0x138);
  int done = 0;
  for (int i = TITLE; i < COUNT; i++) {
    if (desc[i].type != 1 || !desc[i].text[0]) continue;
    BYTE *node = (BYTE *)rq(nodes + i * 8);
    uint8_t kind = 0;
    if (!node || !rd((uintptr_t)node + 0x112, &kind, 1) || kind != 2 || rq((uintptr_t)node) != base + RVA_TEXT_VT) {
      static int told;
      if (!told) { told = 1; note("글 칸 %d 가 예상과 다름 (종류 %d, 표 %llX): 글씨는 그대로", i, kind, (unsigned long long)(node ? rq((uintptr_t)node) - base : 0)); }
      continue;
    }
    int row = i >= CELL0 && i < CELL0 + ROWS * 2;
    if (!dumped) dump_format(node, "전");
    ((void (*)(void *, int))(base + RVA_FONT))(node, i == TITLE ? title_size : row && is_head[i - CELL0] ? head_size : body_size);
    ((void (*)(void *, int))(base + RVA_ALIGN))(node, 4);
    ((void (*)(void *, const wchar_t *))(base + RVA_TEXT))(node, desc[i].text);
    if (row && !is_head[i - CELL0]) ((void (*)(void *, int))(base + RVA_COLOR))(node, INK_GREY);  // 괄호 글씨 색
    if (!dumped) { dump_format(node, "후"); dumped = 1; }
    done++;
  }
  note("글씨 크기 제목 %d 본문 %d, 적용 %d칸", title_size, body_size, done);
}

static void vcall0(void *o, int slot) { ((void (*)(void *))(*(void ***)o)[slot])(o); }

static BYTE *new_pane(void) {
  BYTE *p = ((Alloc)(base + RVA_ALLOC))(0x178);
  if (!p) { note("자리를 못 얻음"); return NULL; }
  memset(p, 0, 0x178);
  ((Ctor)(base + RVA_UICTOR))(p);
  *(uintptr_t *)p = base + RVA_PANE_VT;
  ((Ctor)(base + RVA_TBLCTOR))(p + 0x130);
  return p;
}
static void on_click(void *c, int act) {
  Fn f = { fn_vt, (uintptr_t)act, {0}, 0 };
  f.self = &f;
  ((OnClick)(base + RVA_ONCLICK))(c, 0x7FFFFFFE, &f);
}

static int style_ok(void);
static int open_styled(void);
static void read_face(void);
static void open_window(int reroll) {
  if (pane) return;
  if (look == 3 && !style_ok()) { look = 0; note("새 창 모양의 재료가 예상과 달라 옛 모양으로 엶"); }
  uint64_t h;
  if (!read_game(&h)) {  // 빈 창을 열지 않고, 까닭은 로그에
    static int told; if (told < 10) { told++; note("창을 안 엶: %s", cannot_read == 1 ? "게임 자료가 아직 준비 안 됨" : "무장표를 못 읽음"); }
    return;
  }
  if (period == PREVIEW) prepare(reroll);
  read_book(); mark_people(); find_rulers(); find_cards(); find_foes(); read_face();
  if (period == LATEST) { period = seek_period(1 << 28, -1); if (period < 0) period = 0; }  // 발표가 아직 없으면 0: 첫 발표가 언제인지 알림
  if (look != 3 || !card_give) card_view = 0;
  fill();
  note("열기 1/4: 창 자리 만들기 (쪽 %d/%d, 편 %d)", page + 1, pages, side);
  if (look == 3) { open_styled(); return; }
  BYTE *p = new_pane();
  if (!p) return;
  note("열기 2/4: 조립");
  uint64_t r = ((Build)(base + RVA_BUILD))(p, (1920 - WIN_W) / 2, (1080 - WIN_H) / 2, WIN_W, WIN_H, NULL, desc, COUNT);
  note("조립 결과 %u, 칸 수 %d (기대 %d)", (unsigned)r, *(int *)(p + 0x140), COUNT);
  style_text(p);
  note("열기 3/4: 단추 연결");
  for (int i = 0; i < BUTTONS; i++) {
    if (desc[FIRST_BTN + i].type != 5) continue;
    void *c = ((Control)(base + RVA_CONTROL))(p + 0x130, FIRST_BTN + i);
    if (!c) { note("단추 %d 를 못 찾음", i + 1); continue; }
    on_click(c, A_OLDER + i);
  }
  note("열기 4/4: 화면에 등록 (층 %d)", *(int *)(p + 0x14));
  vcall0(p, 7);
  pane = p;
  note("열림");
}

static void close_window(const char *why) {
  if (!pane) return;
  BYTE *p = pane; pane = 0; pending = A_NONE;
  note("닫기 시작: %s", why);
  void *mgr = *(void **)((BYTE *)((App)(base + RVA_APP))() + 0x210);
  note("닫기 1/3: 등록 해제");
  vcall0(p, 8);
  note("닫기 2/3: 정리");
  ((void (*)(void *, void *))(*(void ***)p)[5])(p, mgr);
  note("닫기 3/3: 해제");
  ((void (*)(void *, unsigned))(*(void ***)p)[0])(p, 1);
  note("닫힘");
}

// ---- 지금 창('먹과 금'): 글, 단색 판, 게임 표준 단추를 pieces 에 늘어놓고 한 번에 만든 뒤 dress 대로 색과 크기를 입힌다 ----
#define SKIN_SLOTS 16
static const void *skin_table[2][SKIN_SLOTS + 1];  // 맨 앞 칸은 원래 표의 바로 앞 값(종류 정보)
#define skins(off) (skin_table[off] + 1)  // 우리 단추에만 끼우는 모양표: 0 보통, 1 할 일이 없어 흐림
typedef struct { uint32_t top, bottom; short size, align; int off, act; } Dress;  // 만든 뒤에 할 일. act 가 있으면 단추
static Desc pieces[250]; static Dress dress[250]; static wchar_t part_word[120][100]; static int nparts, nwords;
#define PLATE_ID 0x20D  // 이 그림의 가운데 한 점을 판 전체에 펴 바르면 고른 단색이 됨
static uint32_t hue(uint32_t rgb) {  // 화면색 0xRRGGBB -> 게임이 받는 선형값 0xAABBGGRR (0.34 사진으로 확인)
  uint32_t out = 0xFF000000u;
  for (int i = 0; i < 3; i++) { double c = (rgb >> (16 - i * 8) & 255) / 255.0; out |= (uint32_t)((c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4)) * 255 + 0.5) << i * 8; }
  return out;
}

static BYTE *node_of(const BYTE *p, int i) { return i >= 0 && i < *(int *)(p + 0x140) ? (BYTE *)rq(rq((uintptr_t)p + 0x138) + i * 8) : NULL; }
static void ink(BYTE *node, uint32_t top, uint32_t bottom) {
  uint32_t c[12] = { top, top, bottom, bottom }; uint8_t kind = 0;
  uintptr_t vt = node ? rq((uintptr_t)node) : 0;
  if (vt < base || vt >= base + EXP_SIZE || !rd((uintptr_t)node + 0x112, &kind, 1)) return;
  if (kind == 2) ((void (*)(void *, const uint32_t *))(base + RVA_INK))(node, c);
  else for (int k = 0; k < 4; k++) ((void (*)(void *, int, uint32_t, int))(*(void ***)node)[0x20 / 8])(node, k, c[k], 0);  // RVA_INK 이 하는 일과 같음. 끝의 0은 겹이 있는 노드용
}
static int solid(BYTE *node) {
  if (!node || rq((uintptr_t)node) != base + RVA_IMAGE_VT) return 0;
  for (int k = 0; k < 4; k++) { float at[2] = { .5f, .5f }; ((void (*)(void *, int, int, float *, int))(*(void ***)node)[0x48 / 8])(node, 0, k, at, 0); }  // at 은 게임이 고쳐 씀
  return 1;
}
static int make_room(const BYTE *p, int need) {  // 장면 노드를 need 개 더 만들 자리. 한도를 읽어 보고 모자라면 늘린 뒤 다시 읽는다
  uintptr_t list = rq(rq((uintptr_t)p + 0x98) + 0x10); uint16_t cap = 0, n = 0, now = 0; uint32_t locked = 1;
  if (!list) return 0;
  list += 0x18;
  if (rq(list) != base + RVA_LIST_VT || !rd(list + 0x80, &cap, 2) || !rd(list + 0x82, &n, 2) || !rd(list + 0x90, &locked, 4)) return 0;
  if (cap < n + need && !(locked & 1)) ((void (*)(uintptr_t, uint64_t))(*(void ***)list)[0x60 / 8])(list, (uint64_t)(n + need - cap));
  rd(list + 0x80, &now, 2);
  note("장면 자리: 한도 %d, 쓴 것 %d, 필요 %d -> 한도 %d", cap, n, need, now);
  return now >= n + need;
}

static void btn_look(void *skin, BYTE *c, int k) {  // k: RVA_SKINS 의 몇 번째 모습
  ((void (*)(void *, void *, uintptr_t, int))(*(void ***)skin)[0x70 / 8])(skin, c, rq(base + RVA_SKINS + k * 8), 1);
}
static void btn_word(BYTE *c, uint32_t top, uint32_t bottom) {
  BYTE *in = ((Control)(base + RVA_CONTROL))(c + 0x130, 0x10); int kind = 0;
  ink(node_of(c, 0x10), top, bottom);
  if (in && rd(rq((uintptr_t)c + 0x130) + 0x10 * 0x30, &kind, 4) && kind == 9) ink((BYTE *)rq((uintptr_t)in + 0x130), top, bottom);
}
static void btn_draw(void *skin, BYTE *c, int state) {  // 0 평소, 1 마우스 올림, 2 누름
  if (!c) return;
  if (*(void **)skin == (void *)skins(1)) { btn_look(skin, c, 4); btn_word(c, hue(0x6E675C), hue(0x6E675C)); return; }
  btn_look(skin, c, state == 1 ? 5 : 4);
  btn_word(c, state == 1 ? hue(0xFFF6D8) : hue(0xECD9A6), state == 1 ? hue(0xFFE9A8) : state ? hue(0xA88A52) : hue(0xECD9A6));
}
static void btn_rest(void *skin, BYTE *c) { btn_draw(skin, c, 0); }
static void btn_over(void *skin, BYTE *c) { btn_draw(skin, c, 1); }
static void btn_push(void *skin, BYTE *c) { btn_draw(skin, c, 2); }

static int style_ok(void) {  // 표와 이름이 아는 것과 같을 때만 쓴다
  static const struct { unsigned at, fn; } want[] = {
    { RVA_IMAGE_VT + 0x20, 0xB1A760 }, { RVA_IMAGE_VT + 0x48, 0xB1A870 }, { RVA_LIST_VT + 0x60, 0xAE98C0 }, { RVA_BTN_VT + 0x188, 0x851E90 }, { RVA_BTN_VT + 0x1D8, 0x85ECF0 },
    { RVA_SKIN_VT, 0x7C4CB0 }, { RVA_SKIN_VT + 0x10, 0x85EC70 }, { RVA_SKIN_VT + 0x28, 0x85D7E0 }, { RVA_SKIN_VT + 0x30, 0x85B470 }, { RVA_SKIN_VT + 0x38, 0x85E170 }, { RVA_SKIN_VT + 0x70, 0x8586A0 } };
  static const char *names[6] = { "0_normal", "1_focus", "1_focus_PS4", "2_push", "3_disable", "4_disable_focus" };
  for (int i = 0; i < (int)(sizeof want / sizeof *want); i++) if (rq(base + want[i].at) != base + want[i].fn) { note("창 재료의 함수표가 예상과 다름 (%X)", want[i].at); return 0; }
  for (int i = 0; i < 6; i++) { char s[16] = ""; if (!rd(rq(base + RVA_SKINS + i * 8), s, 16) || strncmp(s, names[i], 16)) { note("단추 모습 이름이 예상과 다름 (%d)", i); return 0; } }
  for (int k = 0; k < 2; k++) {
    for (int i = -1; i < SKIN_SLOTS; i++) skins(k)[i] = (void *)rq(base + RVA_SKIN_VT + i * 8);
    skins(k)[5] = (void *)btn_rest; skins(k)[6] = (void *)btn_over; skins(k)[7] = (void *)btn_push;
  }
  return 1;
}

static Dress *lay(int type, int id, int x, int y, int w, int h, const wchar_t *s) {
  static Dress spare;
  if (nparts >= 250) { memset(&spare, 0, sizeof spare); return &spare; }
  Desc d = { type, x, y, w, h, 0, id, 0, s, 0 };
  pieces[nparts] = d; memset(&dress[nparts], 0, sizeof *dress);
  return &dress[nparts++];
}
static void slab(int x, int y, int w, int h, uint32_t top, uint32_t bottom) {  // 단색 판 (위 색, 아래 색)
  Dress *d = lay(2, PLATE_ID, x, y, w, h, NULL); d->top = hue(top); d->bottom = hue(bottom);
}
static Dress *line_at(int x, int y, int w, int h, int size, uint32_t top, uint32_t bottom, const wchar_t *s) {  // s 는 창이 열릴 때까지 남아 있는 글. 가운데 맞춤, 바꾸려면 ->align = 3 왼쪽, 5 오른쪽
  Dress *d = lay(1, 0, x, y, w, h, s); d->size = (short)size; d->align = 4; d->top = hue(top); d->bottom = hue(bottom);
  return d;
}
static Dress *word(int x, int y, int w, int h, int size, uint32_t top, uint32_t bottom, const wchar_t *form, ...) {
  static Dress spare; if (nwords >= 120) return &spare;
  wchar_t *s = part_word[nwords++]; va_list a; va_start(a, form); _vsnwprintf(s, 99, form, a); va_end(a); s[99] = 0;
  return line_at(x, y, w, h, size, top, bottom, s);
}
static void new_btn(int off, int x, int y, int w, int act, const wchar_t *s) {  // 게임 표준 단추. off: 할 일이 없어 흐림. 뒤의 금색 판은 단추 그림 둘레의 빈틈만큼 줄여 1칸만 보이게
  uint32_t gold = off ? 0x57503F : 0xA88A52; slab(x + 5, y + 3, w - 10, 45, gold, gold);
  Dress *d = lay(1, 0, x, y, w, 50, L""); d->act = act; d->off = off; pieces[nparts - 1].pad2 = (uintptr_t)s;
}

static void frame_of(int m, int t, uint32_t a, uint32_t b) {
  slab(m, m, WIN_W - m * 2, t, a, a); slab(m, WIN_H - m - t, WIN_W - m * 2, t, b, b);
  slab(m, m, t, WIN_H - m * 2, a, b); slab(WIN_W - m - t, m, t, WIN_H - m * 2, a, b);
}
// 글 폭: 글씨 크기의 몇 %인지. 글꼴마다 달라서(0.61까지는 한 글꼴의 값만 알아, 한글이 넓은 글꼴에서 제목이 두 줄로 꺾였다) 창을 열 때 이 게임의 글꼴로 잰다
enum { F_HAN, F_GAP, F_DIGIT, F_SIGN };  // 한글, 빈칸, 숫자와 괄호, 가운뎃점과 화살표
static const int face_known[4] = { 84, 50, 44, 100 };  // 0.39 사진 네 장에서 잰 값. 창의 자리는 이 폭으로 다듬었음
static int face[4] = { 84, 50, 44, 100 };
static int in_game(uintptr_t a) { return a >= base && a < base + EXP_SIZE; }
static void *font_set(void) {  // 게임이 글씨 크기를 정할 때(RVA_FONT) 글꼴을 찾는 길을 그대로 따라감. 하나라도 이상하면 0
  uintptr_t o = rq(rq((uintptr_t)((App)(base + RVA_APP))() + 0x210) + 0x50), table = o ? rq(o) : 0, get = in_game(table) ? rq(table + 0x100) : 0;
  uintptr_t at = in_game(get) ? (uintptr_t)((void *(*)(uintptr_t, int))get)(o, 0) : 0, font = at ? rq(at + 0x228) : 0;
  return font && rq(rq(font + 0x100) + 0x18) ? (void *)font : NULL;
}
static void read_face(void) {
  static const wchar_t *const sample[4] = { L"가을혐휘", L" ", L"0123456789", L"\u00B7\u2192\u2190\u2194" }; static int told[4] = { -1 };
  int w[4] = { 0 }, got[4] = { 0 }, near_ = 1; void *font = font_set();
  for (int k = 0; font && k < 4; k++) for (const wchar_t *s = sample[k]; *s; s++) {  // 가장 넓은 글자
    wchar_t one[2] = { *s, 0 }; int box[2] = { 0, 0 };
    ((Measure)(base + RVA_MEASURE))(font, box, one, 0, 1.0f, 1.0f, 0, 0); if (box[0] > w[k]) w[k] = box[0];
  }
  for (int k = 0; k < 4 && w[F_GAP] > 0 && w[F_GAP] < 1000; k++) { got[k] = (w[k] * 50 + w[F_GAP] / 2) / w[F_GAP]; if (abs(got[k] - face_known[k]) > 4) near_ = 0; }
  int sane = got[F_HAN] >= 50 && got[F_HAN] <= 130 && got[F_DIGIT] >= 25 && got[F_DIGIT] <= 100 && got[F_SIGN] >= 25 && got[F_SIGN] <= 200;
  memcpy(face, sane && !near_ ? got : face_known, sizeof face);  // 아는 글꼴과 거의 같으면 자리가 한 칸도 안 달라지게 아는 값 그대로
  if (!memcmp(told, got, sizeof got)) return;
  memcpy(told, got, sizeof told);
  static int lines; if (lines++ < 10) note(sane ? "글꼴 폭: 한글 %d%%, 숫자 %d%%, 화살표 %d%% (%s)" : "글꼴 폭을 못 잼: 한글 %d, 숫자 %d, 화살표 %d (%s)", got[F_HAN], got[F_DIGIT], got[F_SIGN], sane && !near_ ? "이 폭에 맞춰 놓음" : "아는 폭 그대로 씀");
}
static int text_w(const wchar_t *s, int size) {  // 이 게임 글꼴의 글 폭. 색 코드는 폭이 없음
  int w = 0;
  for (; *s; s++) {
    if (*s == L'^' && !wcsncmp(s, L"^07~", 4)) { s += 4; while (*s && *s != L'~') s++; if (!*s) break; }
    else if (*s == L'^' && s[1] && s[2]) s += 2;
    else w += face[*s == 0xB7 || (*s >= 0x2190 && *s < 0x2200) ? F_SIGN : *s >= 0x1100 ? F_HAN : *s == L' ' ? F_GAP : F_DIGIT];
  }
  return (w * size + 99) / 100;
}
#define WIDER(n) (face[F_HAN] > face_known[F_HAN] ? (face[F_HAN] - face_known[F_HAN]) * (n) / 100 : 0)  // 한글이 아는 글꼴보다 넓을 때 더 둘 자리. n: 글자 수 x 글씨 크기
static int one_line(const wchar_t *s, int size, int room_) { while (size > 12 && text_w(s, size) + 18 > room_) size--; return size; }  // 한 줄에 들어가는 글씨 크기. 게임은 글이 칸보다 10칸쯤 짧아도 두 줄로 꺾는다(0.40 사진)
static Dress *left_at(int x, int y, int h, int size, uint32_t top, uint32_t bottom, const wchar_t *s, int end) {  // 왼쪽 맞춤 글. 칸은 넉넉히, 적어도 end 까지: 폭을 잘못 알아도 안 꺾이게
  int w = text_w(s, size) + 40; if (x + w < end) w = end - x;
  Dress *d = line_at(x, y, x + w > WIN_W ? WIN_W - x : w, h, size, top, bottom, s); d->align = 3; return d;
}
#define LEGEND_GAP 62  // 설명글 넷 사이의 틈
static void legend(void) {  // 단추 아래 설명글 넷. 자세력, 타세력, 인연첩 어디서나 같은 글을 같은 자리에. 색은 목록의 이름과 똑같이 하려고 토막마다 칸을 나눔
  const wchar_t *s[5] = { BLUE L"파란 이름^00 정예 (친애 몫을 더 많이 차지)", L"빨간 줄", L"혐오", show_score ? L"(이유와 점수)" : L"(이유)", L"마우스 휠: 쪽 넘김" };
  static const char gap[5] = { 0, LEGEND_GAP, 8, LEGEND_GAP, LEGEND_GAP }; int x, size = foot_size + 1;
  do { size--; x = WIN_W; for (int i = 0; i < 5; i++) x -= gap[i] + text_w(s[i], size); } while (x < 120 && size > 12);  // 한 줄에 다 들어갈 때까지 줄임
  x /= 2;
  for (int i = 0; i < 5; i++) { x += gap[i]; uint32_t c = i == 1 ? 0xFF3A2A : 0xAAA59C; left_at(x, BTN_Y + 85 - (size + 6) / 2, size + 6, size, c, c, s[i], WIN_W - 60); x += text_w(s[i], size); }
}
#define C_LAP 0xE3D6B4
static void chrome(int bar, int at) {  // 틀과 줄, 단추 밑 설명글. bar: 막대 조각 길이(0이면 막대 없음), at: 그 자리
  static const short knot[6][4] = { { 0, 0, 24, 2 }, { 0, 0, 2, 24 }, { 0, 22, 17, 2 }, { 15, 7, 2, 17 }, { 7, 7, 10, 2 }, { 7, 7, 2, 10 } };
  slab(0, 0, WIN_W, WIN_H, 0x4F4944, 0x403B37); slab(38, 38, WIN_W - 76, WIN_H - 76, 0x211E1C, 0x211E1C);
  frame_of(0, 4, 0xEFE2BF, 0xA88A52); frame_of(38, 2, 0xC9B27F, 0x94794A);
  for (int k = 0; k < 4; k++) for (int i = 0; i < 6; i++) {
    const short *a = knot[i]; slab(k & 1 ? WIN_W - 9 - a[0] - a[2] : 9 + a[0], k & 2 ? WIN_H - 9 - a[1] - a[3] : 9 + a[1], a[2], a[3], 0xBDA673, 0xBDA673); }
  slab(60, LIST_Y - 14, WIN_W - 120, 2, 0xC9B27F, 0x94794A); slab(60, FOOT_Y, WIN_W - 120, 1, 0x94794A, 0x94794A); slab(60, BTN_Y + 66, WIN_W - 120, 1, 0x57503F, 0x57503F);
  if (bar) { slab(BAR_X, LIST_Y, 10, LIST_H, 0x14110F, 0x14110F); slab(BAR_X, LIST_Y + at, 10, bar, 0xBDA673, 0xBDA673); }
  legend();
  if (!speed_on) return;  // '속도 재기'를 켰을 때만, 맨 아래 테두리 안에
  if (race_last[0]) line_at(60, WIN_H - 34, WIN_W - 120, 28, one_line(race_last, 18, WIN_W - 120), C_LAP, C_LAP, race_last);
  else word(60, WIN_H - 34, WIN_W - 120, 28, 18, C_LAP, C_LAP, L"속도 재는 중 (%d/%d).  창을 닫고 전략 화면을 1분쯤 그대로 두면 여기에 결과가 나옵니다", race.lap, LAPS);
}
static int build_pane(void) {  // 늘어놓은 것을 한 창으로
  int made = 0, want = 0;
  BYTE *p = new_pane();
  if (!p) return 0;
  ((Build)(base + RVA_BUILD))(p, (1920 - WIN_W) / 2, (1080 - WIN_H) / 2, WIN_W, WIN_H, NULL, NULL, 0);
  if (make_room(p, nparts + 4)) ((void (*)(void *, const Desc *, int, void *))(base + RVA_FILL))(p + 0x130, pieces, nparts, p);
  else { note("장면 자리를 못 늘림: 빈 채로 닫고 옛 모양으로 다시 엶"); nparts = 0; look = 0; pending = A_AGAIN; }
  char gone[200] = ""; int at = 0;
  for (int i = 0; i < nparts; i++) {
    const Dress *d = &dress[i]; BYTE *n = node_of(p, i);
    if (d->act || !n) continue;
    if (pieces[i].type == 2) {
      uint32_t flag = 0; rd((uintptr_t)n + 0x104, &flag, 4);
      if (flag & 0x40 && at < 180) at += sprintf(gone + at, " %03X", pieces[i].id);  // 게임에 없는 그림은 게임이 스스로 숨김
      if (!solid(n)) note("%d번 칸이 그림 노드가 아님", i);
      ink(n, d->top, d->bottom);
    } else {
      uint8_t kind = 0;
      if (rq((uintptr_t)n) != base + RVA_TEXT_VT || !rd((uintptr_t)n + 0x112, &kind, 1) || kind != 2) { note("%d번 칸이 글 노드가 아님", i); continue; }
      ((void (*)(void *, int))(base + RVA_FONT))(n, d->size);
      ((void (*)(void *, int))(base + RVA_ALIGN))(n, d->align);
      ((void (*)(void *, const wchar_t *))(base + RVA_TEXT))(n, pieces[i].text);
      ink(n, d->top, d->bottom);
    }
  }
  note("없는 그림:%s", at ? gone : " 없음");
  for (int i = 0; i < nparts; i++) {
    const Dress *d = &dress[i];
    if (!d->act) continue;
    want++;
    BYTE *c = ((void *(*)(void *, int, int, int, int, int))(base + RVA_BUTTON))(p + 0x130, i, 3, 0, 1, 0);
    if (!c || rq((uintptr_t)c) != base + RVA_BTN_VT) { note("표준 단추 %d 를 못 만듦", i); continue; }
    ((void (*)(void *, const wchar_t *))(*(void ***)c)[0x1D8 / 8])(c, (const wchar_t *)(uintptr_t)pieces[i].pad2);
    BYTE *skin = (BYTE *)rq((uintptr_t)c + 0x188);
    if (skin && rq((uintptr_t)skin) == base + RVA_SKIN_VT) { *(const void ***)skin = skins(d->off); btn_rest(skin, c); }
    on_click(c, d->act); made++;
  }
  note("단추 %d개 가운데 %d개 됨, 화면에 등록", want, made);
  vcall0(p, 7);
  pane = p;
  note("열림");
  return 1;
}
#define C_WHITE 0xF0F0F0
#define C_GREY 0xAAA59C
#define C_RED 0xFF3A2A
#define MARK_UP 4  // [ 친애·혐오 ], [ 인 연 첩 ]은 옆 글보다 이만큼 크게
#define MARK_GAP 24
#define TITLE_X 130  // 자세력·타세력 제목이 시작하는 자리: 왼쪽 끝에서 두세 글자 뒤
#define HEAD_X (WIN_W / 2 - 157)  // 세력 이름 줄이 시작하는 자리: 보통 길이의 이름이 창 가운데쯤
#define NAME_X 148  // 왼쪽 열의 앞 이름이 시작하는 자리. 그 왼쪽은 [예고]나 [유비군] 같은 꼬리표
#define PITCH 530  // 오른쪽 열은 이만큼 오른쪽
#define TAG_W (80 + WIDER(120))  // 꼬리표가 차지하는 폭
#define C_SAND 0xCAC0A6  // 세력 꼬리표: 테두리의 금색에 가까운 차분한 베이지
typedef struct { int a, b; } Cols;  // 앞 이름 칸과 뒷이름 칸의 폭
#define ARROW_W(size) ((size) * 29 / 14)  // 화살표 한 글자와 그 뒤의 틈(한 글자만큼. 세 글자 이름과 화살표 사이와 같게)
#define WHY_GAP 6  // 뒷이름 칸과 사연 사이
#define WHY_LEAST 16  // 사연 글씨는 이보다 작게 안 줄임
static Cols columns(const Cell *c, int n, int size) {  // 뒷이름 칸은 네 글자까지. 앞 이름 칸은 거기서 빈칸 하나를 뺀 만큼: 두 글자 이름과 화살표 사이가 화살표와 뒷이름 사이와 비슷해진다
  int least = size * face[F_HAN] * 4 / 100 + 6; Cols w = { least - size * 4 / 7, least };
  for (int i = 0; i < n; i++) { int a = text_w(c[i].a, size * 6 / 7) + 2, b = text_w(c[i].b, size) + 6; if (a > w.a) w.a = a; if (b > w.b) w.b = b; }
  if (w.a > 190) w.a = 190;
  if (w.b > 190) w.b = 190;
  return w;
}
static void put_why(int x, int y, int h, int end, int size, const wchar_t *s) {  // 자리가 모자라면 글씨를 줄여서라도 다 보이게
  while (size > WHY_LEAST && text_w(s, size) > end - x) size--;
  left_at(x, y, h, size, C_GREY, C_GREY, s, end);
}
static int put_names(int x, int y, int h, int end, const Cell *c, Cols w, int size) {  // 앞 이름, 화살표, 뒷이름을 저마다의 자리에. 칸은 끝(end)까지 넓게: 색 코드가 든 글의 폭을 게임이 크게 재도 안 잘리게. 돌려주는 값은 뒷이름 칸의 끝
  uint32_t k = c->red ? C_RED : C_WHITE; int b = x + w.a + ARROW_W(size);
  int s = size; while (s > size * 6 / 7 && text_w(c->a, s) > w.a - 2) s--;  // 네 글자 이름은 조금 작게 해서 화살표 자리를 지킴
  line_at(x, y, end - x, h, s, k, k, c->a)->align = 3;
  line_at(x + w.a - 10, y, size + 20, h, size, k, k, arrow(c->oneway));
  line_at(b, y, end - b, h, size, k, k, c->b)->align = 3;
  return b + w.b;
}
static void put_cell(int x, int y, int end, const Cell *c, Cols w, int size) {  // x: 앞 이름이 시작하는 자리. 그 왼쪽에 꼬리표를 위아래로: [예고], 앞사람의 세력, 뒷사람의 세력
  const wchar_t *t[3]; int n = 0;
  if (c->tag[0]) t[n++] = c->tag;
  for (int i = 0; i < 2; i++) if (c->camp[i][0]) t[n++] = c->camp[i];
  int step = n > 2 ? 18 : 23, top = y + 25 - n * step / 2;  // 셋이면 글씨와 줄 사이를 줄여 한 줄 높이 안에
  for (int i = 0; i < n; i++) {
    int z = n > 2 ? 16 : 18; uint32_t k = t[i] == c->tag ? C_GREY : C_SAND; while (z > 11 && text_w(t[i], z) > 100) z--;  // 다섯 글자가 넘는 세력 이름은 작게
    line_at(x - 128, top + i * step + step / 2 - 14, 120, 28, z, k, k, t[i])->align = 5;
  }
  put_why(put_names(x, y, 50, end, c, w, size) + WHY_GAP, y, 50, end, size < body_size && size - 4 < WHY_LEAST ? WHY_LEAST : size - 4, c->why);
}
static void scroll_line(int y) {  // 세력이 바뀌는 자리: 가운데 회(回)자, 양옆으로 번개무늬 둘씩과 창 끝까지 가는 금줄
  static const signed char eye[5][4] = { { 0, 0, 20, 2 }, { 0, 18, 20, 2 }, { 0, 0, 2, 20 }, { 18, 0, 2, 20 }, { 7, 7, 6, 6 } },
                           key[6][4] = { { 0, 0, 2, 18 }, { 0, 0, 20, 2 }, { 18, 0, 2, 14 }, { 6, 12, 14, 2 }, { 6, 6, 2, 8 }, { 6, 6, 8, 2 } };
  int mid = WIN_W / 2, top = y - 10;
  for (int i = 0; i < 5; i++) slab(mid - 10 + eye[i][0], top + eye[i][1], eye[i][2], eye[i][3], 0xC9B27F, 0xC9B27F);
  for (int s = 0; s < 2; s++) {  // 오른쪽을 그리고 그대로 뒤집어 왼쪽
    #define SIDE(x, w) (s ? mid - (x) - (w) : mid + (x))
    for (int u = 0; u < 2; u++) for (int i = 0; i < 6; i++) { int x = 18 + u * 26 + key[i][0], w = key[i][2]; slab(SIDE(x, w), top + key[i][1], w, key[i][3], 0xBDA673, 0xBDA673); }
    slab(SIDE(18, 58), top + 18, 58, 2, 0xBDA673, 0xBDA673);
    slab(SIDE(84, WIN_W / 2 - 144), y, WIN_W / 2 - 144, 2, 0x94794A, 0x94794A);
    #undef SIDE
  }
}
static int cell_x(int i) { return NAME_X + (i & 1) * PITCH; }
static int cell_end(int i) { return i & 1 ? WIN_W - 60 : cell_x(i) + PITCH - (trio[i + 1].tag[0] || trio[i + 1].camp[0][0] || trio[i + 1].camp[1][0] ? TAG_W : 8); }
static int page_size(void) {  // 이 쪽의 본문 글씨: 가장 긴 사연도 제자리에 들어가는 가장 큰 크기. 한글이 넓은 글꼴이거나 본문 글씨를 크게 정했을 때만 줄어듦
  for (int size = body_size;; size--) {
    Cols w = columns(trio, ROWS * 2, size); int ok = 1;
    for (int i = 0; i < ROWS * 2; i++) if (trio[i].a[0] && cell_x(i) + w.a + ARROW_W(size) + w.b + WHY_GAP + text_w(trio[i].why, WHY_LEAST) > cell_end(i)) ok = 0;
    if (ok || size <= 18) return size;
  }
}
static void page_real(void) {  // 진짜 창: fill 이 채운 글과 단추를 시안의 자리에
  int size = page_size(); Cols w = columns(trio, ROWS * 2, size);
  chrome(bar_len(), bar_at(page));
  int ts = title_size, at = TITLE_X + text_w(title_mark, title_size + MARK_UP) + MARK_GAP; while (ts > 16 && text_w(title, ts) > WIN_W - 60 - at) ts--;
  left_at(TITLE_X, HEAD_Y, 48, title_size + MARK_UP, 0xFBF5E0, 0xD0B271, title_mark, WIN_W - 60); left_at(at, HEAD_Y, 48, ts, 0xFBF5E0, 0xD0B271, title, WIN_W - 60);
  for (int i = 0; i < ROWS * 2; i++) {
    int y = LIST_Y + i / 2 * LIST_GAP, n = page * ROWS + i / 2;
    if (trio[i].a[0]) put_cell(cell_x(i), y, cell_end(i), &trio[i], w, size);
    else if (is_head[i]) line_at(HEAD_X, y, WIN_W - 60 - HEAD_X, 50, one_line(text[i], head_size, WIN_W - 60 - HEAD_X), C_WHITE, 0xE3D6B4, text[i])->align = 3;
    else if (text[i][0]) line_at(60, y, WIN_W - 120, 50, one_line(text[i], body_size, WIN_W - 120), C_WHITE, C_WHITE, text[i]);
    else if (!(i & 1) && i && i < ROWS * 2 - 2 && n + 1 < nrow && rows[n].head == ROW_NONE && rows[n + 1].head >= 0) scroll_line(y + 25);
  }
  for (int i = 0; i < BUTTONS; i++) {
    const Desc *b = &desc[FIRST_BTN + i]; if (b->type != 5) continue;
    new_btn(mute[i] == 1, b->x, BTN_Y, b->w, A_OLDER + i, b->text);
    if (mute[i] == 2) slab(b->x + 7, BTN_Y + 53, b->w - 14, 3, 0xEFE2BF, 0xC9B27F);  // 지금 보는 쪽
  }
}
// ---- 인연첩 화면: 가운데 두 사람과 사연, 양옆에 저마다의 지금 친애, 오른쪽 끝에 '도전' ----
static int slot_of(int id) { for (int i = 1; id && i < MAX_PEOPLE; i++) if (people[i].id == id) return i; return -1; }
#define FRIEND_SIZE 19  // 양옆 친애 목록의 글씨. 이름과 달리 작게 둠
typedef struct { int n, row, x; } Rest;  // 못 적은 사람 수와 '외 N명'을 놓을 자리
static Rest friend_lines(const Person *p, int room_, int tight, wchar_t line[2][100]) {  // 지금 친애를 두 줄로: 우리 세력, 그 밖에 살아 있는 사람, 죽었거나 아직 안 나온 사람(흐리게) 순서
  wchar_t name[8][30], more[16]; int n = 0, size = FRIEND_SIZE - tight; const wchar_t *gap = tight ? L" " : L"  "; Rest o = { 0, 0, 0 };
  for (int pass = 0; pass < 3; pass++) for (int i = 0; i < 8; i++) {
    int f = slot_of(p->like[i]); if (f < 0) continue;
    int off = people[f].status < 1 || people[f].status > 6; wchar_t w[17];
    if ((off ? 2 : people[f].status == ROAMING || people[f].faction != player) == pass) { name_of(f, w); _snwprintf(name[n], 29, off ? L"^07~7~%ls^00" : L"%ls", w); name[n++][29] = 0; }
  }
  for (int fit = n; fit >= 0; fit--) {  // 다 들어갈 때까지 한 사람씩 줄임
    int row = 0; line[0][0] = line[1][0] = 0;
    for (int k = 0; k < fit && row < 2; k++) {
      if (line[row][0] && text_w(line[row], size) + text_w(gap, size) + text_w(name[k], size) > room_ && ++row > 1) break;
      int at = (int)wcslen(line[row]); _snwprintf(line[row] + at, 99 - at, L"%ls%ls", at ? gap : L"", name[k]); line[row][99] = 0;
    }
    if (row > 1) continue;
    o.n = n - fit; o.x = line[row][0] ? text_w(line[row], size) + text_w(gap, size) : 0;
    _snwprintf(more, 15, L"외 %d명", o.n);
    if (o.n && o.x + text_w(more, size - 1) > room_) { if (++row > 1) continue; o.x = 0; }
    o.row = row; break;
  }
  return o;
}
static void put_friends(int x, int y, int room_, int tight, const Person *p) {
  static wchar_t line[2][100]; int size = FRIEND_SIZE - tight; Rest o = friend_lines(p, room_, tight, line); int two = line[1][0] || (o.n && o.row);
  if (!line[0][0]) word(x, y, room_ + 30, 50, size, 0x6E675C, 0x6E675C, L"친애 없음")->align = 3;
  else for (int i = 0; i <= two; i++) if (line[i][0]) word(x, y + i * 25, room_ + 30, two ? 25 : 50, size, 0xCFC8BA, 0xCFC8BA, L"%ls", line[i])->align = 3;
  if (o.n) word(x + o.x, y + o.row * 25, room_ + 30 - o.x, two ? 25 : 50, size - 1, 0xBDA673, 0xBDA673, L"외 %d명", o.n)->align = 3;  // 이름과 헷갈리지 않게 1 작고 금빛으로
}
#define PEACE_W (158 + WIDER(130))  // '혐오 지우기' 단추의 폭
static void page_cards(void) {  // card_view 1 친애 맺기, 2 혐오 지우기. 모양은 같고 줄에 놓을 쌍과 글만 다름
  static Cell c[ROWS]; wchar_t *t = part_word[nwords++], num[24], line[2][100]; const int foes_ = card_view == 2, n = foes_ ? nfoe : ncard < 0 ? 0 : ncard; const wchar_t *mark = foes_ ? L"[ 혐오 지우기 ]" : L"[ 인 연 첩 ]";
  struct { const Person *who[2]; const wchar_t *stop; int miss; } r[ROWS];
  const int big = body_size + 4, small = body_size - 6, stat = 66;  // 두 사람 이름, 사연, 이름 바깥쪽 능력치 칸의 폭
  card_seen = tip;
  chrome(0, 0);
  _snwprintf(num, 23, card_held > 0 ? L"^05%d^00 / %d" : L"^07~8~%d^00 / %d", card_held, card_max);  // 남은 장은 연두, 0이면 회색
  if (card_told[0]) _snwprintf(t, 99, L"%ls   남은 장 %ls", card_told, num); else _snwprintf(t, 99, L"남은 장 %ls", num);
  t[99] = 0; int ts = title_size, mw = text_w(mark, ts + MARK_UP) + MARK_GAP; while (ts > 16 && mw + text_w(t, ts) > WIN_W - 120) ts--;
  int tx = (WIN_W - mw - text_w(t, ts)) / 2;
  left_at(tx, HEAD_Y, 48, title_size + MARK_UP, 0xFBF5E0, 0xD0B271, mark, WIN_W - 60); left_at(tx + mw, HEAD_Y, 48, ts, 0xFBF5E0, 0xD0B271, t, WIN_W - 60);
  card_told[0] = 0; memset(c, 0, sizeof c);
  for (int i = 0; i < n; i++) {
    if (foes_) {
      const Foe *f = &foe[i]; wchar_t a[17], b[17]; name_of(f->a, a); name_of(f->b, b);
      r[i].who[0] = &people[f->a]; r[i].who[1] = &people[f->b]; r[i].stop = NULL; r[i].miss = foe_missed(f);
      pair_cell(&c[i], 1, a, 0, b, 0, f->dir != 3, L"", L"", f->why, -1);
    } else {
      const Give *g = &book[card_row[i]];
      r[i].who[0] = &people[g->a]; r[i].who[1] = &people[g->b]; r[i].stop = card_stop(g); r[i].miss = card_missed(g);
      pair_cell(&c[i], 0, g->na, person_elite(&people[g->a]), g->nb, person_elite(&people[g->b]), 0, L"", L"", g->why, g->score);
    }
  }
  Cols w = columns(c, ROWS, big); int why_w = 100;  // 가운데 묶음의 폭을 이 쪽의 가장 긴 사연에 맞추고, 남는 자리를 양옆이 똑같이 나눠 가짐
  for (int i = 0; i < n; i++) { int k = text_w(c[i].why, small); if (k > why_w) why_w = k; }
  if (why_w > 180) why_w = 180;  // 드문 긴 사연은 글씨를 줄임
  int mid = stat + w.a + ARROW_W(big) + w.b + stat + why_w, side_w = (WIN_W - 182 - 62 - mid - 32) / 2, at, tight = 0, gap = text_w(L"  ", small);  // gap: 능력치와 사연 사이의 빈칸 둘. 오른쪽 목록에서 덜어 두 사람 이름은 제자리
  if (side_w < 130) side_w = 130;
  at = 62 + side_w + 16;
  for (int i = 0; i < n; i++) if (friend_lines(r[i].who[0], side_w, 0, line).n || friend_lines(r[i].who[1], side_w - gap, 0, line).n) tight = 1;  // 넘치는 사람이 있으면 이 쪽은 글씨를 1 줄이고 사이를 좁힘
  for (int i = 0; i < n; i++) {
    const wchar_t *stop = r[i].stop; int y = LIST_Y + i * LIST_GAP, end, miss = r[i].miss;
    if (i) slab(60, y - 3, WIN_W - 120, 1, 0x3A3631, 0x3A3631);
    put_friends(62, y, side_w, tight, r[i].who[0]); put_friends(at + mid + gap + 16, y, side_w - gap, tight, r[i].who[1]);
    end = put_names(at + stat, y, 50, at + mid + 16, &c[i], w, big);
    for (int k = 0; k < 2; k++) {  // 무력과 지력 가운데 높은 것 하나
      const Person *p = r[i].who[k]; int brave = p->war >= p->intl;
      word(k ? end : at - 40, y, stat + 34, 50, small - 1, C_GREY, C_GREY, L"(%ls%d)", brave ? L"무" : L"지", brave ? p->war : p->intl)->align = k ? 3 : 5;
    }
    put_why(end + stat + gap, miss ? y - 1 : y, miss ? 30 : 50, at + mid + gap + 6, small, c[i].why);
    if (miss) line_at(end + stat + gap + 8, y + 27, 110, 22, 18, C_RED, C_RED, L"이번에 꽝")->align = 3;
    if (stop) line_at(WIN_W - 192, y, 150, 50, one_line(stop, small, 150), wcscmp(stop, L"맺음") ? C_GREY : 0xECD9A6, wcscmp(stop, L"맺음") ? C_GREY : 0xECD9A6, stop);
    else if (card_held > 0 && ncard >= 0) new_btn(0, WIN_W - 174, y, 114, A_PICK + i, L"도전");
  }
  const wchar_t *none = foes_ ? L"우리 세력 안에는 지울 수 있는 혐오가 없습니다" : ncard ? L"이번 반기의 목록이 없습니다. 다음 1월이나 7월 발표 뒤에 나옵니다" : L"이번에는 떨어진 쌍이 없습니다";
  if (!n) line_at(60, 280, WIN_W - 120, 50, one_line(none, body_size, WIN_W - 120), C_WHITE, C_WHITE, none);
  const Desc *back = &desc[FIRST_BTN + A_CARD - 1], *shut = &desc[FIRST_BTN + A_CLOSE - 1]; const int turn_x = back->x - PEACE_W - 8, wide = turn_x - 75;
  const wchar_t *how = card_held < 1 ? L"남은 인연첩이 없습니다. 1월과 7월 발표 때 받습니다" : ncard < 0 ? L"인연첩은 다음 1월이나 7월 발표 뒤에 쓸 수 있습니다" : foes_ ? L"두 사람 사이의 혐오를 모두 지웁니다. 꽝이면 인연첩만 사라집니다" : L"한 장을 쓰고 바로 정해집니다. 꽝이면 인연첩만 사라집니다", *more = foes_ ? L"약소한 세력일수록 잘 지워집니다.  처형으로 생긴 원한은 못 지웁니다" : L"약소한 세력일수록 잘 맺어집니다.  (흐린 이름: 죽었거나 안 나온 친애)";
  line_at(70, FOOT_Y + 9, wide, 34, one_line(how, foot_size + 3, wide), C_WHITE, C_WHITE, how)->align = 3; line_at(70, FOOT_Y + 45, wide, 30, one_line(more, foot_size + 1, wide), C_GREY, C_GREY, more)->align = 3;
  new_btn(0, turn_x, BTN_Y, PEACE_W, A_PEACE, foes_ ? L"친애 맺기" : L"혐오 지우기"); new_btn(0, back->x, BTN_Y, back->w, A_CARD, L"돌아가기"); new_btn(0, shut->x, BTN_Y, shut->w, A_CLOSE, L"닫기");  // 뒤의 둘은 창을 연 단추와 같은 자리
}
static int open_styled(void) {
  nparts = nwords = 0; if (card_view) page_cards(); else page_real();
  return build_pane();
}
static int held(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
static int key_down(void) {
  DWORD pid = 0;
  GetWindowThreadProcessId(GetForegroundWindow(), &pid);
  return pid == GetCurrentProcessId() && held(hk_key) && held(VK_CONTROL) == !!(hk_mod & 1) &&
         held(VK_SHIFT) == !!(hk_mod & 2) && held(VK_MENU) == !!(hk_mod & 4);
}

// 전략 화면을 그리는 스레드에서만 불린다. 창은 여기서만 만들고 지운다
static int key_was;  // 단축키가 앞 화면에서도 눌려 있었나
static void on_frame(BYTE *s, int before) {
  static int wait, tick, cool, acc, told;
  if (++tick >= 120) { tick = 0; load_config(); }
  int now = *(int *)(s + 0x470);
  int top = ((IsTop)(base + RVA_ISTOP))(s) != 0, usable = top && before == now && now != 0 && !(now >= 3 && now <= 6);
  int quiet = calm(usable && !pane && !pending, GetTickCount64());
  static int seen = -1, lines;  // 다른 창이 '맨 위'로 구별되는지 알아보는 기록
  if (due < 0) { seen = -1; lines = 0; }
  else if (seen != top * 100 + now && lines < 40) { seen = top * 100 + now; lines++; note("결과 창 기다리는 중: 맨 위 %d, 화면 상태 %d", top, now); }
  int down = key_down(), pressed = down && !key_was;
  key_was = down;
  if (!usable) {
    if (pressed && !pane && told < 10) { told++; note("단축키: 전략 화면이 아니라 안 엶 (맨 위 %d, 화면 상태 %d)", top, now); }
    if (pane) cut_off(); close_window("화면이 바뀜"); return;
  }
  if (!pane || pending) { InterlockedExchange(&wheel, 0); InterlockedExchange(&grab, 0); acc = cool = 0; }  // 앞 화면에서 굴린 것이 새 화면을 넘기지 않게
  if (!pending) wait = 0;
  if (tick % 5 == 0) {
    watch_date();
    int known_ = !left;  // 떠났다 돌아온 뒤 아직 못 읽었으면 앞 세이브의 일을 이 세이브에 하지 않게
    if (known_ && start_due && !pane) { start_due = 0; fresh_start(); }  // 자동 생성보다 먼저
    if (known_ && check_half && !pane) {
      check_half = 0;
      int mine = auto_half(); if (made_now) mine += cards_open();  // 새 인연이 없어도 쓸 인연첩이 있으면 결과 창을 엶
      if (made_now) { made_now = 0; send_news(); }
      if (mine && auto_show) { due = now_when; cuts = 0; quiet = calm(0, GetTickCount64()); }  // 지금부터 셈
    }
    if (known_ && wish_due && !check_half && !pane) { wish_due = 0; clean_tests(); cut_tests(); give_wish(); }
    if (race_done() && race_when != now_when) race_reset();
    if (ntold && !pane && player > 0) { find_rulers(); for (int i = 0; i < ntold && ruler[player] >= 0; i++) news_line(player, ruler[player], told_test[i]); ntold = 0; }
    if (*race_told && !pane && player > 0 && tip) { find_rulers(); if (ruler[player] >= 0) news_line(player, ruler[player], race_told); race_told[0] = 0; }
  }
  if (due >= 0 && quiet && !check_half && !left && !pressed) {
    int when = due; due = -1;
    if (!due_valid(when)) note("결과 창: 지금 세이브에 해당 없어 안 엶");
    else { side = page = card_view = 0; card_told[0] = 0; period = half_of(&(Give){ .when = when }); pending = A_NONE; open_window(0); if (pane) shown = when; return; }
  }
  if (pending) {
    if (++wait < 2) return;
    int a = pending; wait = 0;
    if (!card_view && a <= BUTTONS && mute[a - 1]) { pending = A_NONE; return; }  // 흐린 단추, 지금 보는 쪽
    note("단추 눌림: %d (1=이전 2=다음 3=닫기 4=자세력 5=타세력 6=인연첩 8=친애 맺기나 혐오 지우기로, 20부터 도전), 반기 %d", a, period);
    close_window("단추");
    if (a == A_CLOSE) { shown = -1; return; }
    if (a == A_CARD) { card_view = !card_view; card_told[0] = 0; }
    if (a == A_PEACE) { card_view = card_view == 2 ? 1 : 2; card_told[0] = 0; }
    if (a >= A_PICK) { if (card_view == 2) use_peace(a - A_PICK); else use_card(a - A_PICK); }
    if (a == A_OURS || a == A_OTHERS) { side = a == A_OTHERS; page = 0; }
    int roll = a == A_NEWER && period < 0;
    if (!roll && (a == A_OLDER || a == A_NEWER)) {
      int to = a == A_OLDER ? seek_period(period < 0 ? 1 << 28 : period, -1) : seek_period(period, 1);
      if (to >= 0) period = to; else if (a == A_NEWER && preview_on) period = PREVIEW;
      page = 0;
    }
    open_window(roll);
    return;
  }
  if (pressed) {
    if (pane) { shown = -1; close_window("단축키"); }
    else { period = preview_on ? PREVIEW : LATEST; side = page = card_view = 0; card_told[0] = 0; open_window(0); }
    return;
  }
  if (!pane) return;
  watch_wheel();
  if (card_view) { InterlockedExchange(&wheel, 0); acc = 0; return; }  // 한 쪽뿐
  if (grab == 1) {
    POINT p; int x, y;
    if (!mouse_held(&p)) InterlockedExchange(&grab, 2);  // 게임 창 밖에서 떼면 떼었다는 알림이 안 옴
    else if (in_pane(grab_wnd, p, &x, &y)) grab_y = y;
  }
  if (cool) { cool--; return; }  // 연달아 굴릴 때는 모아서 한 번에 넘김
  if (grab) {
    int to = bar_page(grab_y - LIST_Y - grab_off);
    if (grab == 2) InterlockedExchange(&grab, 0);
    InterlockedExchange(&wheel, 0); acc = 0;  // 끄는 동안의 휠은 버림
    if (to != page) { close_window("막대"); page = to; open_window(0); cool = 6; }
    return;
  }
  acc += (int)InterlockedExchange(&wheel, 0);
  int step = acc / WHEEL_DELTA;
  if (!step) return;
  acc -= step * WHEEL_DELTA;
  int to = page - step;  // 아래로 굴리면 다음 쪽, 처음과 끝에서 멈춤
  to = to < 0 ? 0 : to >= pages ? pages - 1 : to;
  if (to != page) { close_window("휠"); page = to; open_window(0); cool = 6; }
}

static uint64_t hook_frame(void *s, void *b, void *c, void *d) {
  static int busy;
  int before = *(int *)((BYTE *)s + 0x470);
  uint64_t r = next_frame(s, b, c, d);
  if (busy || !ready) return r;
  int now = *(int *)((BYTE *)s + 0x470), still = now == before && now == 2 && !pane;
  int rest = speed_on && race.lap < LAPS && race.lap & 1 && still && !pending && due < 0 && !left && !check_half && !wish_due && !start_due && !ntold && !key_down();  // 쉬는 차례
  int64_t t0 = ticks();
  busy = 1; if (rest) key_was = 0; else on_frame(s, before); busy = 0;  // 쉬는 차례는 단축키를 뗀 때뿐이니 떼었다고 적어 둠. 안 그러면 다음 누름을 놓침
  clock_frame(t0, ticks(), rest, still);
  return r;
}
static uint64_t hook_leave(void *s, void *b, void *c, void *d) {
  if (pane) cut_off();
  close_window("전략 화면을 떠남");
  left = 1;  // 세이브를 불러오는 중일 수 있으니 돌아오면 어느 갈래인지 다시 찾는다
  return next_leave(s, b, c, d);
}

static int runnable(uintptr_t a) {
  MEMORY_BASIC_INFORMATION m;
  return a && VirtualQuery((void *)a, &m, sizeof m) &&
         (m.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
}
static int swap(uintptr_t *slot, void *hook) {
  DWORD old;
  if (!VirtualProtect(slot, 8, PAGE_READWRITE, &old)) return 0;
  InterlockedExchangePointer((void **)slot, hook);
  VirtualProtect(slot, 8, old, &old);
  return 1;
}

// 화면 함수표의 두 칸만 바꾼다. 다른 모드가 먼저 바꿔 놨으면 그 뒤에 이어 부른다
static void install(unsigned size) {
  static const struct { unsigned off, fn; } pane_slot[4] = {
    { 0x00, 0x428DE0 }, { 0x28, 0x87A690 }, { 0x38, 0x869210 }, { 0x40, 0x86BBD0 } };
  for (int i = 0; i < 4; i++)
    if (rq(base + RVA_PANE_VT + pane_slot[i].off) != base + pane_slot[i].fn) {
      note("창 함수표가 예상과 달라 아무것도 안 함 (칸 %X)", pane_slot[i].off); return;
    }
  uintptr_t *frame = (uintptr_t *)(base + RVA_STATE_VT + 0x28), *leave = (uintptr_t *)(base + RVA_STATE_VT + 0x10);
  uintptr_t f = rq((uintptr_t)frame), l = rq((uintptr_t)leave);
  int inside = f >= base && f < base + size;
  if (!runnable(f) || !runnable(l) || (inside && f != base + RVA_FRAME)) { note("화면 함수 자리가 예상과 달라 끔"); return; }
  if (!inside) note("다른 모드가 프레임 자리를 먼저 씀: 그 뒤에 이어 부름");
  next_frame = (Slot)f; next_leave = (Slot)l;
  if (!swap(leave, (void *)hook_leave) || !swap(frame, (void *)hook_frame)) { note("자리를 못 바꿈"); return; }
  ready = 1;
  note("준비 끝: 전략 화면에서 단축키");
}

// 같은 모드가 두 폴더에 들어 있으면 두 번 켜져 친애도 두 번 만들게 된다: 이 게임에서 먼저 켜진 것이 있으면 1
#define ONLY_ONE
static HANDLE only_one;
static int twice(void) {
  wchar_t name[60]; _snwprintf(name, 59, L"SAN14_Sympathy_%lu", GetCurrentProcessId()); name[59] = 0;
  only_one = CreateMutexW(NULL, FALSE, name);
  if (!only_one || GetLastError() != ERROR_ALREADY_EXISTS) return 0;
  CloseHandle(only_one); only_one = NULL;
  return 1;
}

static DWORD WINAPI worker(LPVOID self) {
  cfg = config_default;
  init_dir(self);
  base = (uintptr_t)GetModuleHandleW(NULL);
  IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
  unsigned size = nt->OptionalHeader.SizeOfImage, time = nt->FileHeader.TimeDateStamp;
  note("Sympathy 0.62 켜짐");
  load_config();
  if (time != EXP_TIME || size != EXP_SIZE) { note("게임 판본이 달라 아무것도 안 함: %X %X", time, size); return 0; }
  if (twice()) { note("이 모드가 이미 켜져 있어 아무것도 안 함: SAN14_Sympathy.dll 이 두 곳에 있는지 볼 것"); return 0; }
  uintptr_t g;  // 게임 자료(시드)가 읽힐 때까지 기다림: 다른 모드가 먼저 자리를 잡게 됨
  uint16_t seed = 0;
  do { Sleep(1000); g = rq(rq(base + RVA_ROOT) + OFF_GAME); } while (!g || !rd(g + 0x45C, &seed, 2) || !seed);
  keep_copy();
  install(size);
  return 0;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID unused) {
  (void)unused;
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(self);
    HANDLE h = CreateThread(NULL, 0, worker, self, 0, NULL);
    if (h) CloseHandle(h);
  }
  return TRUE;
}
