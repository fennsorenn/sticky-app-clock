/* Clock app for the seed OS: clock face, countdown timer, stopwatch and alarms.
 *
 * The app is a live screen (api->set_live): while it is open the Sticky does
 * not show its sleep screen; it sleeps with the clock on the panel and wakes
 * every minute to redraw it. Alarms and the timer are OS alarms
 * (api->set_alarm), so they ring even when the app is closed or the device
 * sleeps. A running stopwatch or timer on screen, or a ringing alarm, keeps
 * the device awake (api->keep_awake) and redraws every second.
 *
 * While the device sleeps (api->asleep) the tabs are hidden; the bottom 50 px
 * stay free, the OS draws a lock there.
 *
 * Input: tabs at the top (or swipe left/right, UP/DOWN); Action starts/stops
 * the timer or stopwatch on their tabs and silences a ringing alarm.
 *
 * Nothing that must survive is kept only in RAM: the app is reloaded at every
 * wake. The stopwatch keeps its start as wall-clock time, so it runs on through
 * sleep without being saved again.
 */
#include <stddef.h>
#include <sticky_api.h>
#include <sticky_ui.h>

#include "clock_core.h"
#include "strings.h"
#include "icon.h"

#define NA 4          /* alarms, OS alarm ids 0..NA-1 */
#define ID_TIMER 4    /* OS alarm id of the countdown */
#define ID_SNOOZE 5   /* OS alarm id of a snoozed alarm */
#define LATE_S 600    /* an alarm delivered later than this (device was off) does not ring */
#define RING_MS 120000
#define SNOOZE_S 300
#define MAX_LAPS 5
#define SAVE_MAGIC 0x434C4B31u /* "CLK1" */

enum { TAB_CLOCK, TAB_TIMER, TAB_WATCH, TAB_ALARM, TABS };

typedef struct {
  uint8_t hour, minute, days, on;
} alarm_t;

typedef struct {
  uint32_t magic;
  alarm_t alarm[NA];
  uint32_t armed[NA];   /* unix time handed to the OS, 0 = none */
  uint32_t timer_set;   /* chosen duration, seconds */
  uint32_t timer_end;   /* unix end while running, 0 = not running */
  uint32_t timer_left;  /* seconds left while paused, 0 = not paused */
  uint32_t sw_on;       /* stopwatch running */
  uint32_t sw_ms;       /* elapsed before the last start */
  uint32_t sw_unix;     /* wall clock at the last start */
  uint32_t laps[MAX_LAPS];
  uint32_t nlaps;
  uint32_t tab;
  uint32_t ring_minute; /* hh*60+mm of the alarm being snoozed */
} saved_t;

static const sticky_api_t* g_api;
static saved_t g_s;
static int g_dirty;

/* RAM only */
static uint32_t g_sw_base_ms; /* stopwatch elapsed at g_sw_since */
static uint32_t g_sw_since;   /* millis() */
static int g_edit = -1;       /* alarm being edited */
static int g_ring;            /* 0 none, 1 alarm, 2 timer */
static uint32_t g_ring_start;
static uint32_t g_ring_minute;
static int g_beep_phase;

/* ---- time ---- */

static uint32_t now(void) { return g_api->time_now(); }
static int32_t offset(uint32_t t) { return g_api->utc_offset(t); }
static uint32_t local(uint32_t t) { return t + (uint32_t)offset(t); }

static uint32_t sw_elapsed(void) {
  if (!g_s.sw_on) return g_s.sw_ms;
  return g_sw_base_ms + (g_api->millis() - g_sw_since);
}

static uint32_t timer_shown(void) {
  if (g_s.timer_end) {
    const uint32_t t = now();
    return g_s.timer_end > t ? g_s.timer_end - t : 0;
  }
  return g_s.timer_left ? g_s.timer_left : g_s.timer_set;
}

/* ---- state ---- */

static void defaults(void) {
  static const alarm_t def[NA] = {{7, 0, CLK_WORKDAYS, 0}, {9, 0, CLK_WEEKEND, 0}, {6, 30, 0, 0}, {12, 0, 0, 0}};
  g_s.magic = SAVE_MAGIC;
  for (int i = 0; i < NA; i++) g_s.alarm[i] = def[i];
  g_s.timer_set = 300;
}

