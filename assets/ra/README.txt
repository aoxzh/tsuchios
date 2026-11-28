TsuchiOS in-game HUD
==================

tsuchi-hud.png is a 720x720 transparent RetroArch input overlay. play.sh
writes an overlay config pointing at it when the current system has no
per-system bezel overlay, so RetroArch composites the HUD over the running
game. It shows the TsuchiOS wordmark and the two in-game hotkeys.

Disable it with overlay=off in System/shaders.conf, or TSUCHI_HUD=0 in the
environment. Dynamic values (battery, clock, notifications) are not possible
with a static PNG; those need a compositor or RetroArch's own OSD/menu.
