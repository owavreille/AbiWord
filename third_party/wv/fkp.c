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
#include <string.h>
#include "wv.h"

#include "wvinternal.h"

void
external_wvReleasePAPX_FKP (void)
{
    /* Global FKP cache removed; ownership is per-call via wvReleasePAPX_FKP. */
}

void
external_wvReleaseCHPX_FKP (void)
{
    /* Global FKP cache removed; ownership is per-call via wvReleaseCHPX_FKP. */
}

void
internal_wvReleasePAPX_FKP (PAPX_FKP * fkp)
{
    int i;
    if (!fkp)
	return;
    wvFree (fkp->rgfc);
    fkp->rgfc = NULL;
    wvFree (fkp->rgbx);
    fkp->rgbx = NULL;
    if (fkp->grppapx)
      {
	  for (i = 0; i < fkp->crun; i++)
	      wvReleasePAPX (&(fkp->grppapx[i]));
      }
    fkp->crun = 0;
    wvFree (fkp->grppapx);
    fkp->grppapx = NULL;
}

/*
At offset
511 is a 1-byte count named crun, which is a count of paragraphs in PAPX 
FKPs. Beginning at offset 0 of the FKP is an array of crun+1 FCs, named 
rgfc, which records the beginning and limit FCs of crun paragraphs.

immediately following the fkp.rgfc is an array of 13 byte
entries called BXs. This array called the rgbx is in 1-to-1 correspondence
with the rgfc. The first byte of the ith BX entry contains a single byte
field which gives the word offset of the PAPX that belongs to the paragraph
whose beginning in FC space is rgfc[i] and whose limit is rgfc[i+1] in FC
space. The last 12 bytes of the ith BX entry contain a PHE structure that
stores the current paragraph height of the paragraph whose beginning in FC
space is rgfc[i] and whose limit is rgfc[i+1] in FC space.
*/

/*
The first byte of each BX is the word offset of the PAPX recorded for
the paragraph corresponding to this BX. .. If the byte stored is 0,
this represents a 1 line paragraph 15 pixels high with Normal style
(stc == 0) whose column width is 7980 dxas. The last 12 bytes of
the BX is a PHE structure which stores the current paragraph height
for the paragraph corresponding to the BX. If a plcfphe has an entry 
that maps to the FC for this paragraph, that entry's PHE overrides the PHE
stored in the FKP.11*fkp.crun+4 unused space. As new runs/paragraphs
are recorded in the FKP, unused space is reduced by 17 if CHPX/PAPX
is already recorded and is reduced by 17+sizeof(PAPX) if property is not
already recorded.
*/

void
wvGetPAPX_FKP (wvVersion ver, PAPX_FKP * fkp, U32 pn, wvStream * fd)
{
    int i;
    U8 page[WV_PAGESIZE];
    U16 pos = 0;
    U32 stream_len;
    U8 max_crun;

    wvInitPAPX_FKP (fkp);
    if (!fd)
	return;

    stream_len = wvStream_size (fd);
    if (pn > stream_len / WV_PAGESIZE || (U32) (pn * WV_PAGESIZE) >= stream_len)
      {
	  fkp->rgfc = (U32 *) wvMalloc (sizeof (U32));
	  if (fkp->rgfc)
	      fkp->rgfc[0] = 0;
	  return;
      }

    wvTrace (
	     ("seeking to %x to get crun\n",
	      pn * WV_PAGESIZE + (WV_PAGESIZE - 1)));
    memset (page, 0, sizeof (page));
    if (wvStream_goto (fd, (long) (pn * WV_PAGESIZE)) == (U32) -1)
      {
	  fkp->rgfc = (U32 *) wvMalloc (sizeof (U32));
	  if (fkp->rgfc)
	      fkp->rgfc[0] = 0;
	  return;
      }
    wvStream_read (page, WV_PAGESIZE, 1, fd);
    /* [MS-DOC] 2.9.174 PapxFkp: 4*(crun+1) + cbBX*crun <= 511 */
    max_crun = (ver == WORD8) ? 29 : 46;
    fkp->crun = (U8) page[WV_PAGESIZE - 1];
    if (fkp->crun > max_crun)
	fkp->crun = max_crun;

    fkp->rgfc = (U32 *) wvMalloc (sizeof (U32) * ((size_t) fkp->crun + 1));
    if (fkp->crun > 0)
      {
	  fkp->rgbx = (BX *) wvMalloc (sizeof (BX) * fkp->crun);
	  fkp->grppapx = (PAPX *) wvMalloc (sizeof (PAPX) * fkp->crun);
      }
    if (!fkp->rgfc || (fkp->crun > 0 && (!fkp->rgbx || !fkp->grppapx)))
      {
	  wvFree (fkp->rgfc);
	  wvFree (fkp->rgbx);
	  wvFree (fkp->grppapx);
	  wvInitPAPX_FKP (fkp);
	  return;
      }
    for (i = 0; i < fkp->crun; i++)
	wvInitPAPX (&(fkp->grppapx[i]));

    for (i = 0; i < fkp->crun + 1; i++)
      {
	  fkp->rgfc[i] = bread_32ubit (&(page[pos]), &pos);
	  wvTrace (("rgfc is %x\n", fkp->rgfc[i]));
      }

    for (i = 0; i < fkp->crun; i++)
      {
	  if (ver == WORD8)
	      wvGetBX (&fkp->rgbx[i], page, &pos);
	  else
	      wvGetBX6 (&fkp->rgbx[i], page, &pos);
      }

    for (i = 0; i < fkp->crun; i++)
      {
	  if (fkp->rgbx[i].offset == 0)
	    {
		wvTrace (("i is %d, using clear papx\n", i));
		wvInitPAPX (&(fkp->grppapx[i]));
	    }
	  else
	    {
		wvTrace (
			 ("papx index i is %d, offset is %x\n", i,
			  pn * WV_PAGESIZE + fkp->rgbx[i].offset * 2));
		pos = (U16) (fkp->rgbx[i].offset * 2);
		wvGetPAPX (ver, &(fkp->grppapx[i]), page, &pos);
	    }
      }
}

