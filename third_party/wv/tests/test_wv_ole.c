/* Teste l'ouverture OLE v3 dont le DWORD haut des tailles est non initialisé. */
#include "wv.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <gsf/gsf-infile-msole.h>
#include <gsf/gsf-input-memory.h>
#include <gsf/gsf-input-stdio.h>

static U8 *
read_file (const char * path, gsf_off_t * size_out)
{
    FILE * fp = fopen (path, "rb");
    long size;
    U8 * buf;

    assert (fp != NULL);
    assert (fseek (fp, 0, SEEK_END) == 0);
    size = ftell (fp);
    assert (size > 512);
    rewind (fp);
    buf = (U8 *) malloc ((size_t) size);
    assert (buf != NULL);
    assert (fread (buf, 1, (size_t) size, fp) == (size_t) size);
    fclose (fp);
    *size_out = (gsf_off_t) size;
    return buf;
}

static void
dirty_word_document_size (U8 * buf, gsf_off_t size)
{
    static const U8 name[] = {
	'W', 0, 'o', 0, 'r', 0, 'd', 0, 'D', 0, 'o', 0, 'c', 0, 'u', 0,
	'm', 0, 'e', 0, 'n', 0, 't', 0
    };
    gsf_off_t off;

    for (off = 0; off + 128 <= size; off += 128)
      {
	  if (memcmp (buf + off, name, sizeof (name)) == 0
	      && buf[off + 64] == 26 && buf[off + 65] == 0)
	    {
		buf[off + 124] = 0x63;
		buf[off + 125] = 0x00;
		buf[off + 126] = 0x74;
		buf[off + 127] = 0x00;
		return;
	    }
      }
    assert (!"WordDocument directory entry not found");
}

int
main (int argc, char ** argv)
{
    const char * path;
    U8 * buf;
    gsf_off_t size;
    GsfInput * raw;
    GsfInfile * broken;
    GsfInfile * ole;
    GsfInput * stream;

    assert (argc >= 2);
    path = argv[1];
    wvInit ();

    buf = read_file (path, &size);
    dirty_word_document_size (buf, size);

    raw = gsf_input_memory_new (buf, size, FALSE);
    assert (raw != NULL);
    broken = gsf_infile_msole_new (raw, NULL);
    if (broken != NULL)
      {
	  /* Older/newer libgsf versions differ on whether OLE v3 high-DWORD garbage
	   * hides WordDocument; wvOpenMsole() must succeed regardless. */
	  stream = gsf_infile_child_by_name (broken, "WordDocument");
	  if (stream != NULL)
	      g_object_unref (G_OBJECT (stream));
	  g_object_unref (G_OBJECT (broken));
      }

    ole = wvOpenMsole (raw);
    assert (ole != NULL);
    stream = gsf_infile_child_by_name (ole, "WordDocument");
    assert (stream != NULL);
    assert (gsf_input_size (stream) > 0);
    g_object_unref (G_OBJECT (stream));
    g_object_unref (G_OBJECT (ole));
    g_object_unref (G_OBJECT (raw));
    free (buf);

    /* Fuzz regression: invalid OLE v3 sector shift (>= 32) must not trigger shift UB. */
    {
	static const U8 sig[8] = { 0xd0, 0xcf, 0x11, 0xe0, 0xa1, 0xb1, 0x1a, 0xe1 };
	U8 crafted[512];
	GsfInput * bad;
	GsfInfile * res;

	memset (crafted, 0, sizeof (crafted));
	memcpy (crafted, sig, sizeof (sig));
	crafted[0x1a] = 3;	/* OLE v3 */
	crafted[0x1e] = (U8) (1801 & 0xff);
	crafted[0x1f] = (U8) ((1801 >> 8) & 0xff);

	bad = gsf_input_memory_new (crafted, sizeof (crafted), FALSE);
	assert (bad != NULL);
	res = wvOpenMsole (bad);
	assert (res == NULL);
	g_object_unref (G_OBJECT (bad));
    }

    wvShutdown ();
    return 0;
}
