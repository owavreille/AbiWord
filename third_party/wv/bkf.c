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
wvGetBKF (BKF * item, wvStream * fd)
{
    U16 temp16;
#ifdef PURIFY
    wvInitBKF (item);
#endif
    item->ibkl = (S16) read_16ubit (fd);
    temp16 = read_16ubit (fd);
    item->itcFirst = temp16 & 0x007F;
    item->fPub = (temp16 & 0x0080) >> 7;
    item->itcLim = (temp16 & 0x7F00) >> 8;
    item->fCol = (temp16 & 0x8000) >> 15;
}

void
wvInitBKF (BKF * item)
{
    item->ibkl = 0;
    item->itcFirst = 0;
    item->fPub = 0;
    item->itcLim = 0;
    item->fCol = 0;
}

int
wvGetBKF_PLCF (BKF ** bkf, U32 ** pos, U32 * nobkf, U32 offset, U32 len,
	       wvStream * fd)
{
    U32 i;
    if (len < 4 || len > 32u * 1024u * 1024u)
      {
	  /* PLCFs larger than 32 MiB are not real; the cap blocks a file-chosen allocation. */
	  *bkf = NULL;
	  *pos = NULL;
	  *nobkf = 0;
	  return (len == 0 ? 0 : 1);
      }
    else
      {
	  *nobkf = (len - 4) / (cbBKF + 4);
	  if (*nobkf > UINT32_MAX / sizeof (U32) - 1
	      || *nobkf > UINT32_MAX / sizeof (BKF))
	    {
		*bkf = NULL;
		*pos = NULL;
		*nobkf = 0;
		return (1);
	    }
	  *pos = (U32 *) wvMalloc ((*nobkf + 1) * sizeof (U32));
	  if (*pos == NULL)
	    {
		wvError (
			 ("NO MEM 1, failed to alloc %d bytes\n",
			  (*nobkf + 1) * sizeof (U32)));
		*bkf = NULL;
		*nobkf = 0;
		return (1);
	    }

	  *bkf = (BKF *) wvMalloc (*nobkf * sizeof (BKF));
	  if (*bkf == NULL)
	    {
		wvError (
			 ("NO MEM 1, failed to alloc %d bytes\n",
			  *nobkf * sizeof (BKF)));
		wvFree (*pos);
		*pos = NULL;
		*bkf = NULL;
		*nobkf = 0;
		return (1);
	    }
	  wvStream_goto (fd, offset);
	  for (i = 0; i <= *nobkf; i++)
	      (*pos)[i] = read_32ubit (fd);
	  for (i = 0; i < *nobkf; i++)
	      wvGetBKF (&((*bkf)[i]), fd);
      }
    return (0);
}
