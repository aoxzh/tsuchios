#!/bin/sh
# Runs inside the TsuchiOS rootfs container (see test-ssh-login.sh).
# Replays the boot's password step (rcS -> baseos-config) on a baseos.conf with
# ssh_password=root, starts dropbear with the flags /etc/init.d/dev uses, and
# logs in with the image's own dbclient: a real password login, not a check
# of the hash alone.
set -u
fail() { echo "FAIL: $*"; [ -f /tmp/dropbear.log ] && sed 's/^/  dropbear: /' /tmp/dropbear.log; exit 1; }

printf '# test\nssh_password=root\n' > /tmp/baseos.conf
# hostname(1) is not allowed in a container; everything else must succeed.
BASEOS_HOSTNAME_BIN=/bin/true /usr/sbin/baseos-config /tmp/baseos.conf || fail "baseos-config rc=$?"
[ -s /run/shadow ] || fail "/run/shadow was not written"

mkdir -p /data/dropbear /root
for t in rsa ed25519; do
	dropbearkey -t "$t" -f "/data/dropbear/dropbear_${t}_host_key" >/dev/null 2>&1
done
dropbear -r /data/dropbear/dropbear_rsa_host_key -r /data/dropbear/dropbear_ed25519_host_key \
	-B -F -E -p 2222 2>/tmp/dropbear.log &
sleep 2

out=$(DROPBEAR_PASSWORD=root dbclient -y -y -p 2222 root@127.0.0.1 'echo LOGIN-OK $(id -u)' 2>/tmp/dbclient.log)
[ "$out" = "LOGIN-OK 0" ] || { sed 's/^/  dbclient: /' /tmp/dbclient.log; fail "root/root cannot log in over SSH"; }
echo "ok: root logs in over SSH with the baseos.conf password"

out=$(DROPBEAR_PASSWORD=wrong dbclient -y -y -p 2222 root@127.0.0.1 'echo LOGIN-OK' 2>/dev/null)
[ -z "$out" ] || fail "a wrong password was accepted"
echo "ok: a wrong password is refused"
