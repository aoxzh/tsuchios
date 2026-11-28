#!/bin/sh
# docker shim: point Alpine containers at a package mirror.
#
# The build scripts run ~20 `docker run ... alpine:3.20 ... apk add` steps.
# Where dl-cdn.alpinelinux.org is unreachable (its TLS is cut on some networks
# in China) every one of them fails. build-tsuchios.sh puts this shim first on
# PATH when that happens: for `docker run` of an alpine:3.20 image it adds a
# read-only bind mount of a repositories file naming the mirror, and passes
# every other docker command through unchanged. Package signatures are still
# checked by apk against the keys inside the image.
#
# Env: REAL_DOCKER (the docker binary), ALPINE_REPOSITORIES (the file to mount).
set -eu
real=${REAL_DOCKER:?}
repos=${ALPINE_REPOSITORIES:?}
[ "${1:-}" = run ] || exec "$real" "$@"
alpine=0
for a in "$@"; do
	case "$a" in alpine:3.20|alpine:3.20@*|docker.io/library/alpine:3.20) alpine=1 ;; esac
done
[ "$alpine" = 1 ] || exec "$real" "$@"
shift
exec "$real" run -v "$repos:/etc/apk/repositories:ro" "$@"