static void save(void) {
  if (g_dirty && g_api->kv_set("state", &g_s, sizeof g_s) == 0) g_dirty = 0;
}

static void arm(int i) {
  const alarm_t* a = &g_s.alarm[i];
  const uint32_t t = now();
  const uint32_t at = a->on && t ? clk_next(t, offset, a->hour, a->minute, a->days) : 0;
  g_api->set_alarm((uint32_t)i, at);
  g_s.armed[i] = at;
  g_dirty = 1;
}

/* ---- tick and wakefulness ---- */

static void schedule(void) {
  const int fast = g_ring || (g_s.tab == TAB_TIMER && g_s.timer_end && g_edit < 0) ||
                   (g_s.tab == TAB_WATCH && g_s.sw_on && g_edit < 0);
  g_api->keep_awake(fast);
  if (g_ring) {
    g_api->set_tick(500);
  } else if (fast && g_s.tab == TAB_WATCH) {
    g_api->set_tick(1000 - sw_elapsed() % 1000 + 5);
  } else if (fast) {
    g_api->set_tick(1000);
  } else {
    /* time_now has whole seconds: aim a little past the minute */
    const uint32_t t = now();
    g_api->set_tick(t ? clk_ms_to_minute(t, 0) + 300 : 60000);
  }
}

static void stop_ring(void) {
  g_ring = 0;
  g_api->beep(0, 0);
}

static void start_ring(int kind, uint32_t minute_of_day) {
  g_ring = kind;
  g_ring_start = g_api->millis();
  g_ring_minute = minute_of_day;
  g_beep_phase = 0;
  g_edit = -1;
  g_api->beep(2700, 300);
  g_api->request_redraw(STICKY_REDRAW_FULL);
}

static void on_tick(void) {
  if (g_ring) {
    if (g_api->millis() - g_ring_start > RING_MS) {
      stop_ring();
      g_api->request_redraw(STICKY_REDRAW_FULL);
    } else {
      /* beep-beep-pause */
      g_beep_phase = (g_beep_phase + 1) % 3;
      if (g_beep_phase != 2) g_api->beep(2700, 300);
    }
  } else if (g_s.tab == TAB_TIMER && g_s.timer_end && timer_shown() == 0) {
    /* the OS alarm rings it; until then show 0:00 */
  }
  const uint32_t t = now();
  const int hourly = t && (local(t) / 60u) % 60u == 0 && !g_ring && g_s.tab == TAB_CLOCK;
  g_api->request_redraw(hourly ? STICKY_REDRAW_FULL : STICKY_REDRAW_FAST); /* full: clears ghosting */
  schedule();
}

static void on_alarm(uint32_t id) {
  const uint32_t t = now();
  if (id < NA) {
    const int late = g_s.armed[id] && t > g_s.armed[id] + LATE_S;
    const alarm_t* a = &g_s.alarm[id];
    if (!a->days) g_s.alarm[id].on = 0; /* once */
    arm((int)id);                       /* next occurrence */
    if (!late) start_ring(1, (uint32_t)(a->hour * 60 + a->minute));
  } else if (id == ID_TIMER) {
    g_s.timer_end = 0;
    g_s.timer_left = 0;
    g_dirty = 1;
    start_ring(2, 0);
  } else if (id == ID_SNOOZE) {
    start_ring(1, g_s.ring_minute);
  }
  save();
  schedule();
}

/* ---- drawing helpers ---- */

/* Big seven-segment text of digits and ':' (h = digit height). */
static int32_t big_width(const char* s, int32_t h) {
  int32_t w = 0;
  for (; *s; s++) w += (*s == ':' ? h / 4 : h / 2) + h / 12;
  return w - h / 12;
}

static void big_text(int32_t x, int32_t y, int32_t h, const char* s) {
  const int32_t gap = h / 12;
  for (; *s; s++) {
    if (*s == ':') {
      const int32_t d = h / 10;
      sui_fill(x + (h / 4 - d) / 2, y + h * 3 / 10 - d / 2, d, d, 1);
      sui_fill(x + (h / 4 - d) / 2, y + h * 7 / 10 - d / 2, d, d, 1);
      x += h / 4 + gap;
    } else {
      sui_number(x, y, h, *s - '0', 1);
      x += h / 2 + gap;
    }
  }
}

