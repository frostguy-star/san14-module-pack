// 턴 기록에서 두 사람이 함께한 것을 뽑는다. 괄호 번호는 점수표(점수표.html)의 번호.
#include <string.h>
#include "sympathy_history.h"

#define HALF        18      // 6달
#define FIELD       3       // 같은 전장이 되려면 함께 있어야 하는 순 (다음 반기에 이어질 때도)
#define LATE        2       // 이만큼 늦게 따라 나간 것까지 함께 출진으로 침 (다른 세력만)
#define MATE_MONTHS 3       // 이만큼 같은 성에 있어야 동료
#define REUNION     (2 * YEAR)  // (23)(24) 유효 기간
#define RESENT      (3 * YEAR)  // (29)(30) 유효 기간

static Snap ring[HIST];

void hist_clear(void) { memset(ring, 0, sizeof ring); }
void hist_blank(Snap *s) { memset(&s->man[OLD_MAN], 0, (MAN - OLD_MAN) * sizeof(Seen)); for (int i = OLD_MAN; i < MAN; i++) s->man[i].faction = 255; }
void hist_put(const Snap *s) {  ring[s->when % HIST] = *s; }
const Snap *hist_at(int when) {
  const Snap *s = when >= 0 ? &ring[when % HIST] : 0;
  return s && s->magic == SNAP_MAGIC && s->when == when ? s : 0;
}
static int serves(const Seen *m) { return m->status >= 1 && m->status <= 4 && m->faction != 255; }
int hist_differs(const Snap *a, const Snap *b, int *active) {
  int d = 0, n = 0;
  for (int i = 1; i < MAN; i++) {
    const Seen *x = &a->man[i], *y = &b->man[i];
    if (!serves(x) && !serves(y)) continue;
    n++;
    d += x->faction != y->faction || x->status != y->status || x->city != y->city ? 2 : memcmp(x->abil, y->abil, 5) != 0;
  }
  if (active) *active = n;
  return d / 2;
}

// 그 달의 마지막 기록 (month = when / 3)
static const Snap *of_month(int month, int now) {
  for (int w = month * 3 + 2; w >= month * 3; w--) if (w <= now && hist_at(w)) return hist_at(w);
  return 0;
}

void hist_average(int now, Person *people, int n) {
  for (int i = 0; i < n && i < MAN; i++) {
    int sum[5] = {0}, k = 0;
    if (!people[i].id) continue;
    for (int m = 0; m < 12; m++) {
      const Snap *s = of_month(now / 3 - m, now);
      if (!s || !s->man[i].abil[0]) continue;
      k++; for (int j = 0; j < 5; j++) sum[j] += s->man[i].abil[j];
    }
    if (!k) continue;
    int *to[5] = { &people[i].ldr, &people[i].war, &people[i].intl, &people[i].pol, &people[i].chm };
    for (int j = 0; j < 5; j++) *to[j] = (sum[j] + k / 2) / k;
  }
}

// 한 사람의 이동: 지금 세력에 들어온 때, 스스로 떠난 때, 포로였던 때
typedef struct { int joined, left, left_faction, left_city; } Move;

static void read_moves(int now, Move *mv) {
  for (int i = 0; i < MAN; i++) {
    Move *v = &mv[i]; v->joined = v->left = -1; v->left_faction = v->left_city = 0;
    int f = -1, loose = 0, gone = -1, gone_f = 0, gone_c = 0, captive = 0;  // f: 마지막으로 섬긴 세력
    const Snap *before = 0;
    for (int w = now - HIST + 1; w <= now; w++) {
      const Snap *s = hist_at(w);
      if (!s) continue;
      const Seen *m = &s->man[i];
      if (m->status == 6) { captive = 1; gone = -1; }
      else if (serves(m)) {
        if (f >= 0 && (m->faction != f || loose)) v->joined = w;
        if (f >= 0 && m->faction != f && !captive) {
          if (!loose) {  // 바로 옮김
            const Seen *p = before ? &before->man[i] : 0;
            gone = p && before->when >= w - 2 && !p->zone && p->city < MAX_BASE && s->owner[p->city] == f ? w : -1;
            gone_f = f; gone_c = p ? p->city : 0;
          }
          if (gone >= 0) { v->left = gone; v->left_faction = gone_f; v->left_city = gone_c; }
          else v->left = -1;
        }
        f = m->faction; loose = captive = 0; gone = -1;
      } else if (!loose && f >= 0) {  // 하야
        const Seen *p = before ? &before->man[i] : 0;
        loose = 1;
        gone = !captive && p && serves(p) && before->when >= w - 2 && !p->zone && p->city < MAX_BASE && s->owner[p->city] == f ? w : -1;
        gone_f = f; gone_c = p ? p->city : 0;
      }
      before = s;
    }
  }
}

