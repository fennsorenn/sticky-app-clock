# App UI (`src/main.c`)

## Screens

- Tabs (top row): Clock, Timer, Stopwatch, Alarm.
  - Clock: large time, date, next alarm, running timer's end time. "No time" hint if the clock is unset.
  - Timer: remaining time, end time; +/- buttons (1/5 min, 10/30 s, greyed while running);
    Start/Pause/Continue and Reset.
  - Stopwatch: elapsed (hundredths when stopped); Start/Stop/Continue, Lap (while running)
    or Reset; last 6 laps.
  - Alarm: 4 alarms (time, days, On/Off button); tap a row to edit.
- Alarm editor: hour/minute +/- buttons, weekday toggles, quick picks (once/workdays/daily),
  Done (also switches the alarm on).
- Ringing screen (alarm or timer): current time; Snooze (alarms only, 5 min) and Dismiss.
  Beeps beep-beep-pause, stops after 2 min.

## Layout

- Tab bar on top (block area starts at y=72); hidden while `api->asleep()` is 1 (area
  starts at 0).
- Clock tab: the block (time h=180, date, alarm/timer lines) is centred vertically
  between the top of the area and `h - 50` (bottom 50 px left for the OS lock mark).
- `big_centered` compensates for a leading seven-segment '1' so the time looks centred.

## Input

- Tap: buttons as above.
- Swipe left/right, UP/DOWN buttons: switch tabs.
- Action: start/stop on Timer and Stopwatch tabs; confirms in the editor.
- Any button while ringing: silences.

## Refresh

Full refresh on tab/editor/ring changes and on the hour (clock tab); fast otherwise.
