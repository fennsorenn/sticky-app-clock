# sticky-app-clock

Clock for the seed OS on the Seeed reTerminal Sticky: clock face, countdown
timer, stopwatch and alarms. It is a live screen (keeps updating instead of the
sleep screen); the alarms and the timer wake the device.

Build with [sticky-sdk](https://github.com/fennsorenn/sticky-sdk) next to this
directory: `make` (German) or `make APP_LANG=en`, `make install SLOT=n`,
`make test` for the unit tests. Releases (tags `v*`) carry both language builds
and a `manifest.json` for the device's app installer (Settings > Apps > Get apps).
