/* Tests unitaires de durcissement mémoire et flux pour third_party/wv (Étape 1). */
#include "wv.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

static void
write_le16 (U8 * p, U16 v)
{
    p[0] = (U8) (v & 0xFF);
    p[1] = (U8) ((v >> 8) & 0xFF);
}

static void
write_le32 (U8 * p, U32 v)
{
    p[0] = (U8) (v & 0xFF);
    p[1] = (U8) ((v >> 8) & 0xFF);
    p[2] = (U8) ((v >> 16) & 0xFF);
    p[3] = (U8) ((v >> 24) & 0xFF);
}

static void
test_fkp_bounds_and_isolation (void)
{
    U8 *buf1 = (U8 *) calloc (1, 1024);
    U8 *buf2 = (U8 *) calloc (1, 1024);
    wvStream *s1 = NULL, *s2 = NULL;
    PAPX_FKP fkp1, fkp2;
    CHPX_FKP cfkp;

    assert (buf1 != NULL && buf2 != NULL);
    /* Page 1 : crun=255 malveillant (max légal [MS-DOC] : 29 PAPX, 101 CHPX) */
    buf1[512 + 511] = 255;
    write_le32 (buf1 + 512, 0x1111);
    buf2[512 + 511] = 1;
    write_le32 (buf2 + 512, 0x2222);
    write_le32 (buf2 + 512 + 4, 0x2230);

    wvStream_memory_create (&s1, (char *) buf1, 1024);
    wvStream_memory_create (&s2, (char *) buf2, 1024);

    wvGetPAPX_FKP (WORD8, &fkp1, 1, s1);
    assert (fkp1.crun == 29);
    assert (fkp1.rgfc != NULL && fkp1.rgfc[0] == 0x1111);

    /* Même pn=1 sur un second flux : aucune contamination inter-documents */
    wvGetPAPX_FKP (WORD8, &fkp2, 1, s2);
    assert (fkp2.crun == 1);
    assert (fkp2.rgfc != NULL && fkp2.rgfc[0] == 0x2222);

    wvReleasePAPX_FKP (&fkp1);
    wvReleasePAPX_FKP (&fkp2);

    wvGetCHPX_FKP (WORD8, &cfkp, 1, s1);
    assert (cfkp.crun == 101);
    wvReleaseCHPX_FKP (&cfkp);

    /* Page hors limites du flux */
    wvGetPAPX_FKP (WORD8, &fkp1, 99, s1);
    assert (fkp1.crun == 0 && fkp1.rgfc != NULL);
    wvReleasePAPX_FKP (&fkp1);

    wvStream_close (s1);
    wvStream_close (s2);
}

static void
test_papx_chpx_page_clamping (void)
{
    U8 page[512];
    PAPX papx;
    CHPX chpx;
    U16 pos;

    memset (page, 0xAA, sizeof (page));
    page[508] = 255;
    pos = 508;
    wvGetPAPX (WORD8, &papx, page, &pos);
    assert (papx.cb <= 4);
    wvReleasePAPX (&papx);

    page[510] = 200;
    pos = 510;
    wvGetCHPX (WORD8, &chpx, page, &pos);
    assert (chpx.cbGrpprl <= 1);
    wvReleaseCHPX (&chpx);
}

static void
test_stsh_bounds (void)
{
    U8 *stsh_buf = (U8 *) calloc (1, 256);
    U8 *p = stsh_buf;
    wvStream *s = NULL;
    STSH stsh;

    assert (stsh_buf != NULL);
    write_le16 (p, 18); p += 2;            /* cbStshi */
    write_le16 (p, 2);  p += 2;            /* cstd = 2 (<= 10) */
    write_le16 (p, 10); p += 2;            /* cbSTDBaseInFile */
    p += 14;                               /* reste de STSHI */
    write_le16 (p, 16); p += 2;            /* STD[0] cbStd */
    write_le16 (p, 0);  p += 2;            /* sti */
    write_le16 (p, (999 << 4) | 1); p += 2;/* sgc=1, istdBase=999 hors bornes */
    write_le16 (p, 2);  p += 2;            /* cupx=2 */
    write_le16 (p, 0);  p += 2;            /* bchUpe */
    write_le16 (p, 0);  p += 2;            /* flags */
    write_le16 (p, 0);  p += 2;            /* xstzName len=0 */
    write_le16 (p, 0);  p += 2;            /* NUL */
    write_le16 (p, 1);  p += 2;            /* cbUPX=1 (< 2) */
    write_le16 (p, 0);                     /* STD[1] vide */

    wvStream_memory_create (&s, (char *) stsh_buf, 256);
    memset (&stsh, 0, sizeof (stsh));
    wvGetSTSH (&stsh, 0, 256, s);
    assert (stsh.Stshi.cstd == 2);
    wvReleaseSTSH (&stsh);
    wvStream_close (s);
}

