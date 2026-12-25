// Sympathy 규칙 계산 0.62 (게임을 모름. 무장 정보를 받아 '누가 누구와'를 돌려준다)
// 괄호 번호는 점수표(점수표.html)의 번호. 수치를 바꾸려면 여기의 이름 붙은 값을 고친다. 친애 끊기와 인연첩은 sympathy.c 의 cut_pairs, use_card, use_peace
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "sympathy_rules.h"

// 만남
static const double MEET_SAME[7] = { 0, 1, 1.5, 2.5, 3.5, 4, 5 };    // (1) 같은 도시 0~6달
static const double MEET_NEAR[7] = { 0, 0.5, 1, 1.5, 1.5, 2, 2.5 };  // (2) 아군 이웃 도시
#define MEET_SORTIE  3.0   // (4) 함께 출진, 다른 세력
#define MEET_SORTIE_MINE 2.0  // (4) 함께 출진, 우리 세력
#define MEET_GO_AI   6.5   // (4) 다른 세력이 두 순 안에 따라 나가 한 번이라도 같은 도시권 (AI는 금방 흩어져 5번이 거의 안 됨)
#define MEET_BATTLE  7.5   // (5) 같은 전장. 다음 6달은 절반
#define MEET_HELP    4.5   // (6) 원군. 다음 6달은 절반
#define MEET_FOE     6.0   // (31) 적과 맞섬. 다음 6달은 절반
#define MEET_BORDER  3.5   // (3) 타 세력과 맞닿은 도시
#define MEET_JOIN    1.0   // (7) 사관 2년 이내
#define MEET_RANK    1.0   // (8) 같은 관직급
#define MEET_REMOTE  1.0   // 7·8만 있는 먼 쌍
#define HATE_MEET    0.8   // 혐오는 1·2번의 0.8배
#define HATE_BORDER  4.5   // (3) 혐오
#define HATE_RANK    4.0   // 멀어도 같은 관직급이면 최소
#define REMOTE_FIT   9.0   // 먼 쌍이 친애 후보가 되는 궁합
#define FATE_FIT     7.5   // 뜻밖의 인연
#define FATE_P       (1.0 / 15)
#define PERSON_RATE  1.25  // (11)(15) 성격 배수
// 사연
#define SHARED_SCORE 4.0   // (16)
#define FAMILY_SCORE 4.0   // (17)
#define CHAIN_SCORE  3.5   // (18)
#define COMMON_SCORE 4.0   // (32) 공동의 적. 비우고 빨리 쌓는 판에서만
#define SIMILAR_SCORE 2.5  // (19)
#define PAIR_SCORE   3.0   // (20)(21)
#define NOBODY_SCORE 2.0   // (22) (19)와 겹치면 4.5
#define PAIR_WAR     79    // (20) 무력, 또는 통솔 PAIR_LDR 이상이고 무력 70 이상
#define PAIR_LDR     77
#define PAIR_INT     80    // (20) 상대의 지력
#define MATE_SCORE   5.0   // (23)
#define CELL_SCORE   4.0   // (24)
// 원한
#define GRUDGE_SCORE 4.0   // (25)
#define GRUDGE_MOD   3.5   // (25) 모드가 만든 친애가 근거
#define TRIANGLE     15.0  // (26)
#define TRIANGLE_CLASH 4.5 // (26) 두 사람의 불화가 이보다 작으면 삼각관계로 안 침
#define RIVAL_SCORE  6.0   // (27)
#define POST_SCORE   6.0   // (28)
#define LEFT_SCORE   8.0   // (29)
#define CAPTOR_SCORE 10.0  // (30)
#define CAPTOR_MEET  4.0   // (30) 만남 인정
#define RIVAL_TOP    80
// 문턱과 추첨
#define LIKE_MIN     16.0
#define LIKE_FLOOR   9.0   // 자리가 남을 때 낮추는 하한
#define AGAIN_MIN    21.0  // 떨어진 쌍 보정을 받는 점수
#define AGAIN_PASS   1.2   // 그 보정이 통과 확률을 올리는 한도 (추첨은 3배까지)
#define ROAM_MIN     14.0  // 재야끼리
#define LIKE_CAP     24.0
#define FOE_FRIEND   1.5   // 내 친애가 혐오하는 사람과의 친애 감점
#define HATE_MIN     19.0
#define HATE_MIN_NG  17.0  // 원한이 하나도 없을 때
#define BOTH_GAP     3.0
#define RULER_HATE_P 0.30
#define CROSS_PASS   0.66
#define REMOTE_PASS  0.50
#define ONEWAY_P     0.20
#define SIMILAR_SIZE 0.70  // 두 세력 인원이 이만큼 비슷하면 자리 주인은 반반
#define WEAK_LIMIT   65    // 통·무·지 모두 이 미만이면 제외 (군주는 남김)
#define NOBODY_LIMIT 75
#define NOBODY_KNOWN 85    // 정치나 매력이 이 이상이면 무명 아님 (군주·도독도)
#define MAX_CAND     200000
static const double SAME_STEP[5] = { 0.9, 0.8, 0.7, 0.6, 0.5 };  // 한 세력의 한 반기에 같은 이름의 사연이 뽑힐 때마다 남은 같은 이름의 비중에 차례로 곱함(쌓임). 여섯 번째부터는 마지막 값
#define TRIANGLE_WEIGHT 3  // (26) 혐오 추첨 비중의 배수. 0.59까지는 무조건 먼저 뽑혀 같은 쌍만 나왔음
#define TRIANGLE_AGE 35    // (26) 그 이성과 이만큼 나이 차가 나면 삼각관계로 안 침
#define WAR_MAX      10.0  // 전장 몫을 맞추려고 비중을 올리는 한도. 싸운 쌍이 한둘뿐이면 몫을 다 못 채움

const Config config_default = { 0.9, 1, 1, 1, 0.75, 0.25, 7, 1, 1, 1, 40, 3, 0.2, 4, 3, 2, 0.4, 1, 0, 0 };

const wchar_t *reason_name[R_COUNT] = {
  L"한 도시", L"이웃 도시", L"맞닿은 도시", L"함께 출진", L"같은 전장", L"원군", L"같은 관직급", L"상성", L"주의", L"성격",
  L"가족", L"친애 겹침", L"친애의 친애", L"선배 존경", L"감복", L"문무 짝", L"능력 비슷", L"무명끼리", L"옛 동료", L"포로 동기", L"뜻밖의 인연", L"공동의 적",
  L"친애·혈연의 적", L"삼각관계", L"적 라이벌", L"자리 경쟁", L"등 돌린 동료", L"포로의 원한", L"상극", L"주의 반대", L"성격 충돌" };

typedef struct { short a, b; unsigned char reason, used, owner, cross, from; float score, pass, weight, meet, fit, story;   unsigned char gen, extra, war;  // Pick 과 같음
} Cand;
static Cand lc[MAX_CAND], hc[MAX_CAND], fc_[MAX_CAND];  // 친애, 혐오, 뜻밖의 인연
static const Person *P;
static const World *W;
static const Facts *H;
static Config C;
static int NP;
static int PLAYER = -1;  // 우리 세력
#define BOOST_WEIGHT 50    // 빠른 시험에서 고른 사연의 추첨 배수 (문턱은 그대로)
static int boosted(int reason) { return C.boost >> reason & 1; }
static short by_id[65536];  // 게임ID -> 순번+1

