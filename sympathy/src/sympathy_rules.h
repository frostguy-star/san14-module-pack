#pragma once
// Sympathy 규칙 계산에서 주고받는 것
#include <stdint.h>
#include <stddef.h>
#include <wchar.h>

#define MAX_PEOPLE 1851
#define OLD_MAN 1101        // 역사 무장과 고대·특전은 순번 1~1100
#define NEW_MAN 1401        // 직접 만든 무장, DLC 무장, 발탁 무장, 고용무장은 여기부터 (그 사이는 이민족과 이벤트 인물)
#define MAN 1847            // 관계를 만드는 무장은 순번 1~1846 가운데 person_related 인 사람
#define MAX_FACTION 52
#define MAX_PICK 400
#define ROAMING 5            // 신분: 재야 (8 미발견은 제외)

typedef struct {          // people[순번]. id == 0 이면 빈 자리
  int slot; uint16_t id;
  uint16_t sur[8], given[8];
  int faction;            // 세력 번호, 없으면 -1
  int status;             // 1 군주, 2~4 세력 소속, 9 사망
  int city;               // 소속 거점
  int sex, post;          // 1 여성 / 관직 번호 (0 없음)
  int ldr, war, intl, pol, chm, birth, join, clan, affinity, ideology;
  int hawk, duty, han, amb;  // 1~5
  int hired;              // 고용무장이나 이민족
  uint16_t father, mother, spouse, sworn, like[8], hate[8];
  uint8_t like_gen[8];    // 친애 칸마다 0 게임 원래 것, 1 모드가 만듦, 2 이상은 모드 친애를 근거로 이어진 차수
  int made_like, made_hate;  // 모드가 채운 칸 수 (친애는 살아 있는 상대만)
} Person;

enum { R_CITY, R_NEAR, R_BORDER, R_SORTIE, R_BATTLE, R_HELP, R_RANK, R_AFFINITY, R_IDEA, R_PERSON,
       R_FAMILY, R_SHARED, R_CHAIN, R_SENIOR, R_ADMIRE, R_PAIR, R_SIMILAR, R_NOBODY, R_MATE, R_CELL, R_FATE, R_COMMON,
       R_GRUDGE, R_TRIANGLE, R_RIVAL, R_POST, R_LEFT, R_CAPTOR, R_CLASH, R_CREED, R_TEMPER, R_COUNT };
extern const wchar_t *reason_name[R_COUNT];

// kind 0 친애, 1 혐오. oneway 면 a -> b
typedef struct { int a, b, kind, oneway, reason; float score, meet, fit, story; int gen, extra, war; } Pick;  // war = 1 함께 출진(다른 세력), 2 같은 전장, fit = 궁합/불화, story = 사연/원한, gen = 새 친애의 차수, extra = 칸 넘기 +1
typedef struct { int id, members, like_quota, hate_quota, like_cand, hate_cand, pooled, wind, first, npick, helped, war_cand; float pace[2]; } Faction;  // id 0 = 재야, helped = 바닥 보장으로 생김, pace = 느려진 정도(친애, 혐오. 1 = 안 느려짐)
typedef struct { int nfaction, npick, roam_men, roam_pairs; Faction faction[MAX_FACTION]; Pick pick[MAX_PICK]; } Result;

// 무장 밖의 게임 자료
#define MAX_BASE 70
typedef struct {
  uint8_t adj[MAX_BASE][MAX_BASE];              // 맞닿은 거점
  uint8_t friendly[MAX_FACTION][MAX_FACTION];    // 세력 우호도 0~200
  uint32_t seed;                                 // 게임 한 판의 번호 (군주 혐오 판정을 한 판 내내 같게)
} World;

// 기록에서 뽑은 사실 (표는 [순번][순번])
// 같은 턴 출진, 같은 전장 3순(이어지면 반기마다 갱신), 원군, 적과 맞섬 / 다른 세력용: 두 순 안에 따라 나가 같은 도시권에 있었음, 두 순 안에 따라 나감
enum { F_SORTIE = 1, F_BATTLE = 2, F_HELP = 4, F_FOE = 8, F_GO = 16, F_LATE = 32 };
enum { B_MATE = 1, B_CELL = 2, B_LEFT = 4, B_CAPTOR = 8, B_TRAITOR = 16, B_CUT = 32, B_FADED = 64, B_PEACE = 128 };  // 옛 동료, 포로 동기, [a][b] b가 등 돌림(3년), [a][b] b네 세력이 a를 가둠, 등 돌림(기한 없이), 모드가 친애를 끊은 쌍, 이번 반기에 소원으로 끊은 쌍, 인연첩으로 혐오를 지운 쌍(혐오를 다시 안 만듦)
typedef struct {
  int months;                                                     // 최근 6달 중 기록이 있는 달
  uint8_t same[MAN][MAN], near_[MAN][MAN];                        // 같은 도시, 아군 이웃 도시였던 달 수
  uint8_t fight[MAN][MAN], carry[MAN][MAN], bond[MAN][MAN];       // 이번 6달, 그 전 6달, 이동과 포로
  uint8_t miss[MAN][MAN];                                         // 후보였지만 안 맺어진 반기 수
  uint8_t dry[MAX_FACTION];                                       // 세력마다 새 친애가 없던 반기가 이어진 수
  uint64_t slain[MAN];                                            // 이번 반기에 내 가족·의형제·친애 상대를 처형한 세력들 (1 << 세력)
  short left_at[MAN];                                             // 스스로 다른 세력으로 옮긴 순, 없으면 -1
} Facts;