/* Centred on the ink: a leading seven-segment 1 only draws its right-hand strokes. */
static void big_centered(int32_t cx, int32_t y, int32_t h, const char* s) {
  const int32_t blank = s[0] == '1' ? h / 2 - (h / 9 > 2 ? h / 9 : 2) : 0;
  big_text(cx - (big_width(s, h) - blank) / 2 - blank, y, h, s);
}

static int asleep(void) { return g_api->size >= offsetof(sticky_api_t, asleep) + sizeof(g_api->asleep) && g_api->asleep(); }

static void cat_hhmm(char* b, int cap, uint32_t minute_of_day) {
  sui_cat_pad(b, cap, (int32_t)(minute_of_day / 60), 2);
  sui_cat(b, cap, ":");
  sui_cat_pad(b, cap, (int32_t)(minute_of_day % 60), 2);
}

static void cat_days(char* b, int cap, uint32_t days) {
  if (days == 0) return sui_cat(b, cap, S_ONCE);
  if (days == CLK_DAILY) return sui_cat(b, cap, S_DAILY);
  if (days == CLK_WORKDAYS) return sui_cat(b, cap, S_WORKDAYS);
  if (days == CLK_WEEKEND) return sui_cat(b, cap, S_WEEKEND);
  int first = 1;
  for (int d = 0; d < 7; d++) {
    if (!((days >> d) & 1u)) continue;
    if (!first) sui_cat(b, cap, ", ");
    sui_cat(b, cap, S_WDAY[d]);
    first = 0;
  }
}

static void cat_date(char* b, int cap, const sui_date_t* d) {
  sui_cat(b, cap, S_WDAY_LONG[d->wday]);
  sui_cat(b, cap, ", ");
#if DATE_DAY_FIRST
  sui_cat_int(b, cap, d->day);
  sui_cat(b, cap, ". ");
  sui_cat(b, cap, S_MONTH[d->month - 1]);
  sui_cat(b, cap, " ");
#else
  sui_cat(b, cap, S_MONTH[d->month - 1]);
  sui_cat(b, cap, " ");
  sui_cat_int(b, cap, d->day);
  sui_cat(b, cap, ", ");
#endif
  sui_cat_int(b, cap, d->year);
}

/* ---- screens: one function draws (draw pass) and handles taps (input pass) ---- */

static void go_tab(int tab) {
  g_s.tab = (uint32_t)((tab + TABS) % TABS);
  g_edit = -1;
  g_dirty = 1;
}

static int tabs(int32_t w) {
  static const char* const names[TABS] = {S_TAB_CLOCK, S_TAB_TIMER, S_TAB_WATCH, S_TAB_ALARM};
  const int32_t tw = w / TABS;
  for (int i = 0; i < TABS; i++) {
    if (sui_button(i * tw, 0, i == TABS - 1 ? w - i * tw : tw, 72, names[i], g_s.tab == (uint32_t)i ? SUI_SELECTED : 0)) {
      go_tab(i);
      return 1;
    }
  }
  return 0;
}