static double rnd(uint64_t *s) {
  uint64_t x = *s; x ^= x << 13; x ^= x >> 7; x ^= x << 17; *s = x;
  return (double)(x >> 11) / 9007199254740992.0;
}

// ---- 사람 사이의 사실 ----
static int has(const uint16_t *list, uint16_t id) { for (int i = 0; i < 8; i++) if (list[i] == id) return 1; return 0; }
static int like_gen(const Person *p, uint16_t id) { for (int i = 0; i < 8; i++) if (p->like[i] == id) return p->like_gen[i]; return -1; }  // 친애가 없으면 -1
static int count(const uint16_t *list) { int n = 0; for (int i = 0; i < 8; i++) n += list[i] != 0; return n; }
static int living(uint16_t id) { int x = id ? by_id[id] - 1 : -1; return x >= 0 && P[x].status != 9 ? x : -1; }  // 순번, 없거나 죽었으면 -1
static int around(uint16_t id) { int x = living(id); return x >= 0 && P[x].status < 7 ? x : -1; }  // 살아 있고 이미 등장한 사람 (7 미등장, 8 미발견은 뺌)
static int parent_child(const Person *a, const Person *b) { return a->father == b->id || a->mother == b->id || b->father == a->id || b->mother == a->id; }
static int sibling(const Person *a, const Person *b) { return (a->father && a->father == b->father) || (a->mother && a->mother == b->mother); }
static int kin(const Person *a, const Person *b) { return parent_child(a, b) || sibling(a, b) || (a->clan && a->clan == b->clan); }
static int bound(const Person *a, const Person *b) {  // 배우자, 의형제(값이 상대 번호이거나 셋이 같은 번호)
  return a->spouse == b->id || b->spouse == a->id || a->sworn == b->id || b->sworn == a->id || (a->sworn && a->sworn == b->sworn);
}
int person_bound(const Person *a, const Person *b) { return bound(a, b); }
int person_dear(const Person *a, const Person *x) { return a->id && x->id && a->id != x->id && !has(a->hate, x->id) && (kin(a, x) || bound(a, x) || has(a->like, x->id)); }
static int top3(const Person *p) { int m = p->ldr > p->war ? p->ldr : p->war; return m > p->intl ? m : p->intl; }
int person_elite(const Person *p) { return p->ldr >= 82 || p->war >= 86 || p->intl >= 90; }
static int clerk(const Person *p) { return p->ldr < 60 && p->war < 60 && p->intl < 85; }  // 비전투형
static int nobody(const Person *p) {
  return top3(p) < NOBODY_LIMIT && p->status != 1 && p->status != 2 && p->pol < NOBODY_KNOWN && p->chm < NOBODY_KNOWN;
}
static int serving(const Person *p) { return p->status >= 1 && p->status <= 4 && p->faction >= 0; }
static int same_name(const uint16_t *a, const uint16_t *b) { for (int i = 0; i < 8; i++) { if (a[i] != b[i]) return 0; if (!a[i]) break; } return a[0] != 0; }
static int diff(int a, int b) { return a > b ? a - b : b - a; }
static int aff_dist(const Person *a, const Person *b) { int d = diff(a->affinity, b->affinity); return d > 75 ? 150 - d : d; }
static int age_gap(const Person *a, const Person *b) { return a->birth && b->birth ? diff(a->birth, b->birth) : -1; }  // 모르면 -1
static int same_rank(const Person *a, const Person *b) {  // 관직 1~72, 8개가 한 단계(자료와 맞지만 추정)
  return a->post >= 1 && a->post <= 72 && b->post >= 1 && b->post <= 72 && (a->post - 1) / 8 == (b->post - 1) / 8;
}
static int senior_pair(const Person *a, const Person *b) { return age_gap(a, b) >= 15 && top3(a->birth <= b->birth ? a : b) >= 85; }
static int similar(const Person *a, const Person *b) {
  int fa = a->war >= a->intl, fb = b->war >= b->intl, ea = diff(a->war, a->intl) <= 5, eb = diff(b->war, b->intl) <= 5;
  if ((fa || ea) && (fb || eb) && diff(a->ldr, b->ldr) <= 7 && diff(a->war, b->war) <= 7) return 1;
  return (!fa || ea) && (!fb || eb) && diff(a->intl, b->intl) <= 7 && diff(a->ldr, b->ldr) <= 15;
}
static int fighter(const Person *p) { return p->war >= PAIR_WAR || (p->ldr >= PAIR_LDR && p->war >= 70); }
static int brawn_brain(const Person *m, const Person *s) { return fighter(m) && m->war >= m->intl && s->intl >= PAIR_INT && s->intl > s->war; }  // (20) m 무, s 문. 무 쪽은 무력이, 문 쪽은 지력이 더 높아야 함

// 내 친애 대상이 상대와 혐오 사이
static int friend_hates(const Person *a, const Person *b) {
  for (int i = 0; i < 8; i++) {
    int x = around(a->like[i]);
    if (x >= 0 && (has(P[x].hate, b->id) || has(b->hate, P[x].id))) return 1;
  }
  return 0;
}
// 같은 이성을 둘 다 친애 (둘 -> 이성 방향). 그 이성이 둘 중 한 명의 가족이면 뺌
static int triangle(const Person *a, const Person *b) {
  if (a->sex != b->sex || !serving(a) || !serving(b)) return 0;
  for (int i = 0; i < 8; i++) {
    int x = living(a->like[i]);
    if (x >= 0 && P[x].sex != a->sex && serving(&P[x]) && has(b->like, P[x].id) && !kin(a, &P[x]) && !kin(b, &P[x]) && age_gap(a, &P[x]) < TRIANGLE_AGE && age_gap(b, &P[x]) < TRIANGLE_AGE) return 1;
  }
  return 0;
}
// (25) a의 친애·혈연이 b와 혐오 사이. 내가 혐오하는 사람의 적은 치지 않는다. 한 번만 표로 만들어 둔다
static uint8_t gm[MAX_PEOPLE][(MAX_PEOPLE + 7) / 8];
static uint8_t gm1[MAX_PEOPLE][(MAX_PEOPLE + 7) / 8];  // 근거가 모드가 만든 친애(1차)뿐인 것
static double grudge_from(int a, int b) { return gm[a][b >> 3] >> (b & 7) & 1 ? GRUDGE_SCORE : gm1[a][b >> 3] >> (b & 7) & 1 ? GRUDGE_MOD : 0; }
static void build_grudges(void) {
  static short foe[MAX_PEOPLE][64];
  static unsigned char nf[MAX_PEOPLE];
  memset(nf, 0, sizeof nf); memset(gm, 0, sizeof gm); memset(gm1, 0, sizeof gm1);
  for (int i = 0; i < NP; i++)
    for (int k = 0; k < 8; k++) {
      int j = P[i].hate[k] ? by_id[P[i].hate[k]] - 1 : -1;
      if (j < 0 || !P[i].id) continue;
      if (nf[i] < 64) foe[i][nf[i]++] = (short)j;
      if (nf[j] < 64) foe[j][nf[j]++] = (short)i;
    }
  for (int x = 0; x < NP; x++) {
    if (!nf[x] || P[x].status >= 7) continue;  // 죽었거나 아직 등장 안 한 사람은 근거가 아님
    for (int a = 0; a < NP; a++) {
      if (a == x || !P[a].id || has(P[a].hate, P[x].id)) continue;
      int gen = kin(&P[a], &P[x]) ? 0 : like_gen(&P[a], P[x].id);
      if (gen < 0 || (gen > 1 && !C.chained)) continue;
      for (int k = 0; k < nf[x]; k++) (gen ? gm1 : gm)[a][foe[x][k] >> 3] |= 1 << (foe[x][k] & 7);
    }
  }
}

