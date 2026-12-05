/* AbiSource Application Framework
 * Copyright (C) 2005 Hubert Figuiere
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


#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#import <Foundation/Foundation.h>
#import <objc/runtime.h>

/* The symbols stay in libobjc. This SDK no longer declares them. */
extern "C" {
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *pool);
}

#include "../xp/main.cpp"

#include "ap_CocoaApp.h"

static AP_CocoaApp * app = nullptr;
static void * s_pool = nullptr;

void init_platform(void)
{
	s_pool = objc_autoreleasePoolPush();
	app = new AP_CocoaApp(PACKAGE);
	if (app)
		app->initialize();
}

void terminate_platform(void)
{
	if (app) {
		app->shutdown();
		delete app;
		app = nullptr;
	}
	if (s_pool) {
		objc_autoreleasePoolPop(s_pool);
		s_pool = nullptr;
	}
}