/* top: below the tabs, or the screen top while asleep (no tabs). */
static void clock_tab(int32_t w, int32_t h, int32_t top) {
  const uint32_t t = now();
  if (!t) {
    sui_text_centered(STICKY_FONT_LARGE, w / 2, h / 2 - 60, S_NO_TIME, STICKY_TEXT_BOLD);
    sui_text_centered(STICKY_FONT_NORMAL, w / 2, h / 2, S_NO_TIME_HINT, 0);
    return;
  }
  sui_date_t d;
  sui_date(local(t), &d);
  uint32_t next = 0; /* next alarm */
  for (int i = 0; i < NA; i++) {
    if (g_s.armed[i] && (!next || g_s.armed[i] < next)) next = g_s.armed[i];
  }
  /* the block (time, date, info lines) centred between top and the lock strip */
  const int32_t th = 180, lh = g_api->line_height(STICKY_FONT_MEDIUM);
  const int32_t block = th + 44 + lh + ((next != 0) + (g_s.timer_end != 0)) * (lh + 18) + (next || g_s.timer_end ? 26 : 0);
  int32_t y = top + (h - 50 - top - block) / 2;
  char b[64];
  b[0] = 0;
  cat_hhmm(b, sizeof b, (uint32_t)(d.hour * 60 + d.minute));
  big_centered(w / 2, y, th, b);
  y += th + 44;
  b[0] = 0;
  cat_date(b, sizeof b, &d);
  sui_text_centered(STICKY_FONT_MEDIUM, w / 2, y, b, 0);
  y += lh + 44;
  if (next) {
    sui_date_t a;
    sui_date(local(next), &a);
    b[0] = 0;
    sui_cat(b, sizeof b, S_NEXT_ALARM);
    sui_cat(b, sizeof b, ": ");
    sui_cat(b, sizeof b, S_WDAY[a.wday]);
    sui_cat(b, sizeof b, " ");
    cat_hhmm(b, sizeof b, (uint32_t)(a.hour * 60 + a.minute));
    sui_text_centered(STICKY_FONT_MEDIUM, w / 2, y, b, 0);
    y += lh + 18;
  }
  if (g_s.timer_end) {
    sui_date_t e;
    sui_date(local(g_s.timer_end), &e);
    b[0] = 0;
    sui_cat(b, sizeof b, S_TIMER_RUNS);
    sui_cat(b, sizeof b, " ");
    sui_cat(b, sizeof b, S_UNTIL);
    sui_cat(b, sizeof b, " ");
    cat_hhmm(b, sizeof b, (uint32_t)(e.hour * 60 + e.minute));
    sui_text_centered(STICKY_FONT_MEDIUM, w / 2, y, b, 0);
  }
}

static void timer_adjust(int32_t delta) {
  int32_t v = (int32_t)(g_s.timer_left ? g_s.timer_left : g_s.timer_set) + delta;
  if (v < 10) v = 10;
  if (v > 24 * 3600 - 1) v = 24 * 3600 - 1;
  g_s.timer_set = (uint32_t)v;
  g_s.timer_left = 0;
  g_dirty = 1;
}

static void timer_toggle(void) {
  const uint32_t t = now();
  if (!t) return;
  if (g_s.timer_end) { /* pause */
    g_s.timer_left = timer_shown();
    if (!g_s.timer_left) g_s.timer_left = 1;
    g_s.timer_end = 0;
    g_api->set_alarm(ID_TIMER, 0);
  } else {
    g_s.timer_end = t + (g_s.timer_left ? g_s.timer_left : g_s.timer_set);
    g_s.timer_left = 0;
    g_api->set_alarm(ID_TIMER, g_s.timer_end);
  }
  g_dirty = 1;
}

static void timer_tab(int32_t w, int32_t h) {
  (void)h;
  char b[24];
  b[0] = 0;
  clk_cat_duration(b, sizeof b, timer_shown(), -1);
  const int32_t dh = sui_strlen(b) > 5 ? 110 : 150;
  big_centered(w / 2, 130 + (150 - dh) / 2, dh, b);
  if (g_s.timer_end) {
    sui_date_t e;
    sui_date(local(g_s.timer_end), &e);
    b[0] = 0;
    sui_cat(b, sizeof b, S_UNTIL);
    sui_cat(b, sizeof b, " ");
    cat_hhmm(b, sizeof b, (uint32_t)(e.hour * 60 + e.minute));
    sui_text_centered(STICKY_FONT_MEDIUM, w / 2, 300, b, 0);
  }
  if (!now()) sui_text_centered(STICKY_FONT_NORMAL, w / 2, 300, S_NO_TIME, 0);
  const int32_t bw = (w - 4 * 16) / 3;
  static const char* const lbl[6] = {"-1 min", "+1 min", "+5 min", "-10 s", "+10 s", "+30 s"};
  static const int32_t delta[6] = {-60, 60, 300, -10, 10, 30};
  const int running = g_s.timer_end != 0;
  for (int i = 0; i < 6; i++) {
    const int32_t x = 16 + (i % 3) * (bw + 16), y = 360 + (i / 3) * 96;
    if (running) {
      sui_rect(x, y, bw, 80, 1, 1); /* greyed: plain frame, no label hit */
      sui_text_centered(STICKY_FONT_MEDIUM, x + bw / 2, y + 26, lbl[i], 0);
    } else if (sui_button(x, y, bw, 80, lbl[i], 0)) {
      timer_adjust(delta[i]);
      return;
    }
  }
  const int32_t hw = (w - 3 * 16) / 2;
  const char* main_lbl = running ? S_PAUSE : g_s.timer_left ? S_GO_ON : S_START;
  if (sui_button(16, 600, hw, 110, main_lbl, SUI_SELECTED | SUI_BOLD)) {
    timer_toggle();
    return;
  }
  if (sui_button(32 + hw, 600, hw, 110, S_RESET, 0)) {
    g_s.timer_end = 0;
    g_s.timer_left = 0;
    g_api->set_alarm(ID_TIMER, 0);
    g_dirty = 1;
  }
}

