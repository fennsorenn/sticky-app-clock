# Architecture (app-clock)

Native app for the seed OS (`../os`), built against `../sdk` (sticky_api v1 including the
live-screen and alarm functions) into a loadable ELF, installed to apps slot 3.

| Module | Files | Status |
| --- | --- | --- |
| Core: alarm scheduling, durations | `src/clock_core.{h,c}`, `test/test_clock_core.c` | implemented, host-tested |
| App UI: tabs clock / timer / stopwatch / alarm, alarm editor, ringing screen | `src/main.c`, `src/strings.h` | implemented, mock-tested, not yet on hardware |
| Home icon (Lucide `clock`, license embedded) | `src/icon.h` (generated), `.icon = kIcon` | implemented (branch `feature/app-icons`); needs a host with API v2. Regenerate with `../sdk/tools/svg2icon.py` |

Key decisions:
- Live screen (`set_live`): sleeping keeps the clock on the panel; the OS wakes for the
  minute tick. A running timer/stopwatch on screen or a ringing alarm holds the device
  awake (`keep_awake`) with 1 s ticks.
- Alarms 0-3, the timer (id 4) and snooze (id 5) are OS alarms (`set_alarm`): they ring
  with the app closed or the device asleep. The app re-arms a repeating alarm when it
  rings; an alarm delivered more than 10 min late (device was off) does not ring.
- Sleep frame: while `asleep()` is 1 (OS sleep frame / glance redraw) the tab bar is
  hidden; the OS draws a lock mark in the bottom 50 px.
- State in kv "state" (`saved_t`). The stopwatch keeps its start as wall-clock time, so
  it keeps counting through sleep and reboots without being saved again.
