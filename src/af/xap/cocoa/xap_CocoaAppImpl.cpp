/* AbiSource Application Framework
 * Copyright (C) 2004 Hubert Figuiere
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

#import <Cocoa/Cocoa.h>

#include "xap_CocoaAppImpl.h"
#include "ut_go_file.h"

bool XAP_CocoaAppImpl::openURL(const char * url)
{
	if (!url || !*url || !UT_go_url_may_open(url))
		return false;

	NSString* str = [[NSString alloc] initWithUTF8String:url];
	NSURL *URL = str ? [NSURL URLWithString:str] : nil;
	if (!URL)
		return false;

	NSWorkspace * space = [NSWorkspace sharedWorkspace];
	return [space openURL:URL] ? true : false;
}

