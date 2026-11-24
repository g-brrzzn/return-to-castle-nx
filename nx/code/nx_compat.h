/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_compat.h -- fills small gaps in the Switch's BSD socket headers.
//
// Force-included in every file by nx/platform.mk (-include), so the
// upstream sources compile unchanged. Keep this to declarations only.

#ifndef NX_COMPAT_H
#define NX_COMPAT_H

#ifdef __SWITCH__

#include <netinet/in.h>

// libnx defines IPV6_JOIN_GROUP but not struct ipv6_mreq, and the Switch's
// sockets have no IPv6 multicast. net_ip.c still references the type; the
// calls fail at run time and the engine carries on over IPv4.
struct ipv6_mreq {
	struct in6_addr ipv6mr_multiaddr;
	unsigned int    ipv6mr_interface;
};

static inline unsigned int nx_if_nametoindex( const char *ifname )
{
	(void)ifname;
	return 0;
}
#define if_nametoindex nx_if_nametoindex

#endif // __SWITCH__

#endif // NX_COMPAT_H
