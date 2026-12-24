// Sympathy 기록: 순(10일)마다 무장들의 소속·도시·출진을 남기고, 거기서 '누구와 무엇을 함께했나'를 뽑는다 (게임을 모름)
#include "sympathy_rules.h"

#define HIST 180            // 기억하는 순 수 (5년). when = 년*36 + (월-1)*3 + (일-1)/10
#define YEAR 36
#define ROAM_FAR 4          // 재야끼리 이만큼 건너의 도시까지 같은 도시로 침
#define NOZONE 255          // 부대에 있지만 어느 도시권인지 모름

typedef struct {
  uint8_t faction;          // 세력 (포로는 원래 세력), 없으면 255
  uint8_t city, status;     // 소속 도시 (포로는 가둔 도시), 신분
  uint8_t zone;             // 부대에 있으면 그 부대의 도시권, 아니면 0
  uint8_t abil[5];          // 통 무 지 정 매
} Seen;
typedef struct {
  uint32_t magic; uint16_t when;
  uint16_t prev;            // 앞 기록이 파일의 몇 번째인지(1부터). 0 = 처음이거나 0.13이 적은 기록
  uint8_t owner[MAX_BASE];  // 거점의 세력, 없으면 255
  Seen man[MAN];
} Snap;
#define SNAP_MAGIC 0x314D5953u  // 'SYM1'
#define SNAP_FILE 9988          // 파일의 한 칸: 앞쪽 1100명까지만 (0.13부터 크기·모양 같음)
_Static_assert(offsetof(Snap, man) + OLD_MAN * sizeof(Seen) + 1 == SNAP_FILE, "snap size");
typedef struct {                // 1401번부터의 무장은 다른 파일의 같은 칸에 (0.39)
  uint32_t magic; uint16_t when, spare;
  Seen man[MAN - NEW_MAN];
} More;
#define MORE_MAGIC 0x324D5953u  // 'SYM2'

void hist_clear(void);
void hist_blank(Snap *s);                           // 1101번부터를 빈칸으로
void hist_put(const Snap *s);                       // 같은 순이 있으면 바꾼다
int hist_differs(const Snap *a, const Snap *b, int *active);  // 두 상태가 얼마나 다른지 (사람 수 단위)
const Snap *hist_at(int when);                      // 없으면 0
void hist_facts(int now, const World *w, Facts *f); // now 까지의 기록만 본다
int hist_apart(int a, int b, int now, int span, const World *w);  // 두 사람이 한 번도 못 만난 채 이어진 기간 수(한 기간 = span 순, now 에서 거꾸로). 최대 HIST / span. hist_facts 뒤에
void hist_average(int now, Person *people, int n);  // 능력치를 최근 12개월 월 기록의 평균으로
