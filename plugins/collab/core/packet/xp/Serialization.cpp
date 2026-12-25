/*
 * AbiCollab - Code to enable the modification of remote documents.
 * Copyright (C) 2007 by Marc Maurer <uwog@uwog.net>
 * Copyright (C) 2007 One Laptop Per Child
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA
 * 02110-1301 USA.
 */

#include <cstdint>
#include <stdlib.h>

#include "Serialization.h"

Archive& operator<<( Archive& ar, CompactInt& c )
{
	if (ar.isLoading()) 
	{
		// loading
		uint32_t uval = 0;
		unsigned char byteA = 0;
		c.Val = 0;
		ar << byteA;
		if( byteA & 0x40 ) {
			unsigned char byteB = 0;
			ar << byteB;
			if( byteB & 0x80 ) {
				unsigned char byteC = 0;
				ar << byteC;
				if( byteC & 0x80 ) {
					unsigned char byteD = 0;
					ar << byteD;
					if( byteD & 0x80 ) {
						unsigned char byteE = 0;
						ar << byteE;
						uval = static_cast<uint32_t>(byteE);
					}
					uval = (uval << 7) | static_cast<uint32_t>(byteD & 0x7f);
				}
				uval = (uval << 7) | static_cast<uint32_t>(byteC & 0x7f);
			}
			uval = (uval << 7) | static_cast<uint32_t>(byteB & 0x7f);
		}
		uval = (uval << 6) | static_cast<uint32_t>(byteA & 0x3f);

		// check if we need to negate using unsigned two's-complement wrap
		c.Val = (byteA & 0x80) ? static_cast<int>(0u - uval) : static_cast<int>(uval);
	}
	else
	{
		// saving
		// use unsigned magnitude so INT_MIN does not trigger signed overflow UB
		const bool negative = (c.Val < 0);
		uint32_t val = negative
			? (0u - static_cast<uint32_t>(c.Val))
			: static_cast<uint32_t>(c.Val);
		unsigned char byteA = (unsigned char)((negative ? 0x80 : 0) + ((val < 0x40) ? val : ((val & 0x3f)+0x40)));
		ar << byteA;
		if( byteA & 0x40 ) {
			val >>= 6;
			unsigned char byteB = (unsigned char)((val < 0x80) ? val : ((val & 0x7f)+0x80));
			ar << byteB;
			if( byteB & 0x80 ) {
				val >>= 7;
				unsigned char byteC = (unsigned char)((val < 0x80) ? val : ((val & 0x7f)+0x80));
				ar << byteC;
				if( byteC & 0x80 ) {
					val >>= 7;
					unsigned char byteD = (unsigned char)((val < 0x80) ? val : ((val & 0x7f)+0x80));
					ar << byteD;
					if( byteD & 0x80 ) {
						val >>= 7;
						unsigned char byteE = (unsigned char)(val);
						ar << byteE;
					}
				}
			}
		}
	}
	return ar;
}
