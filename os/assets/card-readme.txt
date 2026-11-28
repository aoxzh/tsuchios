TsuchiOS — Anbernic H700
========================

This card runs TsuchiOS: a small BusyBox system and the Tsuchi launcher for
Anbernic H700 handhelds. It boots straight into the launcher; you do not need
to install a separate frontend.

Games
-----
Put ROMs on this card or on TF2:

  Roms/<SYSTEM>/<game>

Covers can sit next to a ROM as Imgs/<name>.png. Saves go to Saves/.

Games runtime
-------------
TsuchiOS does not redistribute RetroArch or the vendor binaries. The tested
runtime is the 32-bit RetroArch from the Anbernic H700 Stock OS Modification
for RG CubeXX:

  https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases

Download the image and extract the runtime with tools/stock/make_runtime.sh,
then copy work/stock/ to /mnt/system/stock/ on the system card. The official
Anbernic firmware is at https://win.anbernic.com/download/.

Updates
-------
Copy tsuchios-<target>-<version>.bosupd to the root of this card and power on.
TsuchiOS writes it to the spare A/B slot, verifies it, and reboots. Your ROMs,
saves and settings are not touched. The .bosupd container is inherited from
BaseOS.

SSH
---
  ssh root@tsuchi.local

The default password is root. Change it in System -> SSH, or set ssh_password=
in baseos.conf on this card.

Author
------
TsuchiOS by @aoxzh — follow on X: https://x.com/aoxzh
Based on BaseOS by pvaibhav — https://github.com/pvaibhav/BaseOS
