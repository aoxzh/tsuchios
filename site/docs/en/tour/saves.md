# Save sharing

Save states and battery saves can move across the LAN without an account, a
cloud, or a program on the computer. The computer uses a browser.

!!! warning
    There is no password. Use it on a network you trust, and turn it off when
    you are done. It is not Syncthing, and it does not discover other devices
    by itself.

## On the device

**Settings → 存档共享**, the Apps tile **存档**, or `osctl ui screen saveshare`.

**A** starts an HTTP server on port **8787**. The page shows whether it is
running. “Send to handheld” pushes the current game's saves to the host in
`save-peer.txt`.

```sh
osctl save on
osctl save status
osctl save off
osctl save peer <host>[:port]
osctl save pc <host>[:port]
osctl save send <host>[:port] <file>
```

## On a computer

Open `http://<device-name>:8787/` (try `tsuchi.local`). The page has two jobs:

1. Download a save from the device.
2. Upload a save to the device. Uploads import straight into the save folder
   unless you uncheck that and park them in `Saves/incoming`.

The optional helper `tools/save-transfer.py` in the repository is a command
line for the same HTTP API (`send`, `receive`, `list`, `pull`). The browser
is enough.

Only save-like filenames are accepted. The server caps a single upload
(64 MB). It does not serve your ROM library.
