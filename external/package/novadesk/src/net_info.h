/*
 * net_info.h - tiny helper for novadesk's Settings screen: finds the
 * machine's current IPv4 address using glibc's getifaddrs(), with no
 * dependency on any external command (ip/ifconfig) being installed.
 */
#ifndef NOVA_NET_INFO_H
#define NOVA_NET_INFO_H

#include <ifaddrs.h>
#include <netdb.h>
#include <string.h>
#include <stdio.h>
#include <sys/socket.h>
#include <net/if.h>

/* Fills `out` with "<iface>: <ip>" for the first non-loopback IPv4
 * interface that has an address, or "no network" if none is found
 * (e.g. the cable's unplugged, DHCP hasn't completed yet, or this is
 * being tested outside any real network namespace). Returns 1 if an
 * address was found, 0 otherwise. */
static inline int net_get_primary_ipv4(char *out, size_t out_n) {
    struct ifaddrs *ifaddr, *ifa;
    if (getifaddrs(&ifaddr) == -1) {
        snprintf(out, out_n, "no network");
        return 0;
    }

    int found = 0;
    for (ifa = ifaddr; ifa != NULL; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) continue;
        if (ifa->ifa_flags & IFF_LOOPBACK) continue;

        char host[NI_MAXHOST];
        int rc = getnameinfo(ifa->ifa_addr, sizeof(struct sockaddr_in),
                              host, sizeof(host), NULL, 0, NI_NUMERICHOST);
        if (rc != 0) continue;

        snprintf(out, out_n, "%.15s: %.46s", ifa->ifa_name, host);
        found = 1;
        break;
    }

    if (!found) snprintf(out, out_n, "no network");
    freeifaddrs(ifaddr);
    return found;
}

#endif
