/* wvWare
 * Copyright (C) Caolan McNamara, Dom Lachowicz, and others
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
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include "wv.h"


void
wvGetSED (SED * item, wvStream * fd)
{
    item->fn = (S16) read_16ubit (fd);
    item->fcSepx = read_32ubit (fd);
    item->fnMpr = (S16) read_16ubit (fd);
    item->fcMpr = read_32ubit (fd);
}

int
wvGetSED_PLCF (SED ** item, U32 ** pos, U32 * noitem, U32 offset, U32 len,
	       wvStream * fd)
{
    U32 i;
    if (len < 4 || len > 32u * 1024u * 1024u)
      {
	  /* PLCFs larger than 32 MiB are not real; the cap blocks a file-chosen allocation. */
	  *item = NULL;
	  *pos = NULL;
	  *noitem = 0;
	  return (len == 0 ? 0 : 1);
      }
    else
      {
	  *noitem = (len - 4) / (cbSED + 4);
	  if (*noitem > UINT32_MAX / sizeof (U32) - 1
	      || *noitem > UINT32_MAX / sizeof (SED))
	    {
		*item = NULL;
		*pos = NULL;
		*noitem = 0;
		return (1);
	    }
	  *pos = (U32 *) wvMalloc ((*noitem + 1) * sizeof (U32));
	  if (*pos == NULL)
	    {
		wvError (
			 ("NO MEM 1, failed to alloc %d bytes\n",
			  (*noitem + 1) * sizeof (U32)));
		*item = NULL;
		*noitem = 0;
		return (1);
	    }

	  *item = (SED *) wvMalloc (*noitem * sizeof (SED));
	  if (*item == NULL)
	    {
		wvError (
			 ("NO MEM 1, failed to alloc %d bytes\n",
			  *noitem * sizeof (SED)));
		wvFree (*pos);
		*pos = NULL;
		*item = NULL;
		*noitem = 0;
		return (1);
	    }
	  wvStream_goto (fd, offset);
	  for (i = 0; i <= *noitem; i++)
	      (*pos)[i] = read_32ubit (fd);
	  for (i = 0; i < *noitem; i++)
	      wvGetSED (&((*item)[i]), fd);
      }
    return (0);
}