// before 이전에 두 사람이 같은 세력·같은 성이었던 달 수 (3이면 멈춤). f 가 0 이상이면 그 세력에서만
static int mates(int a, int b, int before, int f, int now) {
  int n = 0, seen = -1;
  for (int w = before - 1; w > now - HIST && n < MATE_MONTHS; w--) {
    const Snap *s = hist_at(w);
    if (!s || w / 3 == seen) continue;
    const Seen *x = &s->man[a], *y = &s->man[b];
    seen = w / 3;
    n += serves(x) && serves(y) && x->faction == y->faction && x->city && x->city == y->city && (f < 0 || x->faction == f);
  }
  return n >= MATE_MONTHS;
}

static uint8_t far[MAX_BASE][MAX_BASE];  // 도시 사이가 몇 칸인지 (재야용, hist_facts 가 채움). 관문은 칸으로 안 셈

static int near_by(const Seen *x, const Seen *y, const World *w) {  // 만났다고 볼 두 사람인가: 같은·이웃·맞닿은 도시, 같은 전장. 재야끼리는 ROAM_FAR 안
  if (x->zone && x->zone != NOZONE && x->zone == y->zone) return 1;
  if (!x->city || x->city >= MAX_BASE || !y->city || y->city >= MAX_BASE) return 0;
  if (x->status == ROAMING && y->status == ROAMING && far[x->city][y->city] <= ROAM_FAR) return 1;
  return x->city == y->city || w->adj[x->city][y->city];
}
int hist_apart(int a, int b, int now, int span, const World *w) {
  int seen = 0;
  for (int k = 0; k < HIST / span * span; k++) {
    const Snap *s = hist_at(now - k);
    if (s) {
      const Seen *x = &s->man[a], *y = &s->man[b];
      if (x->status < 1 || x->status > 6 || y->status < 1 || y->status > 6 || near_by(x, y, w)) return k / span;
      seen++;
    }
    if (k % span == span - 1) { if (seen * 2 < span) return k / span; seen = 0; }  // 기록이 절반도 없는 기간은 모르는 것
  }
  return HIST / span;
}

static void set(uint8_t t[MAN][MAN], int a, int b, int bit) { t[a][b] |= bit; t[b][a] |= bit; }

