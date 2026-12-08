# Power

The power daemon (`tsuchi --powerd`) runs beside the launcher. It reads the
pad without grabbing it, so the same rules work while a game is running.

```text
power button
   ├─ short press  →  sleep, or the power menu, or nothing
   │                  (Settings → 电源键短按)
   └─ long press   →  if a game is running: save, then quit
                      then the power menu
```

## The power menu

Open it by holding power, from **Apps → 电源**, or with `osctl ui screen power`.

It offers sleep, reboot, and power off. Reboot and power off ask you to
confirm. Sleep does not.

`osctl power sleep` and `osctl power wake` are the agent versions. Sleep here
is standby: the screen and a running game go down, **Wi-Fi and SSH stay up**,
so you do not lose the device by putting it to sleep from an SSH session.

`osctl power status` says whether that standby is active.

## Timers

Set these under **Settings → 电源**. See the [settings table](settings.md#power) for the ranges.

- **Screen off** blanks the backlight. The next key only wakes the screen.
- **Sleep** enters standby after you have been idle.
- **Power off after sleep** sets an RTC alarm so a device left in a bag does not sit asleep until the battery is flat.

## In a game

A long press does not dump you to a half-quit emulator. The daemon asks
RetroArch to save state, then quits the game, then opens the power menu.
A short press follows the setting. The default short press sleeps, and it
does not send RetroArch a pause command for a PortMaster port (there is
nothing to pause). It still sleeps the device.

## What is still hardware-dependent

The paths match muOS on this SoC, and the CubeXX has been used for boot,
input, and play. These still need a careful look on a real unit:

- Wi-Fi coming back after sleep (the daemon downs and ups the interface; it does not unload the vendor Wi-Fi driver).
- The panel waking from a very low brightness (the code bumps brightness first, then restores it).
- HDMI.
- Whether the RGB LED colours match the names.

`osctl doctor` is the right first read if a wake did not come back cleanly.
The boot log is `/data/os/boot.log`.