/*
Using the FC, search the FCs FKP for the largest FC less than the character's FC,
    call it fcTest.
*/
U32
wvSearchNextLargestFCPAPX_FKP (PAPX_FKP * fkp, U32 currentfc)
{
    U32 i = 0;
    U32 until;
    U32 fcTest = 0;

    if (!fkp || !fkp->rgfc)
	return 0;
    until = (U32) fkp->crun + 1;

    while (i < until)
      {
	  wvTrace (("searching fkp %x %x\n", currentfc, fkp->rgfc[i]));
	  if ((wvNormFC (fkp->rgfc[i], NULL) < currentfc)
	      && (wvNormFC (fkp->rgfc[i], NULL) > fcTest))
	      fcTest = wvNormFC (fkp->rgfc[i], NULL);
	  else if (wvNormFC (fkp->rgfc[i], NULL) == currentfc)
	      fcTest = currentfc + 1;
	  i++;
      }

    return (fcTest);
}

U32
wvSearchNextLargestFCCHPX_FKP (CHPX_FKP * fkp, U32 currentfc)
{
    U32 i = 0;
    U32 until;
    U32 fcTest = 0;

    if (!fkp || !fkp->rgfc)
	return 0;
    until = (U32) fkp->crun + 1;

    while (i < until)
      {
	  wvTrace (("searching fkp %x %x\n", currentfc, fkp->rgfc[i]));
	  if ((wvNormFC (fkp->rgfc[i], NULL) <= currentfc)
	      && (wvNormFC (fkp->rgfc[i], NULL) > fcTest))
	      fcTest = wvNormFC (fkp->rgfc[i], NULL);
	  i++;
      }

    return (fcTest);
}

/*
Using the FC of the character, first search the FKP that describes the
character to find the smallest FC in the rgfc that is larger than the character
FC.
*/
U32
wvSearchNextSmallestFCPAPX_FKP (PAPX_FKP * fkp, U32 currentfc)
{
    U32 i = 0;
    U32 fcTest = 0xffffffffL;
    U32 until;

    if (!fkp || !fkp->rgfc)
	return fcTest;
    until = (U32) fkp->crun + 1;

    while (i < until)
      {
	  wvTrace (
		   ("Smallest %x, %x %x\n", currentfc,
		    wvNormFC (fkp->rgfc[i], NULL), wvNormFC (fkp->rgfc[i],
							     NULL)));
	  if ((wvNormFC (fkp->rgfc[i], NULL) > currentfc)
	      && (wvNormFC (fkp->rgfc[i], NULL) < fcTest))
	      fcTest = wvNormFC (fkp->rgfc[i], NULL);
	  i++;
      }
    return (fcTest);
}

void
wvReleasePAPX_FKP (PAPX_FKP * fkp)
{
    internal_wvReleasePAPX_FKP (fkp);
}


void
wvInitPAPX_FKP (PAPX_FKP * fkp)
{
    fkp->rgfc = NULL;
    fkp->rgbx = NULL;
    fkp->crun = 0;
    fkp->grppapx = NULL;
}

int
wvGetIndexFCInFKP_PAPX (PAPX_FKP * fkp, U32 currentfc)
{
    U32 i = 1;			/*was 0, there is something slightly out of sync in the system */
    U32 until;

    if (!fkp || !fkp->rgfc || fkp->crun == 0)
	return 0;
    until = (U32) fkp->crun + 1;

    while (i < until)
      {
	  wvTrace (
		   ("current fc is %x, %x, %x\n", currentfc,
		    wvNormFC (fkp->rgfc[i], NULL), fkp->rgfc[i]));
	  if (wvNormFC (fkp->rgfc[i], NULL) == currentfc)
	      return (i);
	  i++;
      }
    /*
       basically read 
       Algorithm to determine paragraph properties for a paragraph &
       Formatted Disk Page for PAPXs, somehow the currentfc sent in was wrong
       or my understanding is !
     */
    wvTrace (("Shite, fix me %x %x\n", currentfc, fkp->rgfc[0]));
    /*return 1 to make things continue on their merry way */
    return (1);
}

