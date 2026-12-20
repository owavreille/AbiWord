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

/*
 *  Password verification in Microsoft Word 8.0
 *  see D_CREDITS & D_README
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <stdlib.h>
#include <stdio.h>
#ifndef WIN32
#include <sys/types.h>
#endif
#include <string.h>
#include "wv.h"
#undef S32
#include "rc4.h"
#include "md5.h"

#include <gsf/gsf-output-memory.h>
#include <gsf/gsf-infile.h>
#include <gsf/gsf-input.h>
#include <glib.h>

void wvMD5StoreDigest (wvMD5_CTX * mdContext);

static void
makekey (U32 block, rc4_key * key, wvMD5_CTX * valContext)
{
    wvMD5_CTX mdContext;
    U8 pwarray[64];

    memset (pwarray, 0, 64);

    /* 40 bit of hashed password, set by verifypwd() */
    memcpy (pwarray, valContext->digest, 5);

    /* put block number in byte 6...9 */
    pwarray[5] = (U8) (block & 0xFF);
    pwarray[6] = (U8) ((block >> 8) & 0xFF);
    pwarray[7] = (U8) ((block >> 16) & 0xFF);
    pwarray[8] = (U8) ((block >> 24) & 0xFF);

    pwarray[9] = 0x80;
    pwarray[56] = 0x48;

    wvMD5Init (&mdContext);
    wvMD5Update (&mdContext, pwarray, 64);
    wvMD5StoreDigest (&mdContext);
    prepare_key (mdContext.digest, 16, key);
}

static int
verifypwd (U8 pwarray[64], U8 docid[16], U8 salt[64], U8 hashedsalt[16],
	   wvMD5_CTX * valContext)
{
    wvMD5_CTX mdContext1, mdContext2;
    rc4_key key;
    int offset, keyoffset;
    unsigned int tocopy;

    wvMD5Init (&mdContext1);
    wvMD5Update (&mdContext1, pwarray, 64);
    wvMD5StoreDigest (&mdContext1);

    offset = 0;
    keyoffset = 0;
    tocopy = 5;

    wvMD5Init (valContext);

    while (offset != 16)
      {
	  if ((64 - offset) < 5)
	      tocopy = 64 - offset;

	  memcpy (pwarray + offset, mdContext1.digest + keyoffset, tocopy);
	  offset += tocopy;

	  if (offset == 64)
	    {
		wvMD5Update (valContext, pwarray, 64);
		keyoffset = tocopy;
		tocopy = 5 - tocopy;
		offset = 0;
		continue;
	    }

	  keyoffset = 0;
	  tocopy = 5;
	  memcpy (pwarray + offset, docid, 16);
	  offset += 16;
      }

    /* Fix (zero) all but first 16 bytes */

    pwarray[16] = 0x80;
    memset (pwarray + 17, 0, 47);
    pwarray[56] = 0x80;
    pwarray[57] = 0x0A;

    wvMD5Update (valContext, pwarray, 64);
    wvMD5StoreDigest (valContext);

    /* Generate 40-bit RC4 key from 128-bit hashed password */

    makekey (0, &key, valContext);

    rc4 (salt, 16, &key);
    rc4 (hashedsalt, 16, &key);

    salt[16] = 0x80;
    memset (salt + 17, 0, 47);
    salt[56] = 0x80;

    wvMD5Init (&mdContext2);
    wvMD5Update (&mdContext2, salt, 64);
    wvMD5StoreDigest (&mdContext2);

    return (memcmp (mdContext2.digest, hashedsalt, 16));
}

static void
expandpw (U16 password[16], U8 pwarray[64])
{
    /* expandpw expects null terminated 16bit unicode input */
    int i;

    for (i = 0; i < 64; i++)
	pwarray[i] = 0;

    i = 0;
    while (password[i])
      {
	  pwarray[2 * i] = (password[i] & 0xff);
	  pwarray[(2 * i) + 1] = ((password[i] >> 8) & 0xff);
	  i++;
      }

    pwarray[2 * i] = 0x80;
    pwarray[56] = (i << 4);
}

