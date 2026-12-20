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

/*
Word writes out the rglst as the plcflst by writing out, first, a short integer 
containing the number of LST structures to be written. It then enumerates 
through the rglst, writing out each LSTF structure. It then enumerates through 
the rglst again, deciding, for each LST, whether it has one level 
(LSTF.fSimpleList) or nine levels (!LSTF.fSimpleList). It then writes the 
appropriate number of LVL structures
*/
int
wvGetLST (LST ** lst, U16 * noofLST, U32 offset, U32 len, wvStream * fd)
{
    U16 i, j;
    *lst = NULL;
    *noofLST = 0;

    if (len == 0)
	return (0);

    wvStream_goto (fd, offset);
    wvTrace (("offset is %x, len is %d\n", offset, len));

    *noofLST = read_16ubit (fd);
    wvTrace (("noofLST is %d\n", *noofLST));
    if (*noofLST == 0)
	return (0);
    /* Each LSTF is 28 bytes; reject counts that cannot fit in lcbPlcfLst. */
    if (len < 2 || ((U32) *noofLST * 28) + 2 > len)
      {
	  wvError (("PlcfLst count %d exceeds lcb %u\n", *noofLST, len));
	  *noofLST = 0;
	  return (1);
      }

    *lst = (LST *) wvMalloc (*noofLST * sizeof (LST));
    if (*lst == NULL)
      {
	  wvError (
		   ("NO MEM 1, failed to alloc %d bytes\n",
		    *noofLST * sizeof (LST)));
	  return (1);
      }

    for (i = 0; i < *noofLST; i++)
      {
	  wvGetLSTF (&((*lst)[i].lstf), fd);
	  if ((*lst)[i].lstf.fSimpleList)
	    {
		(*lst)[i].lvl = (LVL *) wvMalloc (sizeof (LVL));
		(*lst)[i].current_no = (U32 *) wvMalloc (sizeof (U32));
	    }
	  else
	    {
		(*lst)[i].lvl = (LVL *) wvMalloc (9 * sizeof (LVL));
		(*lst)[i].current_no = (U32 *) wvMalloc (9 * sizeof (U32));
	    }
	  if ((*lst)[i].lvl == NULL || (*lst)[i].current_no == NULL)
	    {
		wvError (("NO MEM 1, failed to alloc LST levels\n"));
		*noofLST = i;
		return (1);
	    }
      }
    for (i = 0; i < *noofLST; i++)
      {
	  wvTrace (("getting lvl, the id is %x\n", (*lst)[i].lstf.lsid));
	  if ((*lst)[i].lstf.fSimpleList)
	    {
		wvTrace (("simple 1\n"));
		wvGetLVL (&((*lst)[i].lvl[0]), fd);
		(*lst)[i].current_no[0] = (*lst)[i].lvl[0].lvlf.iStartAt;
	    }
	  else
	    {
		wvTrace (("complex 9\n"));
		for (j = 0; j < 9; j++)
		  {
		      wvGetLVL (&((*lst)[i].lvl[j]), fd);
		      (*lst)[i].current_no[j] = (*lst)[i].lvl[j].lvlf.iStartAt;
		  }
	    }
      }
    return (0);
}

void
wvGetLSTF (LSTF * item, wvStream * fd)
{
    int i;
    U8 temp8;
#ifdef PURIFY
    wvInitLSTF (item);
#endif
    item->lsid = read_32ubit (fd);
    wvTrace (("lsid is %x\n", item->lsid));
    item->tplc = read_32ubit (fd);
    for (i = 0; i < 9; i++)
	item->rgistd[i] = read_16ubit (fd);
    temp8 = read_8ubit (fd);
    item->fSimpleList = temp8 & 0x01;
    item->fRestartHdn = (temp8 & 0x02) >> 1;
    item->fAutoNum = (temp8 & 0x04) >> 2;
    item->fPreRTF = (temp8 & 0x08) >> 3;
    item->fHybrid = (temp8 & 0x10) >> 4;
    item->reserved1 = (temp8 & 0xE0) >> 5;
    item->reserved2 = read_8ubit (fd);
}