static int block[2][MAX_BLOCK][2], nblock[2];
void rules_set_block(int kind, const int (*pair)[2], int n) {
  nblock[kind] = n < 0 ? 0 : n > MAX_BLOCK ? MAX_BLOCK : n;
  if (nblock[kind]) memcpy(block[kind], pair, nblock[kind] * sizeof block[0][0]);
}
static char paid[MAX_PEOPLE];  // 가둔 세력의 누군가를 이미 혐오함 -> 포로의 원한은 끝 (한 명당 한 쌍)
static int blocked(int kind, int a, int b) {
  for (int i = 0; i < nblock[kind]; i++) {
    const int *p = block[kind][i];
    if ((p[0] == a && p[1] == b) || (p[0] == b && p[1] == a)) return 1;
  }
  return 0;
}

void rules_begin(const Person *people, int n, const World *w, const Facts *h, const Config *c) {
  P = people; NP = n; W = w; H = h; C = *c;
  memset(by_id, 0, sizeof by_id);
  for (int i = 0; i < n; i++) if (people[i].id) by_id[people[i].id] = (short)(i + 1);
  build_grudges();
  memset(paid, 0, sizeof paid);
  for (int i = 0; i < n && i < MAN; i++) for (int k = 0; people[i].id && k < 8; k++) {
    int x = living(people[i].hate[k]);
    if (x > 0 && x < MAN && H->bond[i][x] & B_CAPTOR) paid[i] = 1;
  }
}

// ---- 점수 ----
static double max2(double a, double b) { return a > b ? a : b; }
static int ours(const Person *a, const Person *b) { return PLAYER >= 0 && a->faction == PLAYER && b->faction == PLAYER; }
// 친애의 만남(7·8 빼고): 가장 큰 것 하나
static double meet_like(int i, int j, double border, int *kind) {
  double same = MEET_SAME[H->same[i][j]], adj = MEET_NEAR[H->near_[i][j]], v = same; int f = H->fight[i][j], c = H->carry[i][j], mine = ours(&P[i], &P[j]);
  *kind = R_CITY;
  if (adj > v) { v = adj; *kind = R_NEAR; }
  if (border > v) { v = border; *kind = R_BORDER; }
  double plus = v > 0 ? v + 1 : 0, best = v;
  struct { int on, kind; double s; } t[] = {
    { f & (mine ? F_SORTIE : F_SORTIE | F_LATE), R_SORTIE, max2(plus, mine ? MEET_SORTIE_MINE : MEET_SORTIE) }, { c & F_HELP, R_HELP, max2(plus, MEET_HELP / 2) }, { c & F_BATTLE, R_BATTLE, max2(plus, MEET_BATTLE / 2) },
    { f & F_HELP, R_HELP, MEET_HELP }, { !mine && f & F_GO, R_SORTIE, MEET_GO_AI }, { f & F_BATTLE, R_BATTLE, MEET_BATTLE } };
  for (int k = 0; k < 6; k++) if (t[k].on && t[k].s > best) { best = t[k].s; *kind = t[k].kind; }
  return best;
}

static void score_like(const Person *a, const Person *b, int allied, int meet_kind, double other, Score *o) {
  int bond = H->bond[a - P][b - P];
  double join = a->join && b->join && diff(a->join, b->join) <= 2 ? MEET_JOIN : 0;
  double rank = same_rank(a, b) ? MEET_RANK : 0;
  int d = aff_dist(a, b), dd = diff(a->duty, b->duty), da = diff(a->amb, b->amb);
  double aff = d <= 3 ? 3 : d <= 10 ? 2.5 : d <= 18 ? 1.5 : d <= 26 ? 1 : d <= 33 ? 0.5 : 0;
  double ide = !C.ideology ? 0.5 : a->ideology && a->ideology == b->ideology ? 1 : 0;
  static const double step[5] = { 0, 0.5, 1, 2, 3 }, amb_near[5] = { 0, 0, 0, 0.25, 0.5 }, amb_far[5] = { 0, 0.25, 0.5, 1, 1.5 };
  double per = 4 - step[diff(a->hawk, b->hawk)] - step[dd] - diff(a->han, b->han) * 0.5 - (dd <= 1 ? amb_near : amb_far)[da];
  per = (per < 0 ? 0 : per) * PERSON_RATE;
  int ya = age_gap(a, b);
  double age = ya < 0 ? 0 : ya <= 5 ? 1 : ya <= 10 ? 0.5 : 0;
  double g = o->fit = aff + ide + per + age + (same_name(a->sur, b->sur) ? 0.5 : 0);

  double m = other + join + rank;
  if (other <= 0) {                        // 실제 만남이 없음: 같은 세력의 관직급·사관 동기만 드물게
    if (!allied || join + rank <= 0) return;
    o->fate = g >= FATE_FIT;
    if (g < REMOTE_FIT) return;
    o->remote = 1; m = MEET_REMOTE;
  }
  if (m > 10) m = 10;
  o->meet = m;

  // 사연: 묶음마다 가장 큰 것 하나. 겹침·친애의 친애는 근거가 모드 친애면 차수만큼 줄고, 근거 둘 중 깊은 쪽을 씀
  static const double shared_at[4] = { SHARED_SCORE, 3, 1.5, 0 }, chain_at[4] = { CHAIN_SCORE, 2.5, 1, 0 };
  double s1 = 0, s2 = 0, s3 = 0, s4 = 0; int r1 = 0, r2 = 0;
  int shared = 99, chain = 99, common = 0;  // 가장 얕은 차수, 99 = 없음 / 둘 다 혐오하는 사람이 있음
  for (int i = 0; i < 8; i++) {
    int x = around(a->like[i]), y = around(b->like[i]);
    int p = x >= 0 ? like_gen(b, P[x].id) : -1, q = x >= 0 ? like_gen(&P[x], b->id) : -1, t = y >= 0 ? like_gen(&P[y], a->id) : -1;
    #define DEEP(u, v) ((u) > (v) ? (u) : (v))
    if (p >= 0 && DEEP(p, a->like_gen[i]) < shared) shared = DEEP(p, a->like_gen[i]);
    if (q >= 0 && DEEP(q, a->like_gen[i]) < chain) chain = DEEP(q, a->like_gen[i]);
    if (t >= 0 && DEEP(t, b->like_gen[i]) < chain) chain = DEEP(t, b->like_gen[i]);
  }
  o->gen = 1;
  int deep = C.chained ? 9 : 3;  // 이 차수부터는 안 셈
  if (chain < deep) { s1 = C.chained ? CHAIN_SCORE : chain_at[chain]; r1 = R_CHAIN; o->gen = chain + 1; }
  if (shared < deep) { double v = C.chained ? SHARED_SCORE : shared_at[shared]; if (v >= s1) { s1 = v; r1 = R_SHARED; o->gen = shared + 1; } }
  for (int i = 0; C.chained && i < 8; i++) { int x = around(a->hate[i]); common |= x >= 0 && has(b->hate, P[x].id); }
  if (common && COMMON_SCORE >= s1) { s1 = COMMON_SCORE; r1 = R_COMMON; o->gen = 1; }
  if (kin(a, b)) { s1 = FAMILY_SCORE; r1 = R_FAMILY; o->gen = 1; }
  if (senior_pair(a, b)) r2 = R_SENIOR;
  else if (brawn_brain(a, b) || brawn_brain(b, a)) r2 = R_PAIR;
  else if (allied && similar(a, b)) r2 = R_SIMILAR;
  if (r2) s2 = r2 == R_SIMILAR ? SIMILAR_SCORE : PAIR_SCORE;
  if (nobody(a) && nobody(b)) s3 = NOBODY_SCORE;
  if (bond & B_CELL) s4 = CELL_SCORE;
  if (allied && (bond & B_MATE)) s4 = MATE_SCORE;
  o->story = s1 + s2 + s3 + s4;
  o->extra = r1 == R_FAMILY || s4 > 0 || !shared || !chain;  // 한도 +1칸

  if (o->story > 0) {
    double top = max2(max2(s1, s2), max2(s3, s4));
    o->like_reason = s4 == top ? (s4 == MATE_SCORE ? R_MATE : R_CELL) : s1 == top ? r1 : s3 > 0 && r2 == R_SIMILAR ? R_NOBODY : s2 == top ? r2 : R_NOBODY;  // 무명끼리와 능력 비슷이 겹치면 무명끼리로 부름
  } else {
    double best = other; int r = o->remote ? R_RANK : meet_kind;
    if (o->remote) best = m;
    if (aff > best) { best = aff; r = R_AFFINITY; }
    if (per > best) r = R_PERSON;
    o->like_reason = r;
  }
  double v = m + g + (m < g ? m : g) + o->story;
  if (v > LIKE_CAP) v = LIKE_CAP;
  if (friend_hates(a, b) || friend_hates(b, a)) v -= FOE_FRIEND;
  o->like = v;
}

