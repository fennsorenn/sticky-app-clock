/* Clock app core: alarm scheduling and duration formatting. Pure C, no libc,
 * no host calls, so it builds and is tested on the PC. */
#ifndef CLOCK_CORE_H
#define CLOCK_CORE_H

#include <stdint.h>

/* Weekday bits, Monday first; 0 = rings once. */
#define CLK_MON 0x01u
#define CLK_WORKDAYS 0x1Fu
#define CLK_WEEKEND 0x60u
#define CLK_DAILY 0x7Fu

/* Offset of local time from UTC in seconds at a unix time (api->utc_offset). */
typedef int32_t (*clk_offset_fn)(uint32_t unix_time);

/* Next unix time after `now` at local hour:minute on one of the weekdays in
 * `days` (any day when 0). 0 if none within 8 days (days without a valid bit). */
uint32_t clk_next(uint32_t now, clk_offset_fn offset, int hour, int minute, uint32_t days);

/* Milliseconds until the next full local minute (at least 1). */
uint32_t clk_ms_to_minute(uint32_t now, uint32_t ms_in_second);

/* Appends a duration: "M:SS" under an hour, "H:MM:SS" from an hour on.
 * hundredths >= 0 adds ",cc". */
void clk_cat_duration(char* dst, int cap, uint32_t seconds, int32_t hundredths);

/* Hours or minutes changed by delta, wrapping (clk_wrap(59, 1, 60) == 0). */
int clk_wrap(int value, int delta, int modulo);

#endif
