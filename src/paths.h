#pragma once

/* Runtime files shared by the launcher, the power daemon and the shell control
 * plane (osctl / tsuchi-ctl). These paths are a contract across languages:
 * change one here and the shell side must change in the same commit.
 *
 * tools/tests/test-repo-hygiene.py checks the three FIFO/state endpoints
 * against osctl and tsuchi-ctl. */

#define TS_STATE        "/tmp/tsuchi.state"
#define TS_STATE_TMP    "/tmp/tsuchi.state.tmp"
#define TS_INPUT        "/tmp/tsuchi.input"
#define TS_ACK          "/tmp/tsuchi.ack"

#define TS_INGAME       "/tmp/tsuchi.ingame"
#define TS_QUICKMENU    "/tmp/tsuchi.quickmenu"
#define TS_POWERMENU    "/tmp/tsuchi.powermenu"
#define TS_SCREENOFF    "/tmp/tsuchi.screenoff"
#define TS_STANDBY      "/tmp/tsuchi.standby"
#define TS_ALIVE        "/tmp/tsuchi.alive"
#define TS_DISPLAY      "/tmp/tsuchi.display"
#define TS_VOLUME       "/tmp/tsuchi.volume"
#define TS_BRIGHTNESS   "/tmp/tsuchi.brightness"
#define TS_INTRO_DONE   "/tmp/tsuchi.intro-done"

#define TS_POWERD_PID   "/tmp/tsuchi-powerd.pid"
#define TS_SAVESHARE_PID "/tmp/tsuchi.saveshare.pid"
#define TS_SAVESHARE_LOG "/tmp/tsuchi.saveshare.log"
#define TS_WEB_PID      "/tmp/tsuchi.web.pid"
#define TS_WEB_LOG      "/tmp/tsuchi.web.log"
#define TS_BT_PIN_IN    "/tmp/tsuchi-bt-pin.in"
#define TS_BT_PIN_LOG   "/tmp/tsuchi-bt-pin.log"
#define TS_SCRAPE_JSON  "/tmp/tsuchi-scrape.json"
