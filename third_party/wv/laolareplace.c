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
#include <string.h>
#include "wv.h"

#include <gsf/gsf-infile-msole.h>
#include <gsf/gsf-infile.h>
#include <gsf/gsf-input-memory.h>
#include <gsf/gsf-input-stdio.h>

#define OLE_V3_SECTOR_SIZE 512
#define OLE_DIRENT_SIZE 128
#define OLE_MAX_SANITIZE (64 * 1024 * 1024)
#define OLE_FREESECT 0xFFFFFFFFu
#define OLE_ENDOFCHAIN 0xFFFFFFFEu
#define OLE_FATSECT 0xFFFFFFFDu
#define OLE_DIFSECT 0xFFFFFFFCu

static U16
ole_le16 (const U8 * p)
{
    return (U16) (p[0] | (p[1] << 8));
}

static U32
ole_le32 (const U8 * p)
{
    return (U32) p[0] | ((U32) p[1] << 8) | ((U32) p[2] << 16) | ((U32) p[3] << 24);
}

static int
ole_sector_offset (U32 sector, U32 sector_size, gsf_off_t file_size, gsf_off_t * out)
{
    gsf_off_t off;

    if (sector >= OLE_FATSECT)
	return 0;
    off = (gsf_off_t) OLE_V3_SECTOR_SIZE + (gsf_off_t) sector * (gsf_off_t) sector_size;
    if (off < OLE_V3_SECTOR_SIZE || off + (gsf_off_t) sector_size > file_size)
	return 0;
    *out = off;
    return 1;
}

/*
 * [MS-CFB] 2.6.1 / 2.6.3: version 3 stream sizes use only the low 32 bits.
 * Older writers, including Word 97, left the high DWORD uninitialized.
 * Parsers are required to ignore those bits. libgsf currently treats the
 * 64-bit size as authoritative and then drops the stream.
 */
static GsfInput *
wvSanitizeOleV3Sizes (GsfInput * input)
{
    static const U8 signature[8] =
	{ 0xd0, 0xcf, 0x11, 0xe0, 0xa1, 0xb1, 0x1a, 0xe1 };
    gsf_off_t file_size, saved;
    U8 * buf = NULL;
    U32 * fat = NULL;
    U32 sector_size, fat_count, dir_start, difat_start, difat_count;
    U32 fat_len, i, sector, seen, changed = 0;
    gsf_off_t off;
    GsfInput * fixed = NULL;

    if (input == NULL)
	return NULL;

    file_size = gsf_input_size (input);
    if (file_size < OLE_V3_SECTOR_SIZE || file_size > OLE_MAX_SANITIZE)
	return NULL;

    saved = gsf_input_tell (input);
    if (gsf_input_seek (input, 0, G_SEEK_SET))
	return NULL;

    buf = (U8 *) g_malloc ((gsize) file_size);
    if (buf == NULL)
      {
	  gsf_input_seek (input, saved, G_SEEK_SET);
	  return NULL;
      }
    if (gsf_input_read (input, (size_t) file_size, buf) == NULL)
      {
	  g_free (buf);
	  gsf_input_seek (input, saved, G_SEEK_SET);
	  return NULL;
      }
    gsf_input_seek (input, saved, G_SEEK_SET);

    if (memcmp (buf, signature, 8) != 0 || ole_le16 (buf + 0x1a) != 3)
      {
	  g_free (buf);
	  return NULL;
      }

    if (ole_le16 (buf + 0x1e) != 9)
      {
	  g_free (buf);
	  return NULL;
      }
    sector_size = OLE_V3_SECTOR_SIZE;

    fat_count = ole_le32 (buf + 0x2c);
    dir_start = ole_le32 (buf + 0x30);
    difat_start = ole_le32 (buf + 0x44);
    difat_count = ole_le32 (buf + 0x48);
    if (fat_count == 0 || fat_count > 1024 || dir_start >= OLE_FATSECT)
      {
	  g_free (buf);
	  return NULL;
      }

    fat_len = fat_count * (sector_size / 4);
    fat = (U32 *) g_malloc (fat_len * sizeof (U32));
    if (fat == NULL)
      {
	  g_free (buf);
	  return NULL;
      }

    /* Header DIFAT: 109 FAT sector numbers. */
    {
	U32 filled = 0;
	U32 max_difat = difat_count;
	if (max_difat > fat_count)
	    max_difat = fat_count;
	for (i = 0; i < 109 && filled < fat_count; i++)
	  {
	      U32 fat_sector = ole_le32 (buf + 0x4c + i * 4);
	      U32 j;
	      if (fat_sector >= OLE_FATSECT)
		  break;
	      if (!ole_sector_offset (fat_sector, sector_size, file_size, &off))
		{
		    g_free (fat);
		    g_free (buf);
		    return NULL;
		}
	      for (j = 0; j < sector_size / 4; j++)
		  fat[filled * (sector_size / 4) + j] = ole_le32 (buf + off + j * 4);
	      filled++;
	  }

	sector = difat_start;
	seen = 0;
	while (filled < fat_count && sector < OLE_FATSECT && seen <= max_difat)
	  {
	      U32 j;
	      if (!ole_sector_offset (sector, sector_size, file_size, &off))
		  break;
	      for (j = 0; j < (sector_size / 4) - 1 && filled < fat_count; j++)
		{
		    U32 fat_sector = ole_le32 (buf + off + j * 4);
		    gsf_off_t fat_off;
		    U32 k;
		    if (fat_sector >= OLE_FATSECT)
			break;
		    if (!ole_sector_offset (fat_sector, sector_size, file_size, &fat_off))
		      {
			  g_free (fat);
			  g_free (buf);
			  return NULL;
		      }
		    for (k = 0; k < sector_size / 4; k++)
			fat[filled * (sector_size / 4) + k] = ole_le32 (buf + fat_off + k * 4);
		    filled++;
		}
	      sector = ole_le32 (buf + off + sector_size - 4);
	      seen++;
	  }

	if (filled == 0)
	  {
	      g_free (fat);
	      g_free (buf);
	      return NULL;
	  }
	fat_len = filled * (sector_size / 4);
    }

    sector = dir_start;
    seen = 0;
    while (sector < OLE_FATSECT && seen < fat_len)
      {
	  U32 entry;
	  if (!ole_sector_offset (sector, sector_size, file_size, &off))
	      break;
	  for (entry = 0; entry < sector_size / OLE_DIRENT_SIZE; entry++)
	    {
		U8 * dirent = buf + off + entry * OLE_DIRENT_SIZE;
		U16 name_len = ole_le16 (dirent + 64);
		if (name_len < 2)
		    continue;
		if (ole_le32 (dirent + 124) != 0)
		  {
		      dirent[124] = 0;
		      dirent[125] = 0;
		      dirent[126] = 0;
		      dirent[127] = 0;
		      changed = 1;
		  }
	    }
	  if (sector >= fat_len)
	      break;
	  sector = fat[sector];
	  seen++;
      }

    g_free (fat);
    if (!changed)
      {
	  g_free (buf);
	  return NULL;
      }

    fixed = gsf_input_memory_new (buf, file_size, TRUE);
    return fixed;
}

