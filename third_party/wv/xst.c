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
#include "wv.h"
#include "wvinternal.h"

void
wvFreeXst (Xst ** xst)
{
    Xst *freegroup;
    if ((xst == NULL) || (*xst == NULL))
	return;

    while (*xst != NULL)
      {
	  freegroup = *xst;
	  *xst = (*xst)->next;
	  if (freegroup->u16string != NULL)
	      wvFree (freegroup->u16string);
	  wvFree (freegroup);
      }
}

void
wvGetXst (Xst ** xst, U32 offset, U32 len, wvStream * fd)
{
    U16 clen, i;
    size_t count = 0, limit, streamSize;
    Xst *authorlist;
    Xst *current = NULL;

    if (xst == NULL)
	return;
    *xst = NULL;
    if (len == 0 || fd == NULL)
	return;

    streamSize = wvStream_size (fd);
    if ((size_t) offset >= streamSize)
	return;
    limit = len;
    if (limit > streamSize - (size_t) offset)
	limit = streamSize - (size_t) offset;
    if (limit > 4u * 1024u * 1024u)
	limit = 4u * 1024u * 1024u;
    if (wvStream_goto (fd, offset) == (U32) -1)
	return;

    *xst = (Xst *) wvMalloc (sizeof (Xst));
    authorlist = *xst;

    if (authorlist == NULL)
      {
	  wvError (("not enough mem for annotation group\n"));
	  return;
      }

    authorlist->next = NULL;
    authorlist->u16string = NULL;
    authorlist->noofstrings = 0;
    current = authorlist;

    while (count + 2 <= limit && !wvStream_eof (fd))
      {
	  clen = read_16ubit (fd);
	  count += 2;
	  if ((size_t) clen * 2 > limit - count)
	      break;
	  current->u16string = (U16 *) wvMalloc (((size_t) clen + 1) * sizeof (U16));
	  authorlist->noofstrings++;
	  if (current->u16string == NULL)
	    {
		wvError (
			 ("not enough mem for author string of clen %d\n",
			  clen));
		break;
	    }
	  for (i = 0; i < clen; i++)
	    {
		current->u16string[i] = read_16ubit (fd);
		count += 2;
	    }
	  current->u16string[i] = '\0';

	  if (count + 2 <= limit && !wvStream_eof (fd))
	    {
		current->next = (Xst *) wvMalloc (sizeof (Xst));
		if (current->next == NULL)
		  {
		      wvError (("not enough mem for annotation group\n"));
		      break;
		  }
		current = current->next;
		current->next = NULL;
		current->u16string = NULL;
	    }
      }
}