static int foes(const Person *a, const Person *b) {  // 적 세력: 한쪽 우호도만 낮아도
  return serving(a) && serving(b) && a->faction != b->faction &&
         (W->friendly[a->faction][b->faction] <= C.enemy || W->friendly[b->faction][a->faction] <= C.enemy);
}
int rules_foes(const Person *a, const Person *b) { return foes(a, b); }
int rules_may_hate(int i, int j) { return !bound(&P[i], &P[j]) && !parent_child(&P[i], &P[j]) && !sibling(&P[i], &P[j]) && !blocked(1, i, j) && !(H->bond[i][j] & B_PEACE); }
// 사건 우선: 이번 반기에 내 사람을 처형한 세력의 무장과는, 그리고 등 돌렸거나 친애가 끊긴 두 사람은 적인 동안 친애를 안 만든다
static int barred(int i, int j) {
  const Person *a = &P[i], *b = &P[j];
  if (serving(b) && H->slain[i] >> b->faction & 1) return 1;
  if (serving(a) && H->slain[j] >> a->faction & 1) return 1;
  if (H->bond[i][j] & B_FADED) return 1;  // 멀어져 끊긴 두 사람은 그 반기에만
  return (H->bond[i][j] | H->bond[j][i]) & (B_TRAITOR | B_CUT) && foes(a, b);
}
static void score_hate(const Person *a, const Person *b, int allied, double border, int hab, int hba, Score *o) {
  int i = (int)(a - P), j = (int)(b - P);
  double m = max2(HATE_MEET * max2(MEET_SAME[H->same[i][j]], MEET_NEAR[H->near_[i][j]]), border > 0 ? HATE_BORDER : 0);
  int enemy = foes(a, b);
  if (enemy && H->carry[i][j] & F_FOE) m = max2(m, MEET_FOE / 2);
  if (enemy && H->fight[i][j] & F_FOE) m = max2(m, MEET_FOE);
  // 한쪽만 품는 원한. 이미 있는 방향이면 쓰지 않는다
  int ab = hab ? 0 : H->bond[i][j], ba = hba ? 0 : H->bond[j][i];
  if (paid[i]) ab &= ~B_CAPTOR;
  if (paid[j]) ba &= ~B_CAPTOR;
  int held = (ab | ba) & B_CAPTOR;
  if (held) m = max2(m, CAPTOR_MEET);
  int rank = allied && same_rank(a, b);
  if (rank && m < HATE_RANK) m = HATE_RANK;
  int tri = triangle(a, b);
  if (m <= 0 && !tri) return;
  int d = aff_dist(a, b), i1 = a->ideology, i2 = b->ideology;
  double aff = d >= 64 ? 3 : d >= 57 ? 2.5 : d >= 49 ? 1.5 : d >= 42 ? 1 : d >= 34 ? 0.5 : 0;
  double ide = !C.ideology ? 0.5 : (i1 == 1 && i2 == 2) || (i1 == 2 && i2 == 1) || (i1 == 6 && i2 == 3) || (i1 == 3 && i2 == 6) ? 1 : 0;
  static const double duty[5] = { 0.5, 1.5, 2.5, 3.5, 4 }, han[5] = { 0, 0, 1, 1, 1.5 };
  static const double amb_near[5] = { 0, 0, 0.25, 0.5, 0.75 }, amb_far[5] = { 0, 0.25, 0.5, 1, 1.5 };
  int dd = diff(a->duty, b->duty);
  double per = duty[dd] + han[diff(a->han, b->han)] + (dd <= 1 ? amb_near : amb_far)[diff(a->amb, b->amb)];
  per = (per > 4 ? 4 : per) * PERSON_RATE;
  double f = aff + ide + per, g = 0;
  if (tri && f < TRIANGLE_CLASH) { tri = 0; if (m <= 0) return; }
  int r = aff >= per && aff >= ide ? R_CLASH : per >= ide ? R_TEMPER : R_CREED;
  double old = max2(grudge_from(i, j), grudge_from(j, i));
  if (old > 0) { g = old; r = R_GRUDGE; }
  if (rank) { g = POST_SCORE; r = R_POST; }
  if (enemy && top3(a) >= RIVAL_TOP && top3(b) >= RIVAL_TOP && similar(a, b)) { g = RIVAL_SCORE; r = R_RIVAL; }
  int bit = held ? B_CAPTOR : (ab | ba) & B_LEFT;
  if (bit) {
    g = held ? CAPTOR_SCORE : LEFT_SCORE; r = held ? R_CAPTOR : R_LEFT;
    o->hate_from = (ab & bit ? 1 : 0) | (ba & bit ? 2 : 0); if (o->hate_from == 3) o->hate_from = 0;
  }
  if (tri) { g = TRIANGLE; r = R_TRIANGLE; o->hate_from = 0; }
  o->hmeet = m; o->clash = f; o->grudge = g; o->hate_reason = r;
  o->hate_min = g > 0 ? HATE_MIN : HATE_MIN_NG;
  o->hate = m + f + (m < f ? m : f) + g;
}