void hist_facts(int now, const World *w, Facts *f) {
  memset(f, 0, sizeof *f);
  const Snap *cur = hist_at(now);
  if (!cur) return;

  for (int i = 1; i < MAX_BASE; i++) for (int j = 1; j < MAX_BASE; j++) far[i][j] = i == j ? 0 : w->adj[i][j] ? j <= 51 : 100;
  for (int k = 1; k < MAX_BASE; k++) for (int i = 1; i < MAX_BASE; i++) for (int j = 1; j < MAX_BASE; j++)
    if (far[i][k] + far[k][j] < far[i][j]) far[i][j] = far[i][k] + far[k][j];

  // (1)(2) 여섯 달. 기록이 없는 달은 지금과 같았다고 친다
  for (int k = 0; k < 6; k++) {
    const Snap *s = of_month(now / 3 - k, now);
    if (s) f->months++; else s = cur;
    for (int a = 1; a < MAN; a++) {
      const Seen *x = &s->man[a];
      if (x->status == ROAMING && cur->man[a].status == ROAMING && x->city && x->city <= 51)  // 지금 재야인 두 사람이 재야로 네 도시 건너 안에 있던 달
        for (int b = a + 1; b < MAN; b++)
          if (s->man[b].status == ROAMING && cur->man[b].status == ROAMING && s->man[b].city && s->man[b].city <= 51 && far[x->city][s->man[b].city] <= ROAM_FAR) { f->same[a][b]++; f->same[b][a]++; }
      if (!serves(x) || !x->city || x->city >= MAX_BASE) continue;
      for (int b = a + 1; b < MAN; b++) {
        const Seen *y = &s->man[b];
        if (y->faction != x->faction || !serves(y) || !y->city || y->city >= MAX_BASE) continue;
        if (x->city == y->city) { f->same[a][b]++; f->same[b][a]++; }
        else if (w->adj[x->city][y->city]) { f->near_[a][b]++; f->near_[b][a]++; }
      }
    }
  }

  // (4)(5)(6)(31) 부대. 앞의 6달은 f->fight, 그 전 6달은 f->carry
  // 같은 성에서 나온 두 사람이 한 원정(둘 다 성에 안 돌아간 동안)에서 FIELD 순을 같은 도시권에 있으면 5번.
  // 그대로 계속 함께 있으면, 다음 반기에도 FIELD 순을 채울 때 다시 5번
  static short out[MAN], back[MAN], left[MAN];   // 부대에 있는 사람 / 마지막으로 성에 있던 순 / 이번에 처음 나와 있던 순 (0 = 모름)
  static short trip[MAN][MAN], since[MAN][MAN];  // 어느 원정인지(둘 중 늦은 back) / 5번이 된 순
  static uint8_t run[MAN][MAN], stay[2][MAN][MAN];  // 이 원정에서 함께 있던 순 / 그중 그 반기의 것
  memset(back, 0, sizeof back); memset(left, 0, sizeof left); memset(trip, 0, sizeof trip); memset(since, 0, sizeof since);
  memset(run, 0, sizeof run); memset(stay, 0, sizeof stay);
  for (int e = now - HIST + 1; e <= now; e++) {  // 1년보다 앞은 이어진 원정을 찾기만
    const Snap *s = hist_at(e);
    if (!s) continue;
    int part = e > now - HALF ? 1 : e > now - 2 * HALF ? 0 : -1;
    uint8_t (*t)[MAN] = part == 1 ? f->fight : f->carry;
    int n = 0;
    for (int a = 1; a < MAN; a++) {
      if (!s->man[a].zone || !serves(&s->man[a])) { back[a] = (short)e; left[a] = 0; continue; }
      if (!left[a] && back[a] && e - back[a] <= 2) left[a] = (short)e;  // 한 순 빠진 것까지는 봐줌
      out[n++] = (short)a;
    }
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) {
      int a = out[i], b = out[j];
      const Seen *x = &s->man[a], *y = &s->man[b];
      int together = x->zone == y->zone && x->zone != NOZONE;
      if (x->faction != y->faction) { if (together && part >= 0) set(t, a, b, F_FOE); continue; }
      int from = back[a] > back[b] ? back[a] : back[b];
      if (trip[a][b] != from) { trip[a][b] = (short)from; since[a][b] = 0; run[a][b] = stay[0][a][b] = stay[1][a][b] = 0; }
      if (x->city != y->city) {
        if (together && part >= 0) set(t, a, b, F_HELP);
        if (!since[a][b]) continue;  // 이미 전우면 소속이 갈려도 이어짐
      }
      if (together) {
        if (run[a][b] < 255) run[a][b]++;
        if (part >= 0) stay[part][a][b]++;
      }
      int gap = left[a] && left[b] ? left[a] > left[b] ? left[a] - left[b] : left[b] - left[a] : 99, day = e - (left[a] > left[b] ? left[a] : left[b]);
      if (part >= 0 && x->city == y->city) {
        if (!gap && !day) set(t, a, b, F_SORTIE);
        if (gap <= LATE) set(t, a, b, F_LATE | (together ? F_GO : 0));
      }
      if (!together) continue;
      if (since[a][b]) { if (part >= 0 && stay[part][a][b] >= FIELD) set(t, a, b, F_BATTLE); }
      else if (run[a][b] >= FIELD || (!gap && (day == 2 || day == 3))) {  // 함께 나갔으면 3~4순째에 같은 곳이기만 해도 됨
        since[a][b] = (short)e;
        if (part >= 0) set(t, a, b, F_BATTLE);
      }
    }
  }

  // (23)(29) 이동
  static Move mv[MAN];
  read_moves(now, mv);
  for (int a = 0; a < MAN; a++) f->left_at[a] = (short)mv[a].left;
  for (int a = 1; a < MAN; a++) {
    if (!serves(&cur->man[a])) continue;
    for (int b = a + 1; b < MAN; b++) {
      if (!serves(&cur->man[b]) || cur->man[a].faction != cur->man[b].faction) continue;
      int from = mv[a].joined > mv[b].joined ? mv[a].joined : mv[b].joined;  // 다시 함께하게 된 때
      if (from >= 0 && now - from < REUNION && mates(a, b, from, -1, now)) set(f->bond, a, b, B_MATE);
    }
    const Move *v = &mv[a];  // a 가 떠난 사람
    if (v->left < 0) continue;
    const Snap *p = hist_at(v->left - 1);
    if (!p) p = hist_at(v->left - 2);
    if (!p) continue;
    for (int b = 1; b < MAN; b++)
      if (b != a && serves(&p->man[b]) && p->man[b].faction == v->left_faction && serves(&cur->man[b]) &&
          cur->man[b].faction == v->left_faction && cur->man[a].faction != v->left_faction && mates(a, b, v->left, v->left_faction, now))
        f->bond[b][a] |= now - v->left < RESENT ? B_LEFT | B_TRAITOR : B_TRAITOR;
  }

  // (24)(30) 포로
  for (int e = now - RESENT + 1; e <= now; e++) {
    const Snap *s = hist_at(e);
    if (!s) continue;
    for (int a = 1; a < MAN; a++) {
      const Seen *x = &s->man[a];
      if (x->status != 6 || !x->city || x->city >= MAX_BASE) continue;
      int k = s->owner[x->city];
      if (k != 255 && k != x->faction)
        for (int b = 1; b < MAN; b++) if (b != a && serves(&cur->man[b]) && cur->man[b].faction == k) f->bond[a][b] |= B_CAPTOR;
      if (now - e < REUNION)
        for (int b = a + 1; b < MAN; b++) if (s->man[b].status == 6 && s->man[b].city == x->city) set(f->bond, a, b, B_CELL);
    }
  }
}