static void watch_toggle(void) {
  if (g_s.sw_on) {
    g_s.sw_ms = sw_elapsed();
    g_s.sw_on = 0;
  } else {
    g_s.sw_on = 1;
    g_s.sw_unix = now();
    g_sw_base_ms = g_s.sw_ms;
    g_sw_since = g_api->millis();
  }
  g_dirty = 1;
}

static void watch_tab(int32_t w, int32_t h) {
  (void)h;
  const uint32_t ms = sw_elapsed();
  char b[32];
  b[0] = 0;
  clk_cat_duration(b, sizeof b, ms / 1000, -1);
  const int32_t dh = sui_strlen(b) > 5 ? 110 : 150;
  big_centered(w / 2, 130 + (150 - dh) / 2, dh, b);
  if (!g_s.sw_on && ms) {
    b[0] = 0;
    sui_cat(b, sizeof b, ",");
    sui_cat_pad(b, sizeof b, (int32_t)(ms % 1000 / 10), 2);
    sui_text_centered(STICKY_FONT_LARGE, w / 2, 295, b, STICKY_TEXT_BOLD);
  }
  const int32_t hw = (w - 3 * 16) / 2;
  if (sui_button(16, 350, hw, 110, g_s.sw_on ? S_STOP : ms ? S_GO_ON : S_START, SUI_SELECTED | SUI_BOLD)) {
    watch_toggle();
    return;
  }
  if (g_s.sw_on) {
    if (sui_button(32 + hw, 350, hw, 110, S_LAP, 0)) {
      for (int i = MAX_LAPS - 1; i > 0; i--) g_s.laps[i] = g_s.laps[i - 1];
      g_s.laps[0] = ms;
      g_s.nlaps++;
      g_dirty = 1;
      return;
    }
  } else if (sui_button(32 + hw, 350, hw, 110, S_RESET, 0)) {
    g_s.sw_ms = 0;
    g_s.nlaps = 0;
    g_dirty = 1;
    return;
  }
  const uint32_t shown = g_s.nlaps < MAX_LAPS ? g_s.nlaps : MAX_LAPS;
  for (uint32_t i = 0; i < shown; i++) {
    const int32_t y = 500 + (int32_t)i * 48;
    b[0] = 0;
    sui_cat(b, sizeof b, S_ROUND);
    sui_cat(b, sizeof b, " ");
    sui_cat_int(b, sizeof b, (int32_t)(g_s.nlaps - i));
    sui_text(STICKY_FONT_MEDIUM, 40, y, b, 0);
    b[0] = 0;
    clk_cat_duration(b, sizeof b, g_s.laps[i] / 1000, (int32_t)(g_s.laps[i] % 1000 / 10));
    const sticky_api_t* api = sui_api();
    sui_text(STICKY_FONT_MEDIUM, w - 40 - api->text_width(STICKY_FONT_MEDIUM, b, 0), y, b, 0);
  }
}

static void alarm_tab(int32_t w, int32_t h) {
  char b[48];
  for (int i = 0; i < NA; i++) {
    const alarm_t* a = &g_s.alarm[i];
    const int32_t y = 92 + i * 150;
    if (sui_drawing()) {
      b[0] = 0;
      cat_hhmm(b, sizeof b, (uint32_t)(a->hour * 60 + a->minute));
      big_text(24, y + 10, 70, b);
      b[0] = 0;
      cat_days(b, sizeof b, a->days);
      sui_text(STICKY_FONT_MEDIUM, 24, y + 92, b, a->on ? STICKY_TEXT_BOLD : 0);
      if (i) sui_fill(16, y - 6, w - 32, 1, 1);
    }
    if (sui_button(w - 150, y + 30, 126, 76, a->on ? S_ON : S_OFF, a->on ? SUI_SELECTED | SUI_BOLD : 0)) {
      g_s.alarm[i].on = !a->on;
      arm(i);
      return;
    }
    if (sui_tap_in(0, y, w - 160, 140)) {
      g_edit = i;
      return;
    }
  }
  sui_text_centered(STICKY_FONT_NORMAL, w / 2, h - 96, S_TAP_TO_EDIT, 0);
}