void rules_score(int i, int j, Score *o) {
  const Person *a = &P[i], *b = &P[j];
  memset(o, 0, sizeof *o);
  o->hate_min = HATE_MIN;
  if (bound(a, b)) return;
  int allied = serving(a) && serving(b) && a->faction == b->faction, both = serving(a) && serving(b);
  int ab = has(a->like, b->id), ba = has(b->like, a->id), hab = has(a->hate, b->id), hba = has(b->hate, a->id);
  double border = both && !allied && a->city > 0 && a->city < MAX_BASE && b->city > 0 && b->city < MAX_BASE && W->adj[a->city][b->city] ? MEET_BORDER : 0;
  int kind; double other = meet_like(i, j, border, &kind);
  o->fought = (H->fight[i][j] | H->carry[i][j]) & F_BATTLE ? 2 : H->fight[i][j] & F_GO && !ours(a, b) ? 1 : 0;
  int roam = a->status == ROAMING && b->status == ROAMING;
  if (roam) { other = MEET_SAME[H->same[i][j]]; kind = a->city == b->city ? R_CITY : R_NEAR; }  // 재야끼리는 가까운 도시까지 같은 도시로 침 (hist_facts)
  if ((both || (roam && other > 0)) && !hab && !hba && !(ab && ba) && !blocked(0, i, j) && !barred(i, j)) score_like(a, b, allied, kind, other, o);
  if (!both && roam) return;
  if (!ab && !ba && !(hab && hba) && !parent_child(a, b) && !sibling(a, b) && !blocked(1, i, j) && !(H->bond[i][j] & B_PEACE)) score_hate(a, b, allied, border, hab, hba, o);
}

// ---- 세력 하나 ----
// 느려지기: 세력 한 사람의 평균 친애(혐오)가 앞 값에 이를 때까지는 제 속도, 거기서 SLOW_WIDE 더 차면 end 배, 그 사이는 고르게 줄어든다
static const double SLOW_WIDE = 1.5, SLOW_HATE = 0.3, SLOW_HATE_WIDE = 0.3;
static double slow_down(int f, int hate) {
  double from = hate ? SLOW_HATE : C.like_from, wide = hate ? SLOW_HATE_WIDE : SLOW_WIDE, end = hate ? C.hate_end : C.like_end; int n = 0, sum = 0;
  if (end == 1) return 1;
  for (int i = 0; i < NP; i++) {
    if (P[i].faction != f || !person_eligible(&P[i])) continue;
    n++; for (int k = 0; k < 8; k++) sum += living(hate ? P[i].hate[k] : P[i].like[k]) >= 0;  // 살아 있는 상대만
  }
  double x = n ? (double)sum / n : 0;
  return x <= from ? 1 : x >= from + wide ? end : 1 - (1 - end) * (x - from) / wide;
}
static double quota_at(int n, int hi) {
  static const double t[][3] = { {0,0,0}, {5,0,0.625}, {10,0,1.25}, {40,2.2,3.3}, {100,3.8,6.6}, {160,5.45,9.8}, {200,6.5,11.9} };
  int i = 1; while (i < 6 && n > t[i][0]) i++;
  return t[i-1][hi+1] + (t[i][hi+1] - t[i-1][hi+1]) * (n - t[i-1][0]) / (t[i][0] - t[i-1][0]);
}
static int whole(double v, uint64_t *s) { int n = (int)v; return n + (rnd(s) < v - n); }

static int draw(const Cand *c, int n, uint64_t *s) {  // used=0 인 후보 중 비중대로 하나
  double sum = 0; for (int i = 0; i < n; i++) if (!c[i].used) sum += c[i].weight;
  if (sum <= 0) return -1;
  double x = rnd(s) * sum; int last = -1;
  for (int i = 0; i < n; i++) if (!c[i].used) { last = i; if ((x -= c[i].weight) <= 0) break; }
  return last;
}

static Pick *add_pick(Result *r, const Cand *c, int from, int to, int kind, int oneway, int reason) {
  static Pick spare;
  Pick *p = r->npick < MAX_PICK ? &r->pick[r->npick++] : &spare;
  p->a = from; p->b = to; p->kind = kind; p->oneway = oneway; p->reason = reason;
  p->score = c->score; p->meet = c->meet; p->fit = c->fit; p->story = c->story;
  p->gen = c->gen; p->war = kind ? 0 : c->war; p->extra = kind ? reason == R_TRIANGLE || reason == R_LEFT || reason == R_CAPTOR : c->extra;
  return p;
}
static int already(const Result *r, int a, int b) {
  for (int i = 0; i < r->npick; i++) if ((r->pick[i].a == a && r->pick[i].b == b) || (r->pick[i].a == b && r->pick[i].b == a)) return 1;
  return 0;
}

static char got[MAX_PEOPLE];             // 이번 반기에 새 친애를 받음 (모든 세력 함께)
static unsigned char hated[MAX_PEOPLE];  // 이번에 늘어난 혐오 칸

// 뽑힌 후보를 자리와 칸에 맞춰 확정. 받아들이면 1
static int take_like(Result *r, const Cand *c, double *room, uint64_t *s) {
  const Person *a = &P[c->a], *b = &P[c->b];
  if (got[c->a] || got[c->b]) return 0;
  double cost = 1 + 0.5 * (person_elite(a) + person_elite(b));
  if (*room < cost && rnd(s) >= *room / cost) return 0;
  int ab = has(a->like, b->id), ba = has(b->like, a->id), from = c->a, to = c->b, oneway = 0;
  if (ab || ba) {            // 한쪽만 있던 사이: 빠진 방향만
    oneway = 1; if (ab) { from = c->b; to = c->a; }
  } else if (rnd(s) < ONEWAY_P) {
    oneway = 1;
    int gap = top3(a) - top3(b), swap = 0;
    if (gap >= 12) swap = 1;                  // 낮은 쪽이 높은 쪽을
    else if (gap > -12) swap = senior_pair(a, b) ? a->birth <= b->birth : rnd(s) < 0.5;  // 후배가 선배를
    if (swap) { from = c->b; to = c->a; }
  }
  int limit = C.mod_like + c->extra;
  if (P[from].made_like >= limit || (!oneway && P[to].made_like >= limit)) return 0;
  if (count(P[from].like) >= C.slots || (!oneway && count(P[to].like) >= C.slots)) return 0;
  int reason = c->reason;
  if (reason == R_SENIOR && oneway && P[from].birth < P[to].birth) reason = R_ADMIRE;
  got[c->a] = got[c->b] = 1;
  *room -= cost; if (*room < 0) *room = 0;
  add_pick(r, c, from, to, 0, oneway, reason);
  return 1;
}
static int take_hate(Result *r, const Cand *c) {
  const Person *a = &P[c->a], *b = &P[c->b];
  int ab = has(a->hate, b->id), ba = has(b->hate, a->id), from = c->a, to = c->b, oneway = ab || ba || c->from;
  if (ab || c->from == 2) { from = c->b; to = c->a; }
  int limit = C.mod_hate + (c->reason == R_TRIANGLE || c->reason == R_LEFT || c->reason == R_CAPTOR);
  if (already(r, from, to)) return 0;
  if (count(P[from].hate) + hated[from] >= C.slots || P[from].made_hate + hated[from] >= limit) return 0;
  if (!oneway && (count(P[to].hate) + hated[to] >= C.slots || P[to].made_hate + hated[to] >= limit)) return 0;
  hated[from]++; if (!oneway) hated[to]++;
  add_pick(r, c, from, to, 1, oneway, c->reason);
  return 1;
}