static void
test_lvl_copy_full_utf16 (void)
{
    LVL src, dst;
    int i;

    wvInitLVL (&src);
    wvInitLVL (&dst);
    src.numbertext = (U16 *) wvMalloc (sizeof (U16) * 12);
    assert (src.numbertext != NULL);
    src.numbertext[0] = 10;
    for (i = 1; i <= 10; i++)
	src.numbertext[i] = (U16) (0x0040 + i);
    src.numbertext[11] = 0;

    wvCopyLVL (&dst, &src);
    assert (dst.numbertext != NULL);
    for (i = 0; i <= 11; i++)
	assert (dst.numbertext[i] == src.numbertext[i]);

    wvReleaseLVL (&src);
    wvReleaseLVL (&dst);
}

static void
test_fbse_bitmap_bounds (void)
{
    U8 *b = (U8 *) calloc (1, 64);
    wvStream *s = NULL;
    BitmapBlip bm;
    MSOFBH hdr = { 0, msobiPNG, msofbtBlipFirst + msoblipPNG, 4 };
    U32 c;

    assert (b != NULL);
    wvStream_memory_create (&s, (char *) b, 64);

    /* cbLength < 17 ne doit pas sous-dépasser */
    c = wvGetBitmap (&bm, &hdr, s);
    assert (bm.m_pvBits == NULL);
    assert (c >= 17);

    /* Un BLIP valide doit retourner exactement cbLength octets consommés */
    wvStream_rewind (s);
    hdr.cbLength = 40;
    c = wvGetBitmap (&bm, &hdr, s);
    assert (c == 40);
    assert (bm.m_pvBits != NULL);
    wvStream_close (bm.m_pvBits);

    /* JPEG CMYK 0x6E2 n'a qu'un seul UID, contrairement à 0x6E3. */
    wvStream_rewind (s);
    hdr.inst = msobiCMYKJPEG;
    hdr.fbt = msofbtBlipFirst + msoblipJPEG;
    hdr.cbLength = 40;
    c = wvGetBitmap (&bm, &hdr, s);
    assert (c == 40);
    assert (bm.m_pvBits != NULL);
    wvStream_close (bm.m_pvBits);

    wvStream_rewind (s);
    hdr.inst = msobiCMYKJPEGUid2;
    hdr.cbLength = 56;
    c = wvGetBitmap (&bm, &hdr, s);
    assert (c == 56);
    assert (bm.m_pvBits != NULL);
    wvStream_close (bm.m_pvBits);
    wvStream_close (s);
}

static void
test_escher_recursion_cap (void)
{
    const int depth = 90;
    size_t sz = (size_t) depth * 8;
    U8 *eb = (U8 *) calloc (1, sz);
    wvStream *s = NULL;
    MSOFBH root = { 0xF, 0, msofbtSpgrContainer, (U32) sz };
    SpgrContainer spgr;
    int i;

    assert (eb != NULL);
    for (i = 0; i < depth; i++)
      {
	  write_le16 (eb + i * 8, 0x000F);
	  write_le16 (eb + i * 8 + 2, msofbtSpgrContainer);
	  write_le32 (eb + i * 8 + 4, (U32) ((depth - i - 1) * 8));
      }

    wvStream_memory_create (&s, (char *) eb, sz);
    wvGetSpgrContainer (&spgr, &root, s);
    wvReleaseSpgrContainer (&spgr);
    wvStream_close (s);
}

static void
test_decompresswmf_bounded (void)
{
    const char *msg = "Payload WMF pour test zlib borne sans mmap";
    U8 comp[256];
    uLongf comp_len = sizeof (comp);
    FILE *fin;
    FILE *fout;
    char out[128];

    assert (compress (comp, &comp_len, (const Bytef *) msg, (uLong) strlen (msg)) == Z_OK);
    fin = tmpfile ();
    fout = tmpfile ();
    assert (fin != NULL && fout != NULL);
    assert (fwrite (comp, 1, comp_len, fin) == comp_len);
    fflush (fin);

    assert (decompress (fin, fout, (U32) comp_len, (U32) strlen (msg)) == 0);
    memset (out, 0, sizeof (out));
    rewind (fout);
    assert (fread (out, 1, strlen (msg), fout) == strlen (msg));
    assert (strcmp (out, msg) == 0);

    /* Taille aberrante rejetée sans allocation */
    assert (decompress (fin, fout, 0xFFFFFFFFu, 100) == -1);

    fclose (fin);
    fclose (fout);
}

