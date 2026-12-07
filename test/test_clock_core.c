/* Host tests for the clock core: make test */
#include <stdio.h>
#include <string.h>

#include "clock_core.h"

static int failures;
#define CHECK(c)                                              \
  do {                                                        \
    if (!(c)) {                                               \
      printf("%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); \
      failures++;                                             \
    }                                                         \
  } while (0)

static int32_t utc(uint32_t t) { (void)t; return 0; }
static int32_t cet(uint32_t t) { (void)t; return 3600; }
/* Berlin in 2027: CEST from 2027-03-28 01:00 UTC */
static int32_t berlin(uint32_t t) { return t >= 1806195600u ? 7200 : 3600; }

int main(void) {
  /* 2026-12-07 (Monday) 10:00:00 UTC */
  const uint32_t mon10 = 1796637600u;
  /* today 11:30 UTC, still to come */
  CHECK(clk_next(mon10, utc, 11, 30, 0) == mon10 + 5400);
  /* 09:00 has passed: tomorrow */
  CHECK(clk_next(mon10, utc, 9, 0, 0) == mon10 - 3600 + 86400);
  /* exactly now: next day, never now */
  CHECK(clk_next(mon10, utc, 10, 0, 0) == mon10 + 86400);
  /* weekend only from Monday: Saturday 08:00 */
  CHECK(clk_next(mon10, utc, 8, 0, CLK_WEEKEND) == mon10 - 7200 + 5 * 86400);
  /* Mondays only, 09:00 passed: a week later */
  CHECK(clk_next(mon10, utc, 9, 0, CLK_MON) == mon10 - 3600 + 7 * 86400);
  /* local time CET: 07:00 local = 06:00 UTC, tomorrow */
  CHECK(clk_next(mon10, cet, 7, 0, 0) == mon10 - 4 * 3600 + 86400);
  /* across the DST change: Saturday 2027-03-27 12:00 UTC, alarm 07:00 local
     Sunday 03-28 is CEST, so 05:00 UTC */
  const uint32_t sat = 1806148800u;
  CHECK(clk_next(sat, berlin, 7, 0, 0) == 1806210000u);

  CHECK(clk_ms_to_minute(mon10, 0) == 60000);
  CHECK(clk_ms_to_minute(mon10 + 59, 500) == 500);
  CHECK(clk_ms_to_minute(mon10 + 1, 250) == 58750);

  char b[32] = "";
  clk_cat_duration(b, sizeof b, 65, -1);
  CHECK(strcmp(b, "1:05") == 0);
  b[0] = 0;
  clk_cat_duration(b, sizeof b, 3600 + 61, -1);
  CHECK(strcmp(b, "1:01:01") == 0);
  b[0] = 0;
  clk_cat_duration(b, sizeof b, 9, 7);
  CHECK(strcmp(b, "0:09,07") == 0);

  CHECK(clk_wrap(59, 1, 60) == 0);
  CHECK(clk_wrap(0, -1, 24) == 23);
  CHECK(clk_wrap(3, -5, 60) == 58);

  if (failures) return printf("%d failed\n", failures), 1;
  printf("clock_core: all tests passed\n");
  return 0;
}