// 전장 몫: 지금 뽑을 수 있는 후보에서 함께 싸운 쌍의 비중 합이 C.war 만큼 되게 올린다. 이미 넘으면 그대로 (깎지 않음)
static void lift_war(Cand *c, int n) {
  double w[2] = {0};
  for (int i = 0; i < n; i++) if (!c[i].used) w[c[i].war != 0] += c[i].weight;
  if (C.war <= 0 || w[0] <= 0 || w[1] <= 0) return;
  double up = C.war / (1 - C.war) * w[0] / w[1];
  if (up > WAR_MAX) up = WAR_MAX;
  if (up > 1) for (int i = 0; i < n; i++) if (!c[i].used && c[i].war) c[i].weight *= (float)up;
}

// 같은 이름만 몰리지 않게: 방금 뽑힌 이름의 남은 후보 비중을 낮춘다. n번째일수록 더 (시험 사연은 그대로)
static void fade_same(Cand *c, int n, int reason, int *seen) {
  double x = SAME_STEP[seen[reason] > 4 ? 4 : seen[reason]]; seen[reason]++;
  if (!boosted(reason)) for (int i = 0; i < n; i++) if (c[i].reason == reason) c[i].weight *= (float)x;
}

static void run_faction(Result *r, Faction *fc, int mine, Cand *l, int nl, Cand *h, int nh, Cand *t, int nt, uint64_t *s) {
  int n = fc->members;
  double lo = quota_at(n, 0), hi = quota_at(n, 1), total = lo + (hi - lo) * rnd(s);
  double w = rnd(s); fc->wind = !C.winds ? 0 : w < 0.15 ? -1 : w < 0.30 ? 1 : 0;
  total *= fc->wind < 0 ? 0.5 : fc->wind > 0 ? 1.5 : 1;
  double hs = 0.10 + (n - 100) * 0.0005; hs = hs < 0.10 ? 0.10 : hs > 0.15 ? 0.15 : hs;
  for (int k = 0; k < 2; k++) fc->pace[k] = (float)slow_down(fc->id, k);
  double hm = total * (mine ? C.hate_mine : C.hate_ai) * fc->pace[1];
  fc->like_quota = whole(total * (1 - hs) * (mine ? C.like_mine : C.like_ai) * fc->pace[0], s);
  int any = whole(hm * 0.10, s), own_only = whole(hm * (hs - 0.10), s);  // 큰 세력에서 늘어난 혐오는 같은 세력끼리만
  fc->hate_quota = any + own_only;
  fc->hate_cand = nh;

  // 친애 1: 문턱 이상 중 통과 확률을 거친 쌍
  for (int i = 0; i < nl; i++) {
    if (l[i].score >= LIKE_MIN) fc->like_cand++;
    if (rnd(s) >= l[i].pass) l[i].used = 1;
    else if (l[i].score < LIKE_MIN) l[i].used = 2;  // 2 = 통과했지만 낮은 점수: 자리가 남을 때만
  }
  double room = fc->like_quota; int seen[R_COUNT] = {0};
  for (int i = 0; i < nl; i++) fc->war_cand += l[i].war && l[i].score >= LIKE_MIN;
  lift_war(l, nl);
  if (nt && rnd(s) < (boosted(R_FATE) ? 1 : 1 - pow(1 - FATE_P, fc->like_quota))) take_like(r, &t[(int)(rnd(s) * nt)], &room, s);  // 뜻밖의 인연, 한 쌍까지
  while (room > 0) {
    int k = draw(l, nl, s); if (k < 0) break;
    l[k].used = 1;
    if (take_like(r, &l[k], &room, s)) fade_same(l, nl, l[k].reason, seen);
  }
  // 친애 2: 남은 자리는 부족 수의 3배(최소 4)만큼 높은 점수부터 모은 풀에서
  if (room > 0) {
    int want = 3 * (int)ceil(room), left = 0; if (want < 4) want = 4;
    double floor = LIKE_FLOOR;
    for (int i = 0; i < nl; i++) if (l[i].used == 2) { if (got[l[i].a] || got[l[i].b]) l[i].used = 1; else left++; }
    if (left > want) {  // want 번째로 높은 점수까지, 동점은 모두 넣음
      double under = 99;
      for (int have = 0; have < want; ) {
        floor = 0;
        for (int i = 0; i < nl; i++) if (l[i].used == 2 && l[i].score < under && l[i].score > floor) floor = l[i].score;
        for (int i = 0; i < nl; i++) have += l[i].used == 2 && l[i].score == (float)floor;
        under = floor;
      }
    }
    for (int i = 0; i < nl; i++) if (l[i].used == 2 && l[i].score >= floor) l[i].used = 0;
    lift_war(l, nl);
    fc->pooled = 1;
    while (room > 0) {
      int j = draw(l, nl, s); if (j < 0) break;
      l[j].used = 1;
      if (take_like(r, &l[j], &room, s)) fade_same(l, nl, l[j].reason, seen);
    }
  }
  // 바닥 보장: 여러 반기 동안 새 친애가 없던 세력은 9점 이상 후보에서 한 쌍 (정예여도 자리 걱정 없이)
  if (C.floor > 0 && H->dry[fc->id] >= C.floor && r->npick == fc->first && (mine ? C.like_mine : C.like_ai) > 0) {
    for (int i = 0; i < nl; i++) l[i].used = 0;
    while (r->npick == fc->first) {
      int k = draw(l, nl, s); if (k < 0) break;
      double plenty = 9; l[k].used = 1;
      fc->helped = take_like(r, &l[k], &plenty, s);
    }
  }
  // 혐오: 비중대로 하나씩
  for (int i = 0; i < nh; i++) h[i].used = 0;
  while (any + own_only > 0) {
    int k = draw(h, nh, s); if (k < 0) break;
    h[k].used = 1;
    if (h[k].cross && !any) continue;
    if (!take_hate(r, &h[k])) continue;
    if (!h[k].cross && own_only) own_only--; else any--;
  }
}

int person_related(const Person *p) { return p->id && (p->slot < OLD_MAN || (p->slot >= NEW_MAN && p->slot < MAN && !p->hired)); }
int person_eligible(const Person *p) {
  if (!serving(p) || !person_related(p)) return 0;
  return p->status == 1 ? C.rulers : top3(p) >= WEAK_LIMIT;
}

static int by_owner(const void *x, const void *y) { return (int)((const Cand *)x)->owner - (int)((const Cand *)y)->owner; }
static int range(const Cand *c, int n, int f, int *first) {
  int i = 0; while (i < n && c[i].owner < f) i++;
  *first = i;
  while (i < n && c[i].owner == f) i++;
  return i - *first;
}