typedef void (*wvMakeRc4Key) (U32 block, rc4_key * key, void *ctx);

static void
makekey_md5_wrap (U32 block, rc4_key * key, void *ctx)
{
    makekey (block, key, (wvMD5_CTX *) ctx);
}

static void
sha1_digest (const U8 * data, gsize len, U8 out[20])
{
    GChecksum *sum = g_checksum_new (G_CHECKSUM_SHA1);
    gsize dlen = 20;
    g_checksum_update (sum, data, (gssize) len);
    g_checksum_get_digest (sum, out, &dlen);
    g_checksum_free (sum);
}

typedef struct
{
    U8 h0[20];
    U32 keySize;
} CryptoApiCtx;

static void
makekey_cryptoapi (U32 block, rc4_key * key, void *ctx)
{
    CryptoApiCtx *c = (CryptoApiCtx *) ctx;
    U8 buf[24];
    U8 digest[20];
    U8 rc4key[16];
    U32 n;

    memcpy (buf, c->h0, 20);
    buf[20] = (U8) (block & 0xFF);
    buf[21] = (U8) ((block >> 8) & 0xFF);
    buf[22] = (U8) ((block >> 16) & 0xFF);
    buf[23] = (U8) ((block >> 24) & 0xFF);
    sha1_digest (buf, 24, digest);

    memset (rc4key, 0, 16);
    n = c->keySize / 8;
    if (c->keySize == 0 || c->keySize == 40)
      {
	  memcpy (rc4key, digest, 5);
	  prepare_key (rc4key, 16, key);
	  return;
      }
    if (n > 16)
	n = 16;
    if (n == 0)
	n = 16;
    memcpy (rc4key, digest, n);
    prepare_key (rc4key, (int) n, key);
}

static int
verify_cryptoapi (wvParseStruct * ps, U32 headerSize, CryptoApiCtx * ctx)
{
    U16 vMajor, vMinor;
    U32 flags, sizeExtra, algId, algIdHash, keySize, providerType;
    U32 saltSize, verifierHashSize;
    U8 salt[16], encVerifier[16], encHash[32];
    U8 pw[32];
    U8 h0in[16 + 32];
    U8 verifier[16], hash[20], check[20];
    rc4_key key;
    U32 i, pwlen = 0;
    U32 pos;

    wvStream_goto (ps->tablefd, 0);
    vMajor = read_16ubit (ps->tablefd);
    vMinor = read_16ubit (ps->tablefd);
    if (vMinor != 2 || (vMajor != 2 && vMajor != 3 && vMajor != 4))
	return (1);

    flags = read_32ubit (ps->tablefd);
    sizeExtra = read_32ubit (ps->tablefd);
    algId = read_32ubit (ps->tablefd);
    algIdHash = read_32ubit (ps->tablefd);
    keySize = read_32ubit (ps->tablefd);
    providerType = read_32ubit (ps->tablefd);
    /* [MS-OFFCRYPTO] fDocProps is bit 3 (0x00000008). */
    if (flags & 0x00000008)
      {
	  if (ps->ole_file)
	    {
		GsfInfile *ole = GSF_INFILE (ps->ole_file);
		GsfInput *enc = gsf_infile_child_by_name (ole, "encryption");
		if (enc == NULL)
		    wvWarning ("CryptoAPI fDocProps set but Encryption stream missing\n");
		else
		    g_object_unref (G_OBJECT (enc));
	    }
      }
    (void) sizeExtra;
    (void) algId;
    (void) algIdHash;
    (void) providerType;
    read_32ubit (ps->tablefd);
    read_32ubit (ps->tablefd);

    pos = 4 + 32;
    if (headerSize < 4)
	headerSize = 512;
    while (pos + 1 < headerSize)
      {
	  U16 ch = read_16ubit (ps->tablefd);
	  pos += 2;
	  if (ch == 0)
	      break;
      }

    saltSize = read_32ubit (ps->tablefd);
    if (saltSize != 16)
	return (1);
    for (i = 0; i < 16; i++)
	salt[i] = read_8ubit (ps->tablefd);
    for (i = 0; i < 16; i++)
	encVerifier[i] = read_8ubit (ps->tablefd);
    verifierHashSize = read_32ubit (ps->tablefd);
    if (verifierHashSize < 20 || verifierHashSize > 32)
	return (1);
    for (i = 0; i < verifierHashSize; i++)
	encHash[i] = read_8ubit (ps->tablefd);

    while (ps->password[pwlen] && pwlen < 16)
      {
	  pw[2 * pwlen] = (U8) (ps->password[pwlen] & 0xff);
	  pw[2 * pwlen + 1] = (U8) ((ps->password[pwlen] >> 8) & 0xff);
	  pwlen++;
      }

    memcpy (h0in, salt, 16);
    memcpy (h0in + 16, pw, pwlen * 2);
    sha1_digest (h0in, 16 + pwlen * 2, ctx->h0);
    ctx->keySize = keySize ? keySize : 40;

    /* The EncryptionVerifier is encrypted with the block-0 RC4 key,
       independently of the Table stream payload. */
    makekey_cryptoapi (0, &key, ctx);
    memcpy (verifier, encVerifier, 16);
    rc4 (verifier, 16, &key);
    memcpy (hash, encHash, 20);
    rc4 (hash, 20, &key);
    sha1_digest (verifier, 16, check);
    return (memcmp (check, hash, 20) != 0);
}

