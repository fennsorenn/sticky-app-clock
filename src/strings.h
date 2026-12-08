/* UI strings, language chosen at build time (make APP_LANG=de|en). */
#ifndef CLOCK_STRINGS_H
#define CLOCK_STRINGS_H

#ifdef APP_LANG_DE
#define S_APP_NAME "Uhr"
#define S_TAB_CLOCK "Uhr"
#define S_TAB_TIMER "Timer"
#define S_TAB_WATCH "Stoppuhr"
#define S_TAB_ALARM "Wecker"
#define S_NO_TIME "Uhrzeit nicht gestellt"
#define S_NO_TIME_HINT "Einstellungen > Uhr > Jetzt synchronisieren (WLAN)"
#define S_NEXT_ALARM "Wecker"
#define S_TIMER_RUNS "Timer"
#define S_UNTIL "bis"
#define S_START "Start"
#define S_PAUSE "Pause"
#define S_GO_ON "Weiter"
#define S_RESET "Zurücksetzen"
#define S_STOP "Stopp"
#define S_LAP "Runde"
#define S_ROUND "Runde"
#define S_ON "An"
#define S_OFF "Aus"
#define S_ONCE "einmal"
#define S_DAILY "täglich"
#define S_WORKDAYS "Mo-Fr"
#define S_WEEKEND "Sa, So"
#define S_DONE "Fertig"
#define S_EDIT_ALARM "Wecker stellen"
#define S_RING_ALARM "Wecker"
#define S_RING_TIMER "Timer abgelaufen"
#define S_SNOOZE "Schlummern 5 min"
#define S_DISMISS "Aus"
#define S_TAP_TO_EDIT "Tippen zum Stellen"
#define S_NEED_OS "Dieses System ist zu alt für die Uhr-App."
static const char* const S_WDAY[7] = {"Mo", "Di", "Mi", "Do", "Fr", "Sa", "So"};
static const char* const S_WDAY_LONG[7] = {"Montag", "Dienstag", "Mittwoch", "Donnerstag",
                                           "Freitag", "Samstag", "Sonntag"};
static const char* const S_MONTH[12] = {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli",
                                        "August", "September", "Oktober", "November", "Dezember"};
#define DATE_DAY_FIRST 1
#else
#define S_APP_NAME "Clock"
#define S_TAB_CLOCK "Clock"
#define S_TAB_TIMER "Timer"
#define S_TAB_WATCH "Stopwatch"
#define S_TAB_ALARM "Alarm"
#define S_NO_TIME "Clock not set"
#define S_NO_TIME_HINT "Settings > Clock > Sync now (Wi-Fi)"
#define S_NEXT_ALARM "Alarm"
#define S_TIMER_RUNS "Timer"
#define S_UNTIL "until"
#define S_START "Start"
#define S_PAUSE "Pause"
#define S_GO_ON "Resume"
#define S_RESET "Reset"
#define S_STOP "Stop"
#define S_LAP "Lap"
#define S_ROUND "Lap"
#define S_ON "On"
#define S_OFF "Off"
#define S_ONCE "once"
#define S_DAILY "daily"
#define S_WORKDAYS "Mon-Fri"
#define S_WEEKEND "Sat, Sun"
#define S_DONE "Done"
#define S_EDIT_ALARM "Set alarm"
#define S_RING_ALARM "Alarm"
#define S_RING_TIMER "Time is up"
#define S_SNOOZE "Snooze 5 min"
#define S_DISMISS "Stop"
#define S_TAP_TO_EDIT "Tap to set"
#define S_NEED_OS "This system is too old for the clock app."
static const char* const S_WDAY[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const char* const S_WDAY_LONG[7] = {"Monday", "Tuesday", "Wednesday", "Thursday",
                                           "Friday", "Saturday", "Sunday"};
static const char* const S_MONTH[12] = {"January", "February", "March", "April", "May", "June", "July",
                                        "August", "September", "October", "November", "December"};
#define DATE_DAY_FIRST 0
#endif

#endif