// 친애 후보의 통과 확률과 추첨 비중
static void like_odds(Cand *c, const Person *a, const Person *b, const Score *q, int cross, double least) {
  static const double again[10] = { 1, 1.1, 1.2, 1.4, 1.6, 1.8, 2, 2.3, 2.6, 3 };  // 떨어진 쌍 보정: 떨어진 반기 수마다
  int x = count(a->like), y = count(b->like), more = x > y ? x : y, less = x < y ? x : y, n = q->like >= AGAIN_MIN ? H->miss[a - P][b - P] : 0;
  double pass = 0.75 + (q->like - 14) * 0.03; if (pass > 0.95) pass = 0.95;
  if (more >= 4) pass *= more == 4 ? 0.9 : more == 5 ? 0.8 : more == 6 ? 0.7 : 0.6;
  double soft = clerk(a) || clerk(b) ? C.clerk : 1, v = q->like - least + 6, luck = again[n > 9 ? 9 : n]; if (v < 1) v = 1;
  c->pass = (float)(pass * soft * (luck > AGAIN_PASS ? AGAIN_PASS : luck) * (cross ? CROSS_PASS : 1) * (q->remote ? REMOTE_PASS : 1));
  c->weight = (float)(pow(v, 1.5) * luck * (less <= 1 ? 1.2 : less == 2 ? 1.1 : 1.0) * (q->like < least ? soft : 1));
  c->war = (unsigned char)q->fought;
  if (boosted(q->like_reason) || (q->fought && boosted(R_BATTLE))) { c->pass = 1; c->weight *= BOOST_WEIGHT; }
}
// 재야끼리의 친애: 게임 전체를 묶어 아주 드물게
static void run_roaming(Result *r, uint64_t *s) {
  static Cand t[4000]; int n = 0; double room = whole(C.roam, s);
  if (room <= 0 || r->nfaction >= MAX_FACTION) return;
  Faction fc = { .id = 0, .like_quota = (int)room, .first = r->npick, .pace = { 1, 1 } };
  for (int i = 1; i < MAN && i < NP; i++) {
    if (P[i].status != ROAMING || !person_related(&P[i]) || top3(&P[i]) < WEAK_LIMIT) continue;
    fc.members++;
    for (int j = i + 1; j < MAN && j < NP; j++) {
      if (P[j].status != ROAMING || !person_related(&P[j]) || top3(&P[j]) < WEAK_LIMIT || !H->same[i][j] || n >= 4000) continue;
      Score q; rules_score(i, j, &q);
      if (q.like < ROAM_MIN) continue;
      Cand c = { .a = (short)i, .b = (short)j, .reason = (unsigned char)q.like_reason, .score = (float)q.like, .meet = (float)q.meet, .fit = (float)q.fit,
                 .story = (float)q.story, .gen = (unsigned char)q.gen, .extra = (unsigned char)q.extra };
      like_odds(&c, &P[i], &P[j], &q, 0, ROAM_MIN);
      if (rnd(s) < c.pass) t[n++] = c;
    }
  }
  fc.like_cand = n; r->roam_men = fc.members; r->roam_pairs = n;
  while (room > 0) { int k = draw(t, n, s); if (k < 0) break; t[k].used = 1; take_like(r, &t[k], &room, s); }
  fc.npick = r->npick - fc.first;
  if (fc.npick) r->faction[r->nfaction++] = fc;
}
static int last_nl;
int rules_missed(const Result *r, uint16_t (*out)[2], int max) {
  int n = 0;
  for (int i = 0; i < last_nl && n < max; i++)
    if (lc[i].score >= AGAIN_MIN && !already(r, lc[i].a, lc[i].b)) { out[n][0] = (uint16_t)lc[i].a; out[n][1] = (uint16_t)lc[i].b; n++; }
  return n;
}
double fixed_luck(uint64_t x) {
  x += 0x9E3779B97F4A7C15ull; x = (x ^ x >> 30) * 0xBF58476D1CE4E5B9ull; x = (x ^ x >> 27) * 0x94D049BB133111EBull; x ^= x >> 31;
  return (double)(x >> 11) / 9007199254740992.0;
}
typedef struct { double key; int i; } Draw;
static int by_key(const void *x, const void *y) { double a = ((const Draw *)x)->key, b = ((const Draw *)y)->key; return (a < b) - (a > b); }
int rules_losers(const Result *r, int f, uint64_t salt, Pick *out, int max) {
  static Draw d[MAX_CAND]; int n = 0;
  for (int i = 0; i < last_nl; i++) {
    const Cand *c = &lc[i];
    if (c->owner != f || c->cross || c->score < LIKE_MIN || already(r, c->a, c->b)) continue;
    double u = fixed_luck(salt ^ (uint64_t)c->a << 11 ^ (uint64_t)c->b);  // 비중대로 하나씩 뽑는 것과 같은 순서. 점수가 높을수록 앞
    d[n].key = log(u + 1e-18) / pow(c->score - 10, 1.5); d[n++].i = i;
  }
  qsort(d, n, sizeof *d, by_key);
  if (n > max) n = max;
  for (int i = 0; i < n; i++) {
    const Cand *c = &lc[d[i].i];
    out[i] = (Pick){ .a = c->a, .b = c->b, .reason = c->reason, .score = c->score, .meet = c->meet, .fit = c->fit, .story = c->story, .gen = c->gen, .extra = c->extra, .war = c->war };
  }
  return n;
}
// 군주와 부하의 혐오는 쌍마다 한 번만 판정: 게임 한 판 안에서는 늘 같은 답이 나온다
static int ruler_verdict(const Person *a, const Person *b) {
  uint64_t lo = a->id < b->id ? a->id : b->id, hi = a->id < b->id ? b->id : a->id, x = ((uint64_t)W->seed << 32 | lo << 16 | hi) * 0x9E3779B97F4A7C15ull | 1;
  for (int i = 0; i < 6; i++) rnd(&x);
  return rnd(&x) < RULER_HATE_P;
}
void rules_run(const Person *people, int n, const World *w, const Facts *h, const Config *cfg, int player, uint64_t seed, Result *r) {
  static short m[MAX_PEOPLE];
  static unsigned char owner[MAX_FACTION][MAX_FACTION];
  int size[MAX_FACTION] = {0}, cnt = 0, nl = 0, nh = 0, nt = 0;
  memset(r, 0, sizeof *r); memset(got, 0, sizeof got); memset(hated, 0, sizeof hated);
  PLAYER = player;
  rules_begin(people, n, w, h, cfg);
  uint64_t rs = seed | 1, *s = &rs; for (int i = 0; i < 8; i++) rnd(s);
  for (int i = 0; i < n; i++) if (person_eligible(&P[i])) { m[cnt++] = (short)i; size[P[i].faction]++; }
  for (int f = 0; f < MAX_FACTION; f++) for (int g = f; g < MAX_FACTION; g++) {  // 타 세력 쌍은 누구의 자리인지
    int big = size[f] >= size[g] ? f : g, small = big == f ? g : f;
    owner[f][g] = owner[g][f] = (unsigned char)(size[small] >= SIMILAR_SIZE * size[big] && rnd(s) < 0.5 ? small : big);
  }

  for (int i = 0; i < cnt; i++) for (int j = i + 1; j < cnt; j++) {
    const Person *a = &P[m[i]], *b = &P[m[j]];
    Score q; rules_score(m[i], m[j], &q);
    if (q.like <= 0 && q.hate <= 0 && !q.fate) continue;
    int cross = a->faction != b->faction;
    if (!cross && q.hate >= q.hate_min && (a->status == 1 || b->status == 1) && !ruler_verdict(a, b)) q.hate = 0;  // 군주와 부하
    if (q.hate >= q.hate_min && q.hate_reason == R_TRIANGLE) q.like = q.fate = 0;  // 같은 이성을 친애해 '친애 겹침'도 붙으므로 삼각관계가 우선
    if (q.like >= LIKE_MIN && q.hate >= q.hate_min) {  // 둘 다 넘음: 3점 차 이상일 때만 한쪽
      double d = (q.like - 14) - (q.hate - q.hate_min);
      if (d < BOTH_GAP) q.like = 0;
      if (d > -BOTH_GAP) q.hate = 0;
    }
    Cand c = { m[i], m[j], 0, 0, owner[a->faction][b->faction], (unsigned char)cross, 0, 0, 1, 1, 0, 0, 0, 1, 0, 0 };
    if (q.like >= LIKE_FLOOR && nl < MAX_CAND) {
      like_odds(&c, a, b, &q, cross, LIKE_MIN);
      c.reason = (unsigned char)q.like_reason; c.score = (float)q.like;
      c.meet = (float)q.meet; c.fit = (float)q.fit; c.story = (float)q.story;
      c.gen = (unsigned char)q.gen; c.extra = (unsigned char)q.extra;
      lc[nl++] = c; c.gen = 1; c.extra = c.war = 0;
    }
    if (q.fate && nt < MAX_CAND) {
      c.reason = kin(a, b) ? R_FAMILY : R_FATE; c.score = (float)q.fit; c.meet = 0; c.fit = (float)q.fit; c.story = 0;
      fc_[nt++] = c;
    }
    if (q.hate >= q.hate_min && nh < MAX_CAND) {
      c.from = (unsigned char)q.hate_from;
      c.reason = (unsigned char)q.hate_reason; c.score = (float)q.hate; c.pass = 1; c.weight = (float)(q.hate - q.hate_min + 6);
      c.meet = (float)q.hmeet; c.fit = (float)q.clash; c.story = (float)q.grudge;
      if (q.hate_reason == R_TRIANGLE) c.weight *= TRIANGLE_WEIGHT;
      if (boosted(q.hate_reason)) c.weight *= BOOST_WEIGHT;
      hc[nh++] = c;
    }
  }
  // 포로는 가둔 세력을 향한 원한만 (자리는 가둔 세력 몫)
  for (int i = 1; i < n && i < MAN; i++) {
    if (P[i].status != 6 || !person_related(&P[i]) || top3(&P[i]) < WEAK_LIMIT) continue;
    for (int j = 0; j < cnt; j++) {
      if (!(H->bond[i][m[j]] & B_CAPTOR)) continue;
      Score q; rules_score(i, m[j], &q);
      if (q.hate < q.hate_min || q.hate_reason != R_CAPTOR || nh >= MAX_CAND) continue;
      Cand c = { (short)i, m[j], R_CAPTOR, 0, (unsigned char)P[m[j]].faction, 1, (unsigned char)q.hate_from, (float)q.hate, 1,
                 (float)(q.hate - q.hate_min + 6), (float)q.hmeet, (float)q.clash, (float)q.grudge, 0, 1, 0 };
      if (boosted(R_CAPTOR)) c.weight *= BOOST_WEIGHT;
      hc[nh++] = c;
    }
  }
  // 포로의 원한은 한 명당 상대 하나만 남긴다 (비중대로 무작위)
  static double total[MAX_PEOPLE]; static int keep[MAX_PEOPLE];
  memset(total, 0, sizeof total);
  #define WHO(c) ((c)->from == 2 ? (c)->b : (c)->a)
  for (int i = 0; i < nh; i++) if (hc[i].reason == R_CAPTOR) {
    int x = WHO(&hc[i]);
    total[x] += hc[i].weight;
    if (rnd(s) * total[x] < hc[i].weight) keep[x] = i;
  }
  int left = 0;
  for (int i = 0; i < nh; i++) if (hc[i].reason != R_CAPTOR || keep[WHO(&hc[i])] == i) hc[left++] = hc[i];
  nh = left;
  qsort(lc, nl, sizeof *lc, by_owner); qsort(hc, nh, sizeof *hc, by_owner); qsort(fc_, nt, sizeof *fc_, by_owner);

  // 보여주는 순서는 내 세력 먼저, 뽑는 순서는 무작위 (타 세력 쌍에서 앞 세력만 유리하지 않게)
  int order[MAX_FACTION], k = 0;
  for (int f = 0; f < MAX_FACTION; f++) if (size[f]) order[k++] = f;
  for (int i = k - 1; i > 0; i--) { int j = (int)(rnd(s) * (i + 1)), t = order[i]; order[i] = order[j]; order[j] = t; }
  static Faction done[MAX_FACTION]; memset(done, 0, sizeof done);
  for (int i = 0; i < k; i++) {
    int f = order[i], l0, h0, t0;
    int ln = range(lc, nl, f, &l0), hn = range(hc, nh, f, &h0), tn = range(fc_, nt, f, &t0);
    Faction *fc = &done[f];
    fc->id = f; fc->members = size[f]; fc->first = r->npick;
    run_faction(r, fc, f == player, lc + l0, ln, hc + h0, hn, fc_ + t0, tn, s);
    fc->npick = r->npick - fc->first;
  }
  if (player >= 0 && player < MAX_FACTION && size[player]) r->faction[r->nfaction++] = done[player];
  for (int f = 0; f < MAX_FACTION; f++) if (size[f] && f != player) r->faction[r->nfaction++] = done[f];
  last_nl = nl;
  run_roaming(r, s);
}