static GsfOutput *
decrypt_rc4_stream (wvStream * enc, U32 clearPrefix, wvMakeRc4Key make,
		    void *ctx)
{
    GsfOutput *out = gsf_output_memory_new ();
    U32 end, j = 0, blk = 0;
    rc4_key key;
    U8 plain[16], crypt[16];

    wvStream_offset_from_end (enc, 0);
    end = wvStream_tell (enc);
    wvStream_goto (enc, 0);
    make (0, &key, ctx);

    while (j < end)
      {
	  U32 n = end - j;
	  U32 i;
	  if (n > 16)
	      n = 16;
	  for (i = 0; i < n; i++)
	      plain[i] = read_8ubit (enc);
	  memcpy (crypt, plain, n);
	  rc4 (crypt, (int) n, &key);
	  for (i = 0; i < n; i++)
	    {
		U8 b = (j + i < clearPrefix) ? plain[i] : crypt[i];
		gsf_output_write (out, 1, &b);
	    }
	  j += n;
	  if ((j % 0x200) == 0)
	    {
		blk++;
		make (blk, &key, ctx);
	    }
      }
    gsf_output_close (out);
    return (out);
}

static U32
wv_le32 (const U8 * p)
{
    return (U32) p[0] | ((U32) p[1] << 8) | ((U32) p[2] << 16) | ((U32) p[3] << 24);
}

static U16
wv_le16 (const U8 * p)
{
    return (U16) (p[0] | (p[1] << 8));
}

static void
wv_rc4_blocks (U8 * buf, U32 len, U32 startBlock, wvMakeRc4Key make, void *ctx)
{
    rc4_key key;
    U32 j = 0;
    U32 blk = startBlock;

    make (blk, &key, ctx);
    while (j < len)
      {
	  U32 n = len - j;
	  if (n > 16)
	      n = 16;
	  rc4 (buf + j, (int) n, &key);
	  j += n;
	  if ((j % 0x200) == 0)
	    {
		blk++;
		make (blk, &key, ctx);
	    }
      }
}

static int
wv_utf16_name_eq (const U8 * name, U32 nbytes, const char *ascii)
{
    U32 i = 0;
    if (name == NULL || ascii == NULL)
	return 0;
    while (ascii[i] && (i * 2 + 1) < nbytes)
      {
	  if (name[i * 2] != (U8) ascii[i] || name[i * 2 + 1] != 0)
	      return 0;
	  i++;
      }
    return ascii[i] == 0;
}

static void
wv_store_plain (U8 ** dst, U32 * cb, const U8 * src, U32 len)
{
    if (*dst)
	wvFree (*dst);
    *cb = 0;
    if (src == NULL || len == 0)
	return;
    *dst = (U8 *) malloc (len);
    if (*dst == NULL)
	return;
    memcpy (*dst, src, len);
    *cb = len;
}