static void edit_screen(int32_t w, int32_t h) {
  (void)h;
  alarm_t* a = &g_s.alarm[g_edit];
  sui_text_centered(STICKY_FONT_LARGE, w / 2, 24, S_EDIT_ALARM, STICKY_TEXT_BOLD);
  char b[16];
  b[0] = 0;
  cat_hhmm(b, sizeof b, (uint32_t)(a->hour * 60 + a->minute));
  big_centered(w / 2, 90, 150, b);
  /* hours under the left half, minutes under the right */
  const int32_t bw = (w - 5 * 12) / 4;
  static const char* const lbl[4] = {"-1 h", "+1 h", "-5", "+5"};
  for (int i = 0; i < 4; i++) {
    if (sui_button(12 + i * (bw + 12), 270, bw, 80, lbl[i], SUI_BOLD)) {
      if (i == 0) a->hour = (uint8_t)clk_wrap(a->hour, -1, 24);
      if (i == 1) a->hour = (uint8_t)clk_wrap(a->hour, 1, 24);
      if (i == 2) a->minute = (uint8_t)clk_wrap(a->minute, -5, 60);
      if (i == 3) a->minute = (uint8_t)clk_wrap(a->minute, 5, 60);
      g_dirty = 1;
      return;
    }
  }
  if (sui_button(12 + 2 * (bw + 12), 362, bw, 70, "-1", 0)) {
    a->minute = (uint8_t)clk_wrap(a->minute, -1, 60);
    g_dirty = 1;
    return;
  }
  if (sui_button(12 + 3 * (bw + 12), 362, bw, 70, "+1", 0)) {
    a->minute = (uint8_t)clk_wrap(a->minute, 1, 60);
    g_dirty = 1;
    return;
  }
  const int32_t dw = (w - 8 * 8) / 7;
  for (int d = 0; d < 7; d++) {
    if (sui_button(8 + d * (dw + 8), 470, dw, 70, S_WDAY[d], (a->days >> d) & 1u ? SUI_SELECTED : 0)) {
      a->days ^= (uint8_t)(1u << d);
      g_dirty = 1;
      return;
    }
  }
  static const char* const quick[3] = {S_ONCE, S_WORKDAYS, S_DAILY};
  static const uint8_t qd[3] = {0, CLK_WORKDAYS, CLK_DAILY};
  const int32_t qw = (w - 4 * 12) / 3;
  for (int i = 0; i < 3; i++) {
    if (sui_button(12 + i * (qw + 12), 556, qw, 70, quick[i], a->days == qd[i] ? SUI_SELECTED : 0)) {
      a->days = qd[i];
      g_dirty = 1;
      return;
    }
  }
  if (sui_button(12, 646, w - 24, 96, S_DONE, SUI_SELECTED | SUI_BOLD)) {
    a->on = 1;
    arm(g_edit);
    g_edit = -1;
  }
}

static void ring_screen(int32_t w, int32_t h) {
  (void)h;
  sui_text_centered(STICKY_FONT_LARGE, w / 2, 90, g_ring == 2 ? S_RING_TIMER : S_RING_ALARM, STICKY_TEXT_BOLD);
  const uint32_t t = now();
  if (t) {
    sui_date_t d;
    sui_date(local(t), &d);
    char b[16];
  b[0] = 0;
    cat_hhmm(b, sizeof b, (uint32_t)(d.hour * 60 + d.minute));
    big_centered(w / 2, 170, 170, b);
  }
  if (g_ring == 1 && sui_button(24, 450, w - 48, 110, S_SNOOZE, 0)) {
    stop_ring();
    g_s.ring_minute = g_ring_minute;
    g_dirty = 1;
    if (t) g_api->set_alarm(ID_SNOOZE, t + SNOOZE_S);
    return;
  }
  if (sui_button(24, 600, w - 48, 150, S_DISMISS, SUI_SELECTED | SUI_BOLD)) stop_ring();
}