void
wvInitLSTF (LSTF * item)
{
    int i;
    item->lsid = 0;
    item->tplc = 0;
    for (i = 0; i < 9; i++)
	item->rgistd[i] = 0;
    item->fSimpleList = 0;
    item->fRestartHdn = 0;
    item->fAutoNum = 0;
    item->fPreRTF = 0;
    item->fHybrid = 0;
    item->reserved1 = 0;
    item->reserved2 = 0;
}


int
wvGetLSTF_PLCF (LSTF ** lstf, U32 ** pos, U32 * nolstf, U32 offset, U32 len,
		wvStream * fd)
{
    U32 i;
    if (len < 4 || len > 32u * 1024u * 1024u)
      {
	  /* PLCFs larger than 32 MiB are not real; the cap blocks a file-chosen allocation. */
	  *lstf = NULL;
	  *pos = NULL;
	  *nolstf = 0;
	  return (len == 0 ? 0 : 1);
      }
    else
      {
	  *nolstf = (len - 4) / (cbLSTF + 4);
	  if (*nolstf > UINT32_MAX / sizeof (U32) - 1
	      || *nolstf > UINT32_MAX / sizeof (LSTF))
	    {
		*lstf = NULL;
		*pos = NULL;
		*nolstf = 0;
		return (1);
	    }
	  *pos = (U32 *) wvMalloc ((*nolstf + 1) * sizeof (U32));
	  if (*pos == NULL)
	    {
		wvError (
			 ("NO MEM 1, failed to alloc %d bytes\n",
			  (*nolstf + 1) * sizeof (U32)));
		*lstf = NULL;
		*nolstf = 0;
		return (1);
	    }

	  *lstf = (LSTF *) wvMalloc (*nolstf * sizeof (LSTF));
	  if (*lstf == NULL)
	    {
		wvError (
			 ("NO MEM 1, failed to alloc %d bytes\n",
			  *nolstf * sizeof (LSTF)));
		wvFree (*pos);
		*pos = NULL;
		*lstf = NULL;
		*nolstf = 0;
		return (1);
	    }
	  wvStream_goto (fd, offset);
	  for (i = 0; i <= *nolstf; i++)
	      (*pos)[i] = read_32ubit (fd);
	  for (i = 0; i < *nolstf; i++)
	      wvGetLSTF (&((*lstf)[i]), fd);
      }
    return (0);
}


void
wvReleaseLST (LST ** lst, U16 noofLST)
{
    int i, j;
    if ((lst == NULL) || (*lst == NULL))
	return;
    for (i = 0; i < noofLST; i++)
      {
	  if ((*lst)[i].lstf.fSimpleList)
	      wvReleaseLVL (&((*lst)[i].lvl[0]));
	  else
	      for (j = 0; j < 9; j++)
		  wvReleaseLVL (&((*lst)[i].lvl[j]));
	  wvFree ((*lst)[i].current_no);
	  wvFree ((*lst)[i].lvl);
      }
    wvFree (*lst);
}

/*
Using the LFO's List ID, search the rglst for the LST with that List ID.
*/
LST *
wvSearchLST (U32 id, LST * lst, U16 noofLST)
{
    int i;
    for (i = 0; i < noofLST; i++)
      {
	  if (lst[i].lstf.lsid == id)
	    {
		wvTrace (("found id %x\n", id));
		return (&(lst[i]));
	    }
      }
    wvWarning ("Couldn't find list id %x\n", id);
    return (NULL);
}


int
wvInitLST (LST * lst)
{
    U16 j;
    wvInitLSTF (&lst->lstf);
    lst->lvl = (LVL *) wvMalloc (9 * sizeof (LVL));
    lst->current_no = (U32 *) wvMalloc (9 * sizeof (U32));

    for (j = 0; j < 9; j++)
      {
	  wvInitLVL (&(lst->lvl[j]));
	  lst->current_no[j] = lst->lvl[j].lvlf.iStartAt;
      }
    return (0);
}