/* [MS-OFFCRYPTO] 2.3.5.4: decrypt the Encryption summary stream. */
static void
wvDecryptEncryptedSummary (wvParseStruct * ps, GsfInput * enc,
			   wvMakeRc4Key make, void *ctx)
{
    gsf_off_t sz;
    U8 *raw = NULL;
    U8 hdr[8];
    U32 descOff, descSize, count, i, pos;

    if (ps == NULL || enc == NULL)
	return;
    sz = gsf_input_size (enc);
    if (sz < 8)
	return;
    raw = (U8 *) malloc ((size_t) sz);
    if (raw == NULL)
	return;
    if (gsf_input_seek (enc, 0, G_SEEK_SET)
	|| gsf_input_read (enc, (size_t) sz, raw) == NULL)
      {
	  free (raw);
	  return;
      }

    memcpy (hdr, raw, 8);
    wv_rc4_blocks (hdr, 8, 0, make, ctx);
    descOff = wv_le32 (hdr);
    descSize = wv_le32 (hdr + 4);
    if (descOff + 4 > (U32) sz || descSize > (U32) sz
	|| descOff + 4 + descSize > (U32) sz)
      {
	  free (raw);
	  return;
      }

    wv_rc4_blocks (raw + descOff, 4 + descSize, 0, make, ctx);
    count = wv_le32 (raw + descOff);
    pos = descOff + 4;
    for (i = 0; i < count && pos + 16 <= descOff + 4 + descSize; i++)
      {
	  U32 streamOff = wv_le32 (raw + pos);
	  U32 streamSize = wv_le32 (raw + pos + 4);
	  U16 block = wv_le16 (raw + pos + 8);
	  U8 nameSize = raw[pos + 10];
	  U8 flags = raw[pos + 11];
	  U32 nameBytes = ((U32) nameSize + 1) * 2;
	  const U8 *name;

	  pos += 16;
	  if (pos + nameBytes > descOff + 4 + descSize)
	      break;
	  name = raw + pos;
	  pos += nameBytes;

	  if ((flags & 0x01) == 0)
	      continue;
	  if (streamOff + streamSize > (U32) sz || streamSize == 0)
	      continue;
	  wv_rc4_blocks (raw + streamOff, streamSize, block, make, ctx);
	  if (wv_utf16_name_eq (name, nameBytes, "\05SummaryInformation"))
	      wv_store_plain (&ps->encSummary, &ps->cbEncSummary,
			      raw + streamOff, streamSize);
	  else if (wv_utf16_name_eq (name, nameBytes, "\05DocumentSummaryInformation"))
	      wv_store_plain (&ps->encDocSummary, &ps->cbEncDocSummary,
			      raw + streamOff, streamSize);
      }
    free (raw);
}

static void
replace_decrypted_streams (wvParseStruct * ps, GsfOutput * outtable,
			   GsfOutput * outmain, GsfOutput * outdata)
{
    if (ps->tablefd0)
	wvStream_close (ps->tablefd0);
    if (ps->tablefd1 && ps->tablefd1 != ps->tablefd0)
	wvStream_close (ps->tablefd1);
    if (ps->summary)
	wvStream_close (ps->summary);
    wvStream_close (ps->mainfd);
    if (ps->data && ps->data != ps->mainfd)
	wvStream_close (ps->data);

    wvStream_memory_create (&ps->tablefd0,
			    g_memdup2 (gsf_output_memory_get_bytes
				       (GSF_OUTPUT_MEMORY (outtable)),
				       gsf_output_size (outtable)),
			    gsf_output_size (outtable));
    wvStream_memory_create (&ps->mainfd,
			    g_memdup2 (gsf_output_memory_get_bytes
				       (GSF_OUTPUT_MEMORY (outmain)),
				       gsf_output_size (outmain)),
			    gsf_output_size (outmain));
    if (outdata)
      {
	  wvStream_memory_create (&ps->data,
				  g_memdup2 (gsf_output_memory_get_bytes
					     (GSF_OUTPUT_MEMORY (outdata)),
					     gsf_output_size (outdata)),
				  gsf_output_size (outdata));
	  g_object_unref (G_OBJECT (outdata));
      }

    g_object_unref (G_OBJECT (outtable));
    g_object_unref (G_OBJECT (outmain));

    ps->tablefd1 = ps->tablefd0;
    wvStream_rewind (ps->tablefd0);
    wvStream_rewind (ps->mainfd);
    if (ps->data)
	wvStream_rewind (ps->data);
    ps->fib.fEncrypted = 0;
    wvGetFIB (&ps->fib, ps->mainfd);
    ps->fib.fEncrypted = 0;
    ps->tablefd = wvWhichTableStream (&ps->fib, ps);
}