static int
ole_has_word_document (GsfInfile * ole)
{
    GsfInput * stream;

    if (ole == NULL)
	return 0;
    stream = gsf_infile_child_by_name (ole, "WordDocument");
    if (stream == NULL)
	return 0;
    g_object_unref (G_OBJECT (stream));
    return 1;
}

GsfInfile *
wvOpenMsole (GsfInput * input)
{
    GsfInfile * ole;
    GsfInput * fixed;

    if (input == NULL)
	return NULL;

    ole = gsf_infile_msole_new (input, NULL);
    if (ole_has_word_document (ole))
	return ole;
    if (ole != NULL)
	g_object_unref (G_OBJECT (ole));

    fixed = wvSanitizeOleV3Sizes (input);
    if (fixed == NULL)
	return NULL;
    ole = gsf_infile_msole_new (fixed, NULL);
    g_object_unref (G_OBJECT (fixed));
    if (!ole_has_word_document (ole))
      {
	  if (ole != NULL)
	      g_object_unref (G_OBJECT (ole));
	  return NULL;
      }
    return ole;
}

int wvOLEDecode_gsf (wvParseStruct * ps, GsfInput *path, wvStream ** mainfd, wvStream ** tablefd0,
		     wvStream ** tablefd1, wvStream ** data, wvStream ** summary)
{
    GsfInfile *ole_file = NULL;
    int result = 5;

    if (!path) {
      return result;
    }

    ole_file = wvOpenMsole (path);

    if (ole_file != NULL)
      {
	  GsfInput *temp_stream;

	  ps->ole_file = GSF_INPUT(ole_file);

	  wvTrace (("Opened VFS\n"));
	  if ((temp_stream = gsf_infile_child_by_name (ole_file, "WordDocument")) == NULL)
	    {
		*mainfd = NULL;
		wvTrace (("Opening \"WordDocument\" stream\n"));
	    }
	  else
	    {
		wvTrace (("Opened \"WordDocument\" stream\n"));
		wvStream_gsf_create (mainfd, temp_stream);
	    }

	  if ((temp_stream = gsf_infile_child_by_name (ole_file, "1Table")) == NULL)
	    {
		*tablefd1 = NULL;
		wvTrace (("Opening \"1Table\" stream\n"));
	    }
	  else
	    {
		wvTrace (("Opened \"1Table\" stream\n"));
		wvStream_gsf_create (tablefd1, temp_stream);
	    }

	  if ((temp_stream = gsf_infile_child_by_name (ole_file, "0Table")) == NULL)
	    {
		*tablefd0 = NULL;
		wvTrace (("Opening \"0Table\" stream\n"));
	    }
	  else
	    {
		wvTrace (("Opened \"0Table\" stream\n"));
		wvStream_gsf_create (tablefd0, temp_stream);

	    }
	  
	  if ((temp_stream = gsf_infile_child_by_name (ole_file, "Data")) == NULL)
	    {
		*data = NULL;
		wvTrace (("Opening \"Data\" stream\n"));
	    }
	  else
	    {
		wvTrace (("Opened \"Data\" stream\n"));
		wvStream_gsf_create (data, temp_stream);
	    }

	  if ((temp_stream = gsf_infile_child_by_name (ole_file, "\005SummaryInformation")) == NULL)
	    {
		*summary = NULL;
		wvTrace (("Opening \"\\005SummaryInformation\" stream\n"));
	    }
	  else
	    {
		wvTrace (("Opened \"\\005SummaryInformation\" stream\n"));
		wvStream_gsf_create (summary, temp_stream);
	    }

	  result = 0;
      }

    return (result);
}

int
wvOLEDecode (wvParseStruct * ps, char *path, wvStream ** mainfd, wvStream ** tablefd0,
	     wvStream ** tablefd1, wvStream ** data, wvStream ** summary)
{
  GsfInput * input = gsf_input_stdio_new (path, NULL);

  int rval = wvOLEDecode_gsf (ps, input, mainfd, tablefd0, tablefd1, data, summary);
  
  return rval;
}
