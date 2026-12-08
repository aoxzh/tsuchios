# Network and SSH

**Apps → 系统** is the short system list. Network, Bluetooth, display,
sound, time, storage, about, SSH, reboot, and power off.

Left and right on **显示** and **声音** change brightness and volume without
opening settings. **A** on 时间 asks for an NTP sync. **A** on 存储 or 关于
opens the about page (free space, total play time, and the six most-played
games).

## Wi-Fi

**System → 网络** scans. Pick a network, type the password on the on-screen
keyboard, and **A** connects.

```sh
osctl wifi status
osctl wifi connect "<ssid>" "<password>"
```

The password is stored for the supplicant on the device. There is no cloud
account. `osctl doctor` keeps warning until you change the SSH password from
the default `root`.

## Bluetooth

**System → 蓝牙** scans, pairs, and connects. For a device that wants a PIN
or a confirmation code, **SELECT** opens the same keyboard. **A** submits it.

Just Works pairing does not need that step. **Y** starts another scan.

## SSH

SSH is on by default so an agent can take a fresh device. `tsuchi.local` is
the name (mDNS). A second device on the same network is `tsuchi-2.local`.

The SSH page (System → SSH, or Apps → SSH 服务):

- **A** toggles the server.
- **X** changes the password.

Do not turn SSH or Wi-Fi off from a remote session. You will lose the device.
USB still works if the cable was connected before power-on: `adb shell osctl info`.

Key login, once:

```sh
ssh root@tsuchi.local "osctl ssh add-key '$(cat ~/.ssh/id_ed25519.pub)'"
```

## Time

The System page can request NTP. **Settings → 日期与时间** sets the clock by
hand and, when you do, turns network time off until you sync again. The
timezone is a separate row with 22 zones.

## About

The about page is the device identity, storage, and play time. `osctl ui screen about` opens the same page. `osctl activity` prints the same `playtime.txt` rows, longest first, and does not change the file. Neither command changes settings.