static void
test_std_unterminated_8bit_name (void)
{
    U8 *buf = (U8 *) calloc (1, 32);
    wvStream *s = NULL;
    STD std;

    assert (buf != NULL);
    /* baselen = 8 (Word 6, count < 10): len = 0 mais octet suivant non nul */
    write_le16 (buf + 0, 0);	/* sti */
    write_le16 (buf + 2, 2);	/* sgc = sgcChp */
    write_le16 (buf + 4, 0);	/* cupx = 0 */
    write_le16 (buf + 6, 0);	/* bchUpe */
    buf[8] = 0;			/* len = 0 */
    buf[9] = 'A';		/* terminateur corrompu (non nul) */

    wvStream_memory_create (&s, (char *) buf, 32);
    wvGetSTD (&std, 8, 12, s);
    assert (std.xstzName != NULL);
    assert (strlen (std.xstzName) <= 1);
    wvReleaseSTD (&std);
    wvStream_close (s);
}

static void
test_sttbf_oom_cap (void)
{
    U8 *buf = (U8 *) calloc (1, 16);
    wvStream *s = NULL;
    STTBF sttbf;

    assert (buf != NULL);
    write_le16 (buf + 0, 0xFFFF);	/* extended */
    write_le16 (buf + 2, 0xFFFF);	/* nostrings = 65535 */
    write_le16 (buf + 4, 0xFFFF);	/* extradatalen = 65535 (~4 GiB) */

    wvStream_memory_create (&s, (char *) buf, 16);
    wvGetSTTBF (&sttbf, 0, 0xFFFFFFFFu, s);
    assert (sttbf.nostrings == 0);
    wvReleaseSTTBF (&sttbf);
    wvStream_close (s);
}

static void
test_bte_empty_list (void)
{
    BTE bte;

    memset (&bte, 0, sizeof (bte));
    assert (wvGetBTE_FromFC (&bte, 100, NULL, NULL, 0) == 1);
}

static void
test_fopt_bounds_and_odd_length (void)
{
    U8 *buf = (U8 *) calloc (1, 32);
    wvStream *s = NULL;
    FOPTE *fopte = NULL;
    MSOFBH hdr = { 0, 1, msofbtOPT, 13 }; /* cbLength non multiple de 6 */
    U32 consumed;

    assert (buf != NULL);
    /* Une entrée fComplex=1 avec op=0x7FFFFFFF (dépassant cbLength) */
    write_le16 (buf + 0, 0x8001); /* pid=1, fComplex=1 */
    write_le32 (buf + 2, 0x7FFFFFFFu);

    wvStream_memory_create (&s, (char *) buf, 32);
    consumed = wvGetFOPTEArray (&fopte, &hdr, s);
    assert (consumed <= hdr.cbLength);
    wvReleaseFOPTEArray (&fopte);
    wvStream_close (s);
}

static void
test_dg_container_init (void)
{
    DgContainer dg;

    memset (&dg, 0xA5, sizeof (dg));
    wvInitDgContainer (&dg);
    assert (dg.no_spgrcontainer == 0);
    assert (dg.spgrcontainer == NULL);
    assert (dg.no_spcontainer == 0);
    assert (dg.spcontainer == NULL);
    wvReleaseDgContainer (&dg);
}

static void
test_xst_null_pointer (void)
{
    U8 *buf = (U8 *) calloc (1, 16);
    wvStream *s = NULL;

    assert (buf != NULL);
    wvStream_memory_create (&s, (char *) buf, 16);
    wvGetXst (NULL, 0, 16, s);
    wvStream_close (s);
}

static void
test_fmtmsg_long_string (void)
{
    char big[2048];
    char *msg;

    memset (big, 'A', sizeof (big) - 1);
    big[sizeof (big) - 1] = '\0';
    msg = wvFmtMsg ("%s", big);
    assert (msg != NULL);
    assert (strlen (msg) < 1024);
}

