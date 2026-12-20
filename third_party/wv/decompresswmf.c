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

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include "wv.h"

#ifdef HAVE_ZLIB
#include <zlib.h>
#endif

/*lvm007@aha.ru fix */
#ifndef WIN32
#include <sys/types.h>
#endif
#include <sys/stat.h>
#include <fcntl.h>

/*
 * written by thisguy@somewhere.com who doesnt want his name in the source
 */

/*
 * there's some notes in the notes dir on compression
*/

int
setdecom (void)
{
#ifdef HAVE_ZLIB
    return (1);
#else
    wvError (
	     ("libwv was not compiled against zlib, so wmf files cannot be decompressed\n"));
    return (0);
#endif
}

int
decompress (FILE * inputfile, FILE * outputfile, U32 inlen, U32 outlen)
{
#ifdef HAVE_ZLIB
    unsigned char *compr = NULL;
    unsigned char *uncompr = NULL;
    int err;
    uLongf uncomprLen;
    size_t got;
    const U32 max_len = 64u * 1024u * 1024u;

    if (inputfile == NULL || outputfile == NULL)
      {
	  wvError (("danger, file to decompress is NULL\n"));
	  return (-1);
      }

    if (inlen == 0 || outlen == 0 || inlen > max_len || outlen > max_len)
      {
	  wvError (("invalid WMF decompress lengths: in=%u out=%u\n", inlen, outlen));
	  return (-1);
      }

    compr = (unsigned char *) wvMalloc (inlen);
    uncompr = (unsigned char *) wvMalloc (outlen);
    if (compr == NULL || uncompr == NULL)
      {
	  wvError (("no mem to decompress wmf files\n"));
	  wvFree (compr);
	  wvFree (uncompr);
	  return (-1);
      }

    rewind (inputfile);
    got = fread (compr, 1, inlen, inputfile);
    if (got != inlen)
      {
	  wvError (("short read in decompresswmf: got %zu expected %u\n", got, inlen));
	  wvFree (compr);
	  wvFree (uncompr);
	  return (-1);
      }

    uncomprLen = (uLongf) outlen;
    wvTrace (("len is %lu %u\n", (unsigned long) uncomprLen, inlen));

    err = uncompress (uncompr, &uncomprLen, compr, (uLong) inlen);
    wvFree (compr);

    if (err != Z_OK)
      {
	  wvError (("decompress error: %d\n", err));
	  wvFree (uncompr);
	  return (-1);
      }

    rewind (outputfile);
    if (fwrite (uncompr, 1, uncomprLen, outputfile) != uncomprLen)
      {
	  wvError (("unable to write decompressed wmf output\n"));
	  wvFree (uncompr);
	  return (-1);
      }
    fflush (outputfile);
    wvFree (uncompr);
    return 0;
#else
    (void) inputfile;
    (void) outputfile;
    (void) inlen;
    (void) outlen;
    wvError (("libwv was not compiled against zlib, so wmf files cannot be decompressed\n"));
    return (-1);
#endif
}