void
internal_wvReleaseCHPX_FKP (CHPX_FKP * fkp)
{
    int i;
    if (!fkp)
	return;
    wvTrace (("chpx fkp b freeed\n"));
    wvFree (fkp->rgfc);
    fkp->rgfc = NULL;
    wvFree (fkp->rgb);
    fkp->rgb = NULL;
    if (fkp->grpchpx)
      {
	  for (i = 0; i < fkp->crun; i++)
	      wvReleaseCHPX (&(fkp->grpchpx[i]));
      }
    fkp->crun = 0;
    wvFree (fkp->grpchpx);
    fkp->grpchpx = NULL;
    wvTrace (("chpx fkp e freeed\n"));
}


/* Character properties 
 * -basically just like PAPX FKPs above
 * however, rather than an array of BX structs in rgbx,
 * there is an array of bytes (giving the word offset to the CHPX) in rgb
 * -JB
 */
void
wvGetCHPX_FKP (wvVersion ver, CHPX_FKP * fkp, U32 pn, wvStream * fd)
{
    int i;
    U8 page[WV_PAGESIZE];
    U16 pos = 0;
    U32 stream_len;

    wvInitCHPX_FKP (fkp);
    if (!fd)
	return;

    stream_len = wvStream_size (fd);
    if (pn > stream_len / WV_PAGESIZE || (U32) (pn * WV_PAGESIZE) >= stream_len)
      {
	  fkp->rgfc = (U32 *) wvMalloc (sizeof (U32));
	  if (fkp->rgfc)
	      fkp->rgfc[0] = 0;
	  return;
      }

    memset (page, 0, sizeof (page));
    if (wvStream_goto (fd, (long) (pn * WV_PAGESIZE)) == (U32) -1)
      {
	  fkp->rgfc = (U32 *) wvMalloc (sizeof (U32));
	  if (fkp->rgfc)
	      fkp->rgfc[0] = 0;
	  return;
      }
    wvStream_read (page, WV_PAGESIZE, 1, fd);
    /* [MS-DOC] 2.9.36 ChpxFkp: 4*(crun+1) + crun <= 511 -> crun <= 101 */
    fkp->crun = (U8) page[WV_PAGESIZE - 1];
    if (fkp->crun > 101)
	fkp->crun = 101;
    wvTrace (("chpx fkp gone to %x\n", pn * WV_PAGESIZE + (WV_PAGESIZE - 1)));
    wvTrace (("crun is %d\n", fkp->crun));
    fkp->rgfc = (U32 *) wvMalloc (sizeof (U32) * ((size_t) fkp->crun + 1));
    if (fkp->crun > 0)
      {
	  fkp->rgb = (U8 *) wvMalloc (sizeof (U8) * fkp->crun);
	  fkp->grpchpx = (CHPX *) wvMalloc (sizeof (CHPX) * fkp->crun);
      }
    if (!fkp->rgfc || (fkp->crun > 0 && (!fkp->rgb || !fkp->grpchpx)))
      {
	  wvFree (fkp->rgfc);
	  wvFree (fkp->rgb);
	  wvFree (fkp->grpchpx);
	  wvInitCHPX_FKP (fkp);
	  return;
      }
    for (i = 0; i < fkp->crun; i++)
	wvInitCHPX (&(fkp->grpchpx[i]));

    for (i = 0; i < fkp->crun + 1; i++)
      {
	  fkp->rgfc[i] = bread_32ubit (&(page[pos]), &pos);
	  wvTrace (("rgfc is %x\n", fkp->rgfc[i]));
      }

    for (i = 0; i < fkp->crun; i++)
	fkp->rgb[i] = bread_8ubit (&(page[pos]), &pos);

    for (i = 0; i < fkp->crun; i++)
      {
	  if (fkp->rgb[i] == 0)
	    {
		wvTrace (("i is %d, using clear chpx\n", i));
		wvInitCHPX (&(fkp->grpchpx[i]));
	    }
	  else
	    {
		wvTrace (
			 ("chpx index i is %d, offset is %x\n", i,
			  (pn * WV_PAGESIZE) + (fkp->rgb[i] * 2)));
		pos = (U16) (fkp->rgb[i] * 2);
		wvGetCHPX (ver, &(fkp->grpchpx[i]), page, &pos);
	    }
      }
}

void
wvReleaseCHPX_FKP (CHPX_FKP * fkp)
{
    internal_wvReleaseCHPX_FKP (fkp);
}


void
wvInitCHPX_FKP (CHPX_FKP * fkp)
{
    fkp->rgfc = NULL;
    fkp->rgb = NULL;
    fkp->crun = 0;
    fkp->grpchpx = NULL;
}