static void
test_clx_bounds (void)
{
    U8 *buf = (U8 *) calloc (1, 32);
    wvStream *s = NULL;
    CLX clx;

    assert (buf != NULL);
    /* clxt = 1 (grpprl) avec cb = 0xFFFF dépassant la longueur lcb=16 */
    buf[0] = 1;
    write_le16 (buf + 1, 0xFFFF);

    wvStream_memory_create (&s, (char *) buf, 32);
    wvInitCLX (&clx);
    wvGetCLX (WORD8, &clx, 0, 16, 0, s);
    assert (clx.grpprl_count == 0);
    wvReleaseCLX (&clx);
    wvStream_close (s);
}

static void
test_plcf_bounds (void)
{
    U8 *buf = (U8 *) calloc (1, 16);
    wvStream *s = NULL;
    void *plcf = (void *) 0x1;
    U32 i;

    assert (buf != NULL);
    for (i = 0; i < 16; i++)
	buf[i] = (U8) (i + 1);

    wvStream_memory_create (&s, (char *) buf, 16);

    /* Longueur FIB corrompue : ne pas allouer des gigaoctets. */
    assert (wvGetPLCF (&plcf, 0, 0x70303120u, s) == 1);
    assert (plcf == NULL);

    /* La plage doit tenir dans le flux. */
    plcf = (void *) 0x1;
    assert (wvGetPLCF (&plcf, 8, 16, s) == 1);
    assert (plcf == NULL);

    plcf = NULL;
    assert (wvGetPLCF (&plcf, 0, 8, s) == 0);
    assert (plcf != NULL);
    assert (((U8 *) plcf)[0] == 1);
    assert (((U8 *) plcf)[7] == 8);
    wvFree (plcf);
    wvStream_close (s);
}

static void
test_list_ilvl_bounds (void)
{
    LVL *finallvl = NULL;
    U32 *nos = NULL;
    U8 *nfcs = NULL;
    LVL retlvl;
    LFO *retlfo = NULL;
    LFO *lfo = NULL;
    LST *lst = NULL;
    U32 nolfo = 0;
    U16 noofLST = 0;
    PAP apap;
    U32 i;

    /* Word 6 : nLvlAnm=255 ne doit pas écrire hors bornes dans lst->lvl[9]. */
    memset (&apap, 0, sizeof (apap));
    apap.nLvlAnm = 255;
    apap.anld.nfc = 0;
    wvInitLVL (&retlvl);

    assert (wvGetListEntryInfo (WORD6, &finallvl, &nos, &nfcs, &retlvl,
				&retlfo, &apap, &lfo, NULL, NULL,
				&nolfo, &lst, &noofLST) == 0);
    assert (apap.ilvl <= 8);
    assert (nolfo == 1 && noofLST == 1);
    wvReleaseLVL (&retlvl);

    /* Seconde occurrence du même ANLD avec nLvlAnm=255 : ilvl borné à [0, 8]. */
    apap.nLvlAnm = 255;
    wvInitLVL (&retlvl);
    assert (wvGetListEntryInfo (WORD6, &finallvl, &nos, &nfcs, &retlvl,
				&retlfo, &apap, &lfo, NULL, NULL,
				&nolfo, &lst, &noofLST) == 0);
    assert (apap.ilvl <= 8);
    wvReleaseLVL (&retlvl);

    /* Word 8 : ilvl hors bornes (250) ne doit pas lire hors bornes dans alst->lvl[9]. */
    apap.ilfo = 1;
    apap.ilvl = 250;
    wvInitLVL (&retlvl);
    assert (wvGetListEntryInfo (WORD8, &finallvl, &nos, &nfcs, &retlvl,
				&retlfo, &apap, &lfo, NULL, NULL,
				&nolfo, &lst, &noofLST) == 0);
    assert (apap.ilvl <= 8);
    wvReleaseLVL (&retlvl);

    for (i = 0; i < 9 * nolfo; i++)
	wvReleaseLVL (&finallvl[i]);
    free (finallvl);
    free (nos);
    free (nfcs);
    free (lfo);
    wvReleaseLST (&lst, noofLST);
}

int
main (void)
{
    test_fkp_bounds_and_isolation ();
    test_papx_chpx_page_clamping ();
    test_stsh_bounds ();
    test_lvl_copy_full_utf16 ();
    test_fbse_bitmap_bounds ();
    test_escher_recursion_cap ();
    test_decompresswmf_bounded ();
    test_std_unterminated_8bit_name ();
    test_sttbf_oom_cap ();
    test_bte_empty_list ();
    test_fopt_bounds_and_odd_length ();
    test_dg_container_init ();
    test_xst_null_pointer ();
    test_fmtmsg_long_string ();
    test_clx_bounds ();
    test_plcf_bounds ();
    test_list_ilvl_bounds ();
    return 0;
}
