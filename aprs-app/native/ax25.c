// meghdoot-ax25 INTERFACE: hands packets between Meghdoot and an AX.25 interface of the Linux kernel.
//
// Reading and writing raw packets needs a privilege (CAP_NET_RAW). Only this small program gets it:
//   sudo setcap cap_net_raw+ep meghdoot-ax25
// It takes amateur radio interfaces only, and never hands its socket out. File descriptor 3 is the
// connection to Meghdoot; one message is one frame, without the leading KISS byte.
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <net/if.h>
#include <net/if_arp.h>
#include <linux/if_packet.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <unistd.h>

#define LINK 3
#define AX25_TYPE 0x0002

static int fail(const char *why) {
    char m[200];
    int n = snprintf(m, sizeof m, "E%s", why);
    send(LINK, m, (size_t)n, MSG_NOSIGNAL);
    return 1;
}

int main(int argc, char **argv) {
    struct ifreq r;
    memset(&r, 0, sizeof r);
    if (argc != 2 || strlen(argv[1]) >= sizeof r.ifr_name) return fail("bad interface name");
    int s = socket(AF_PACKET, SOCK_RAW | SOCK_CLOEXEC, htons(AX25_TYPE));
    if (s < 0) return fail(errno == EPERM ? "not permitted, see README about meghdoot-ax25" : strerror(errno));
    strcpy(r.ifr_name, argv[1]);
    if (ioctl(s, SIOCGIFHWADDR, &r) < 0) return fail("no such interface");
    if (r.ifr_hwaddr.sa_family != ARPHRD_AX25) return fail("not an AX.25 interface");
    struct sockaddr_ll a;
    memset(&a, 0, sizeof a);
    a.sll_family = AF_PACKET;
    a.sll_protocol = htons(AX25_TYPE);
    a.sll_ifindex = (int)if_nametoindex(argv[1]);
    if (a.sll_ifindex == 0 || bind(s, (struct sockaddr *)&a, sizeof a) < 0) return fail(strerror(errno));
    prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
    send(LINK, "K", 1, MSG_NOSIGNAL);
    unsigned char b[2048];
    struct pollfd p[2] = { { .fd = s, .events = POLLIN }, { .fd = LINK, .events = POLLIN } };
    while (poll(p, 2, -1) >= 0 || errno == EINTR) {
        if (p[0].revents & POLLIN) {
            struct sockaddr_ll from;
            socklen_t len = sizeof from;
            ssize_t n = recvfrom(s, b, sizeof b, 0, (struct sockaddr *)&from, &len);
            // The first byte is the KISS command, 0 for data. Our own packets come back too; leave them out.
            if (n > 1 && b[0] == 0 && from.sll_pkttype != PACKET_OUTGOING && send(LINK, b + 1, (size_t)n - 1, MSG_NOSIGNAL | MSG_DONTWAIT) < 0 && errno != EAGAIN) return 0;
        } else if (p[0].revents) return 0;
        if (p[1].revents & POLLIN) {
            ssize_t n = recv(LINK, b + 1, sizeof b - 1, 0);
            if (n <= 0) return 0;
            b[0] = 0;
            if (send(s, b, (size_t)n + 1, 0) < 0 && errno != ENOBUFS && errno != ENETDOWN) return 0;
        } else if (p[1].revents) return 0;
    }
    return 0;
}
