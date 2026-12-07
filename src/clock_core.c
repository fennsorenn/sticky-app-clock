#include "clock_core.h"

#include <sticky_ui.h>

uint32_t clk_next(uint32_t now, clk_offset_fn offset, int hour, int minute, uint32_t days) {
  const int32_t off_now = offset(now);
  const uint32_t local = now + (uint32_t)off_now;
  const uint32_t day0 = local / 86400u;
  const uint32_t at = (uint32_t)(hour * 3600 + minute * 60);
  for (uint32_t k = 0; k <= 7; k++) {
    const uint32_t day = day0 + k;
    const uint32_t wday = (day + 3u) % 7u; /* 0 = Monday; 1970-01-01 was a Thursday */
    if (days && !((days >> wday) & 1u)) continue;
    const uint32_t cand_local = day * 86400u + at;
    /* back to UTC with the offset valid at that time (daylight saving may differ) */
    const uint32_t guess = cand_local - (uint32_t)off_now;
    const uint32_t cand = cand_local - (uint32_t)offset(guess);
    if (cand > now) return cand;
  }
  return 0;
}

uint32_t clk_ms_to_minute(uint32_t now, uint32_t ms_in_second) {
  const uint32_t into = (now % 60u) * 1000u + ms_in_second;
  const uint32_t left = 60000u - (into % 60000u);
  return left ? left : 1;
}

void clk_cat_duration(char* dst, int cap, uint32_t s, int32_t hundredths) {
  const uint32_t h = s / 3600u, m = s / 60u % 60u, sec = s % 60u;
  if (h) {
    sui_cat_int(dst, cap, (int32_t)h);
    sui_cat(dst, cap, ":");
    sui_cat_pad(dst, cap, (int32_t)m, 2);
  } else {
    sui_cat_int(dst, cap, (int32_t)m);
  }
  sui_cat(dst, cap, ":");
  sui_cat_pad(dst, cap, (int32_t)sec, 2);
  if (hundredths >= 0) {
    sui_cat(dst, cap, ",");
    sui_cat_pad(dst, cap, hundredths, 2);
  }
}

int clk_wrap(int value, int delta, int modulo) {
  int v = (value + delta) % modulo;
  return v < 0 ? v + modulo : v;
}