int
wvDecrypt97 (wvParseStruct * ps)
{
    GsfOutput *outtable;
    GsfOutput *outmain;
    GsfOutput *outdata = NULL;
    U8 pwarray[64];
    U8 docid[16], salt[64], hashedsalt[16];
    U16 vMajor, vMinor;
    int i;
    wvMD5_CTX valContext;
    CryptoApiCtx capi;
    wvMakeRc4Key make = makekey_md5_wrap;
    void *ctx = &valContext;
    U32 headerSize;

    wvStream_goto (ps->tablefd, 0);
    vMajor = read_16ubit (ps->tablefd);
    vMinor = read_16ubit (ps->tablefd);
    headerSize = ps->fib.lKey;
    if (headerSize < 4)
	headerSize = (vMinor == 2) ? 0 : 52;

    if (vMinor == 2 && (vMajor == 2 || vMajor == 3 || vMajor == 4))
      {
	  if (verify_cryptoapi (ps, headerSize, &capi))
	      return (1);
	  if (headerSize < 4)
	      headerSize = wvStream_tell (ps->tablefd);
	  make = makekey_cryptoapi;
	  ctx = &capi;
	  /* Decrypt the optional Encryption stream when fDocProps is set. */
	  if (ps->ole_file)
	    {
		GsfInfile *ole = GSF_INFILE (ps->ole_file);
		GsfInput *enc = gsf_infile_child_by_name (ole, "encryption");
		if (enc)
		  {
		      wvDecryptEncryptedSummary (ps, enc, make, ctx);
		      g_object_unref (G_OBJECT (enc));
		  }
	    }
      }
    else
      {
	  wvStream_goto (ps->tablefd, 4);
	  for (i = 0; i < 16; i++)
	      docid[i] = read_8ubit (ps->tablefd);
	  for (i = 0; i < 16; i++)
	      salt[i] = read_8ubit (ps->tablefd);
	  for (i = 0; i < 16; i++)
	      hashedsalt[i] = read_8ubit (ps->tablefd);
	  expandpw (ps->password, pwarray);
	  if (verifypwd (pwarray, docid, salt, hashedsalt, &valContext))
	      return (1);
	  if (headerSize < 52)
	      headerSize = 52;
      }

    outtable = decrypt_rc4_stream (ps->tablefd, headerSize, make, ctx);
    outmain = decrypt_rc4_stream (ps->mainfd, 68, make, ctx);
    if (ps->data && ps->data != ps->mainfd)
	outdata = decrypt_rc4_stream (ps->data, 0, make, ctx);

    replace_decrypted_streams (ps, outtable, outmain, outdata);
    return (0);
}


/* 
this is just cut out of wvMD5Final to get the byte order correct
under MSB systems, the previous code was woefully tied to intel
x86

C.
*/
void
wvMD5StoreDigest (wvMD5_CTX * mdContext)
{
    unsigned int i, ii;
    /* store buffer in digest */
    for (i = 0, ii = 0; i < 4; i++, ii += 4)
      {
	  mdContext->digest[ii] = (unsigned char) (mdContext->buf[i] & 0xFF);
	  mdContext->digest[ii + 1] =
	      (unsigned char) ((mdContext->buf[i] >> 8) & 0xFF);
	  mdContext->digest[ii + 2] =
	      (unsigned char) ((mdContext->buf[i] >> 16) & 0xFF);
	  mdContext->digest[ii + 3] =
	      (unsigned char) ((mdContext->buf[i] >> 24) & 0xFF);
      }
}