// ---- 무장 기록 읽는 법 (게임에서 대조해 확인한 위치) ----
static int u16(const uint8_t *o, int a) { return o[a] | o[a + 1] << 8; }
static int level(const uint8_t *o, int k) {  // 성향 원값 -20~20 -> 1~5
  int v = (int16_t)u16(o, 0x16A + 2 * k), l = (v + 30) / 10;
  return l < 1 ? 1 : l > 5 ? 5 : l;
}
void person_parse(Person *p, int slot, const uint8_t *o, const int *faction_of) {
  memset(p, 0, sizeof *p);
  p->slot = slot; p->faction = -1;
  for (int i = 0; i < 7; i++) { p->sur[i] = (uint16_t)u16(o, 0x12 + 2 * i); p->given[i] = (uint16_t)u16(o, 0x20 + 2 * i); }
  if (!p->sur[0] && !p->given[0]) return;
  p->id = (uint16_t)u16(o, 0x10);
  p->status = o[0xE6]; p->city = o[0xE2]; p->sex = o[0xA9]; p->post = o[0xE7];
  if (o[0xE0] < MAX_FACTION) p->faction = faction_of[o[0xE0]];
  p->ldr = o[0xEC]; p->war = o[0xED]; p->intl = o[0xEE]; p->pol = o[0xEF]; p->chm = o[0xF0];
  p->birth = u16(o, 0xAC); p->join = u16(o, 0x166); p->clan = u16(o, 0xB2);
  p->affinity = o[0xBE]; p->ideology = o[0x14C];
  p->hawk = level(o, 0); p->duty = level(o, 1); p->han = level(o, 8); p->amb = level(o, 9);
  p->father = (uint16_t)u16(o, 0xB4); p->mother = (uint16_t)u16(o, 0xB6);
  p->spouse = (uint16_t)u16(o, 0xBA); p->sworn = (uint16_t)u16(o, 0xBC);
  for (int i = 0; i < 8; i++) { p->like[i] = (uint16_t)u16(o, 0xC0 + 2 * i); p->hate[i] = (uint16_t)u16(o, 0xD0 + 2 * i); }
  if (slot < OLD_MAN) return;
  p->hired = (u16(o, 0x15E) & 0x6000) != 0;  // 0x4000 고용무장, 0x2000 이민족 (196년 자료에서 확인)
  p->clan = 0;  // 만든 무장끼리 가문 번호가 같아도 가족으로 안 봄. 부모·형제·배우자로만
  uint16_t *who[4] = { &p->father, &p->mother, &p->spouse, &p->sworn };
  for (int i = 0; i < 4; i++) if (*who[i] == 0xFFFF) *who[i] = 0;
}