// 설정 파일에서 바꾸는 값
typedef struct {
  double like_mine, like_ai, hate_mine, hate_ai; // 생성량 배수 (1 = 기본)
  double clerk;                                  // 비전투형이 낀 친애의 확률 배수
  double war;                                    // 전장 몫: 새 친애 중 함께 싸운 쌍이 이만큼 되게 추첨 비중을 올림 (0 = 끔)
  int slots;                                     // 전체 칸 상한 7 또는 8
  int rulers, ideology, winds;                   // 군주 포함 / 주의 반영 / 풍년·흉년
  int enemy;                                     // 우호도가 이 이하면 적 세력
  int floor;                                     // 새 친애가 이만큼 연속으로 없던 세력에 한 쌍 (0 = 끔)
  double roam;                                   // 재야끼리의 친애, 게임 전체에서 반기마다 몇 쌍
  int mod_like, mod_hate;                        // 모드가 한 사람에게 채우는 칸 (특별한 사연은 +1)
  double like_from, like_end;                    // 세력 한 사람의 평균 친애가 like_from 을 넘으면 차츰 느려져, 1.5명 더 차면 like_end 배 (1 = 안 느려짐)
  double hate_end;                               // 혐오는 평균 0.3명부터 0.6명까지 (1 = 안 느려짐)
  int chained;                                   // 비우고 빨리 쌓기: 모드가 만든 친애로 이어진 인연도 점수를 줄이지 않고, 공동의 적을 셈
  uint32_t boost;                                // 빠른 시험: 잘 뜨게 할 이유들 (1 << R_...). 평소 0
} Config;
extern const Config config_default;

#define MAX_BLOCK 64
// 만들지 않을 쌍 (순번 두 개씩). kind 0 친애, 1 혐오
void rules_set_block(int kind, const int (*pair)[2], int n);

// 두 사람의 점수. 후보가 아니면 like, hate 가 0
typedef struct {
  double like, meet, fit, story;                 // 친애 = 만남 + 궁합 + 작은 값 + 사연
  double hate, hmeet, clash, grudge, hate_min;   // 혐오 = 만남 + 불화 + 작은 값 + 원한
  int fought, hate_from;                         // 함께 싸움 (1 다른 세력의 함께 출진, 2 같은 전장) / 혐오 방향 0 서로, 1 a가 b를, 2 b가 a를
  int like_reason, hate_reason, remote, fate, gen, extra;    // remote: 멀리 있는 같은 관직급·사관 동기, fate: 뜻밖의 인연 대상
} Score;
void rules_begin(const Person *people, int n, const World *w, const Facts *h, const Config *c);
void rules_score(int a, int b, Score *out);

int rules_foes(const Person *a, const Person *b);      // 적 세력끼리인가 (rules_begin 뒤에)
int person_bound(const Person *a, const Person *b);    // 배우자나 의형제
int rules_may_hate(int a, int b);                      // 혐오를 만들어도 되는 사이인가: 의형제·배우자·부모자식·형제와 '혐오 막기' 쌍은 아님
int person_dear(const Person *a, const Person *x);     // x 가 a 의 가족·의형제·배우자·친애 상대인가 (a 가 x 를 혐오하면 아님)
int person_related(const Person *p);                   // 모드가 다루는 무장인가: 고용무장, 이민족, 이벤트 인물은 뺌
int person_eligible(const Person *p);
int person_elite(const Person *p);
void rules_run(const Person *people, int n, const World *w, const Facts *h, const Config *c, int player_faction, uint64_t seed, Result *out);

// 바로 앞 rules_run 에서 19점을 넘었지만 안 맺어진 쌍. 개수를 돌려준다
int rules_missed(const Result *r, uint16_t (*out)[2], int max);
// 바로 앞 rules_run 에서 문턱을 넘고도 떨어진, 세력 f 안의 친애 쌍을 인연첩 목록에 잘 뜨는 순서로. 순서는 salt 와 두 사람만으로 정해져 다시 뽑아도 거의 같다
int rules_losers(const Result *r, int f, uint64_t salt, Pick *out, int max);
double fixed_luck(uint64_t x);                         // 같은 x 면 늘 같은 0~1


// 게임의 무장 기록(0x1F0 바이트)을 Person으로. faction_of: 군단 번호 -> 세력 (없으면 -1)
void person_parse(Person *p, int slot, const uint8_t *o, const int *faction_of);