static void screen(void) {
  const int32_t w = sui_width(), h = sui_height();
  if (g_ring) return ring_screen(w, h);
  if (g_edit >= 0) return edit_screen(w, h);
  const int sleeping = asleep(); /* the sleeping screen: no controls */
  if (!sleeping && tabs(w)) return;
  switch (g_s.tab) {
    case TAB_TIMER:
      return timer_tab(w, h);
    case TAB_WATCH:
      return watch_tab(w, h);
    case TAB_ALARM:
      return alarm_tab(w, h);
    default:
      return clock_tab(w, h, sleeping ? 0 : 72);
  }
}

/* ---- app callbacks ---- */

static int clock_start(void) {
  if (g_api->kv_get("state", &g_s, sizeof g_s) != (int32_t)sizeof g_s || g_s.magic != SAVE_MAGIC) {
    unsigned char* p = (unsigned char*)&g_s;
    for (unsigned i = 0; i < sizeof g_s; i++) p[i] = 0;
    defaults();
  }
  if (g_s.tab >= TABS) g_s.tab = TAB_CLOCK;
  /* the stopwatch ran on through sleep: elapsed = before the start + wall time since */
  const uint32_t t = now();
  g_sw_base_ms = g_s.sw_ms + (g_s.sw_on && t > g_s.sw_unix ? (t - g_s.sw_unix) * 1000u : 0);
  g_sw_since = g_api->millis();
  return 0;
}

static void clock_resume(void) {
  g_api->set_live(1);
  schedule();
  g_api->request_redraw(STICKY_REDRAW_FAST);
}

static void clock_pause(void) {
  if (g_ring) stop_ring();
  g_edit = -1;
  save();
}

static void clock_draw(void) {
  sui_begin(g_api, NULL);
  g_api->clear();
  screen();
}

static void clock_event(const sticky_event_t* ev) {
  if (ev->type == STICKY_EV_TICK) return on_tick();
  if (ev->type == STICKY_EV_ALARM) return on_alarm(ev->code);
  const uint32_t tab0 = g_s.tab;
  const int edit0 = g_edit, ring0 = g_ring;
  if (ev->type == STICKY_EV_BUTTON) {
    if (g_ring) {
      stop_ring();
    } else if (g_edit >= 0) {
      if (ev->code == STICKY_BTN_ACTION) {
        g_s.alarm[g_edit].on = 1;
        arm(g_edit);
        g_edit = -1;
      }
    } else if (ev->code == STICKY_BTN_UP) {
      go_tab((int)g_s.tab - 1);
    } else if (ev->code == STICKY_BTN_DOWN) {
      go_tab((int)g_s.tab + 1);
    } else if (g_s.tab == TAB_TIMER) {
      timer_toggle();
    } else if (g_s.tab == TAB_WATCH) {
      watch_toggle();
    }
  } else if (ev->type == STICKY_EV_SWIPE && !g_ring && g_edit < 0 &&
             (ev->code == STICKY_SWIPE_LEFT || ev->code == STICKY_SWIPE_RIGHT)) {
    go_tab((int)g_s.tab + (ev->code == STICKY_SWIPE_LEFT ? 1 : -1));
  } else {
    sui_begin(g_api, ev);
    screen();
  }
  save();
  schedule();
  const int big = tab0 != g_s.tab || edit0 != g_edit || ring0 != g_ring;
  g_api->request_redraw(big ? STICKY_REDRAW_FULL : STICKY_REDRAW_FAST);
}

static void clock_save(void) { save(); }

static const sticky_app_t g_app = {
    .api_version = STICKY_API_VERSION,
    .name = S_APP_NAME,
    .on_start = clock_start,
    .on_resume = clock_resume,
    .on_pause = clock_pause,
    .on_event = clock_event,
    .on_draw = clock_draw,
    .on_save = clock_save,
    .icon = kIcon,
};

STICKY_APP_ENTRY {
  g_api = api;
  /* needs the whole v1 table up to set_alarm (live screens, alarms) */
  if (api->version < 1 || api->size < offsetof(sticky_api_t, set_alarm) + sizeof(api->set_alarm)) return 0;
  return &g_app;
}
