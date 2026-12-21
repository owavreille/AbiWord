/* Collaboration TCP is unencrypted. Keep every endpoint on loopback
 * until a TLS transport exists.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#ifndef ABI_COLLAB_TCP_LOOPBACK_H
#define ABI_COLLAB_TCP_LOOPBACK_H

#include <cstdio>
#include <string>

inline bool abi_collab_host_is_loopback(const std::string & host)
{
	if (host == "localhost" || host == "127.0.0.1" || host == "::1" || host == "[::1]")
		return true;

	// IPv4 127.0.0.0/8
	unsigned a = 0, b = 0, c = 0, d = 0;
	char extra = 0;
	if (std::sscanf(host.c_str(), "%u.%u.%u.%u%c", &a, &b, &c, &d, &extra) == 4)
		return a == 127 && b <= 255 && c <= 255 && d <= 255;

	return false;
}

#endif
