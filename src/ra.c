/* RetroArch network command port (UDP, localhost by default).
 *
 * One implementation for the power daemon's hotkeys and the launcher's quick
 * menu. Tests override TSUCHI_RA_HOST / TSUCHI_RA_PORT. */
#define _GNU_SOURCE
#include "tsuchi.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int ra_command(const char *cmd, char *reply, int n) {
    if (!cmd || !*cmd) return -1;
    if (reply && n > 0) reply[0] = 0;
    const char *host = getenv("TSUCHI_RA_HOST");
    if (!host || !*host) host = "127.0.0.1";
    int port = 55355;
    const char *ps = getenv("TSUCHI_RA_PORT");
    if (ps && *ps) {
        int v = atoi(ps);
        if (v > 0 && v < 65536) port = v;
    }
    int s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (s < 0) return -2;
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, host, &a.sin_addr) != 1) {
        close(s);
        return -2;
    }
    if (sendto(s, cmd, strlen(cmd), 0, (struct sockaddr *)&a, sizeof(a)) < 0) {
        close(s);
        return -2;
    }
    if (reply && n > 0) {
        struct pollfd p = {s, POLLIN, 0};
        if (poll(&p, 1, 300) > 0) {
            ssize_t got = recv(s, reply, (size_t)n - 1, 0);
            if (got >= 0) reply[got] = 0;
        }
    }
    close(s);
    return 0;
}

void ra_quit(void) {
    /* RetroArch polls the network/stdin queue twice per iteration and can
     * drop a single datagram (libretro/RetroArch#4718). Spam QUIT briefly;
     * it is idempotent and this is what the vendor power menu does too. */
    for (int i = 0; i < 12; i++) {
        ra_command("QUIT", NULL, 0);
        usleep(15000);
    }
}

void ra_message(const char *fmt, ...) {
    char text[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    char cmd[192];
    snprintf(cmd, sizeof(cmd), "SHOW_MSG %s", text);
    ra_command(cmd, NULL, 0);
}
