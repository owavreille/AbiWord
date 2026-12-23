/* Regression tests for Step 2 SPRM decoding and grpprl bounds fixes in wv. */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wv.h"

static void
put_u16 (U8 * buf, size_t * off, U16 v)
{
    buf[(*off)++] = (U8) (v & 0xff);
    buf[(*off)++] = (U8) ((v >> 8) & 0xff);
}

static void
put_u8 (U8 * buf, size_t * off, U8 v)
{
    buf[(*off)++] = v;
}

static void
test_chp_sprms_no_desync (void)
{
    U8 grpprl[128];
    size_t n = 0;
    CHPX chpx;
    CHP chp;
    STSH stsh;

    memset (&stsh, 0, sizeof (stsh));
    wvInitCHP (&chp);

    /* 1. sprmCShd (0x4866, 2 bytes) must NOT fall through into sprmCIdslRMarkDel */
    put_u16 (grpprl, &n, sprmCShd);
    put_u16 (grpprl, &n, 0x0421);

    /* 2. sprmCFBold (0x0835, 1 byte) immediately after sprmCShd */
    put_u16 (grpprl, &n, sprmCFBold);
    put_u8 (grpprl, &n, 1);

    /* 3. sprmCFtcDefault (0x4A3D, 2 bytes): sets ftcAscii/ftcFE/ftcOther, NOT fBold */
    put_u16 (grpprl, &n, sprmCFtcDefault);
    put_u16 (grpprl, &n, 7);

    /* 4. sprmCCharScale (0x4852, 2 bytes) */
    put_u16 (grpprl, &n, sprmCCharScale);
    put_u16 (grpprl, &n, 150);

    /* 5. sprmCKcd (0x2A34, 1 byte) */
    put_u16 (grpprl, &n, sprmCKcd);
    put_u8 (grpprl, &n, 2);

    /* 6. sprmCIdCharType (0x480B, 2 bytes) */
    put_u16 (grpprl, &n, sprmCIdCharType);
    put_u16 (grpprl, &n, 0x1234);

    /* 7. sprmCYsri (0x484E, 2 bytes) */
    put_u16 (grpprl, &n, sprmCYsri);
    put_u16 (grpprl, &n, 0x0001);

    /* 8. sprmCFDiacColor (0x085B, 1 byte) */
    put_u16 (grpprl, &n, sprmCFDiacColor);
    put_u8 (grpprl, &n, 1);

    /* 9. sprmCIcoBi (0x4A60, 2 bytes) */
    put_u16 (grpprl, &n, sprmCIcoBi);
    put_u16 (grpprl, &n, 6);

    /* 10. sprmCHpsInc (0x2A44, 1 byte) */
    put_u16 (grpprl, &n, sprmCHpsInc);
    put_u8 (grpprl, &n, 1);

    /* 11. sprmCHpsNew50 (0xCA49, cch=2 + 2-byte hps) */
    put_u16 (grpprl, &n, sprmCHpsNew50);
    put_u8 (grpprl, &n, 2);
    put_u16 (grpprl, &n, 36);

    /* Sentinel: sprmCFItalic = 1 */
    put_u16 (grpprl, &n, sprmCFItalic);
    put_u8 (grpprl, &n, 1);

    memset (&chpx, 0, sizeof (chpx));
    chpx.cbGrpprl = (U8) n;
    chpx.grpprl = grpprl;
    chpx.istd = istdNormalChar;

    wvApplyCHPXFromBucket (&chp, &chpx, &stsh);

    assert (chp.fBold == 1);
    assert (chp.ftcAscii == 7);
    assert (chp.ftcFE == 7);
    assert (chp.ftcOther == 7);
    assert (chp.icoBidi == 6);
    assert (chp.hps == 36);
    assert (chp.fItalic == 1);

    /* sprmCPlain (0x2A33, 1 byte) followed by sprmCHps = 28 */
    n = 0;
    put_u16 (grpprl, &n, sprmCPlain);
    put_u8 (grpprl, &n, 1);
    put_u16 (grpprl, &n, sprmCHps);
    put_u16 (grpprl, &n, 28);
    chpx.cbGrpprl = (U8) n;
    chp.istd = istdNil;
    wvApplyCHPXFromBucket (&chp, &chpx, &stsh);
    assert (chp.hps == 28);
}

static void
test_pap_sep_tap_field_fixes (void)
{
    U8 grpprl[256];
    size_t n = 0;
    UPXF upxf;
    PAP pap;
    SEP sep;
    SEPX sepx;
    STSH stsh;
    U16 pos = 0;

    memset (&stsh, 0, sizeof (stsh));

    /* sprmPOutLvl: must apply when istd is outside 1..9, ignored for Heading 1..9 */
    wvInitPAP (&pap);
    pap.lvl = 9;
    memset (&upxf, 0, sizeof (upxf));
    n = 0;
    put_u16 (grpprl, &n, sprmPOutLvl);
    put_u8 (grpprl, &n, 2);
    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.istd = 20;
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
    assert (pap.lvl == 2);

    wvInitPAP (&pap);
    pap.lvl = 9;
    upxf.upx.papx.istd = 1; /* Heading 1 */
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
    assert (pap.lvl == 9);

    /* sprmPNest with negative delta, sprmPPc bitmasks, sprmPRuler, sprmTDiagLine,
       sprmPPropRMark, sprmTTextFlow, sprmTVertAlign, sprmTDyaRowHeight */
    wvInitPAP (&pap);
    pap.dxaLeft = 1000;
    n = 0;
    put_u16 (grpprl, &n, sprmPNest);
    put_u16 (grpprl, &n, (U16) ((S16) -300));
    /* sprmPPc: pcVert=2 (bits 4..5 -> 0x20), pcHorz=1 (bits 6..7 -> 0x40) => 0x60 */
    put_u16 (grpprl, &n, sprmPPc);
    put_u8 (grpprl, &n, 0x60);
    /* sprmPRuler (0xC632, spra=6): len=2 + 2 payload bytes */
    put_u16 (grpprl, &n, sprmPRuler);
    put_u8 (grpprl, &n, 2);
    put_u8 (grpprl, &n, 0xaa);
    put_u8 (grpprl, &n, 0xbb);
    /* sprmTDiagLine (0xD62A, spra=6): len=3 + 3 payload bytes */
    put_u16 (grpprl, &n, sprmTDiagLine);
    put_u8 (grpprl, &n, 3);
    put_u8 (grpprl, &n, 1);
    put_u8 (grpprl, &n, 2);
    put_u8 (grpprl, &n, 3);
    /* sprmPPropRMark (0xC63F, spra=6): len=7 + 7 payload bytes */
    put_u16 (grpprl, &n, sprmPPropRMark);
    put_u8 (grpprl, &n, 7);
    put_u8 (grpprl, &n, 1);
    put_u16 (grpprl, &n, 42);
    put_u16 (grpprl, &n, 0);
    put_u16 (grpprl, &n, 0);
    /* sprmTTextFlow (0x7629, spra=3 -> 4 bytes): itcFirst=1, itcLim=3, grpfTFl=0x0005 */
    put_u16 (grpprl, &n, sprmTTextFlow);
    put_u8 (grpprl, &n, 1);
    put_u8 (grpprl, &n, 3);
    put_u16 (grpprl, &n, 0x0005);
    /* sprmTVertAlign (0xD62C, spra=6): len=3, itcFirst=0, itcLim=2, props=2 */
    put_u16 (grpprl, &n, sprmTVertAlign);
    put_u8 (grpprl, &n, 3);
    put_u8 (grpprl, &n, 0);
    put_u8 (grpprl, &n, 2);
    put_u8 (grpprl, &n, 2);
    /* Sentinel: sprmPJc = 2 (right) */
    put_u16 (grpprl, &n, sprmPJc);
    put_u8 (grpprl, &n, 2);

    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.istd = 0;
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
    assert (pap.dxaLeft == 700);
    assert (pap.pcVert == 2);
    assert (pap.pcHorz == 1);
    assert (pap.fPropRMark == 1);
    assert (pap.ibstPropRMark == 42);
    assert (pap.ptap.rgtc[1].fVertical == 1);
    assert (pap.ptap.rgtc[1].fRotateFont == 1);
    assert (pap.ptap.rgtc[2].fVertical == 1);
    assert (pap.ptap.rgtc[0].vertAlign == 2);
    assert (pap.ptap.rgtc[1].vertAlign == 2);
    assert (pap.jc == 2);

    /* sprmTDyaRowHeight must write apap->ptap.dyaRowHeight, NOT asep->dyaLinePitch */
    wvInitPAP (&pap);
    memset (&sep, 0, sizeof (sep));
    sep.dyaLinePitch = 999;
    {
	U8 op[2] = { 0xe8, 0x03 }; /* 1000 */
	pos = 0;
	wvApplySprmFromBucket (WORD8, sprmTDyaRowHeight, &pap, NULL, &sep,
			       &stsh, op, &pos, NULL);
	assert (pos == 2);
	assert (pap.ptap.dyaRowHeight == 1000);
	assert (sep.dyaLinePitch == 999);
    }

    /* sprmSDmBinOther & sprmSVjc & sprmSOlstAnm */
    memset (&sep, 0, sizeof (sep));
    sep.dmBinFirst = 11;
    sep.fLBetween = 0;
    n = 0;
    put_u16 (grpprl, &n, sprmSDmBinOther);
    put_u16 (grpprl, &n, 22);
    put_u16 (grpprl, &n, sprmSVjc);
    put_u8 (grpprl, &n, 3);
    /* Short sprmSOlstAnm (len=4) must still advance 1 + 4 bytes */
    put_u16 (grpprl, &n, sprmSOlstAnm);
    put_u8 (grpprl, &n, 4);
    put_u8 (grpprl, &n, 0);
    put_u8 (grpprl, &n, 0);
    put_u8 (grpprl, &n, 0);
    put_u8 (grpprl, &n, 0);
    /* Sentinel: sprmSBkc = 4 */
    put_u16 (grpprl, &n, sprmSBkc);
    put_u8 (grpprl, &n, 4);

    memset (&sepx, 0, sizeof (sepx));
    sepx.cb = (U16) n;
    sepx.grpprl = grpprl;
    wvAddSEPXFromBucket (&sep, &sepx, &stsh);
    assert (sep.dmBinFirst == 11);
    assert (sep.dmBinOther == 22);
    assert (sep.fLBetween == 0);
    assert (sep.vjc == 3);
    assert (sep.bkc == 4);
}

static void
test_pchgtabs_tbd_and_extended_len (void)
{
    U8 grpprl[512];
    size_t n = 0;
    UPXF upxf;
    PAP pap;
    STSH stsh;
    int i;

    memset (&stsh, 0, sizeof (stsh));

    /* sprmPChgTabsPapx with 3 distinct TBDs (jc=1/tlc=1, jc=2/tlc=2, jc=3/tlc=3) */
    wvInitPAP (&pap);
    n = 0;
    put_u16 (grpprl, &n, sprmPChgTabsPapx);
    put_u8 (grpprl, &n, 11); /* cch = 1 + 0 + 1 + 3*3 = 11 */
    put_u8 (grpprl, &n, 0);  /* itbdDelMax */
    put_u8 (grpprl, &n, 3);  /* itbdAddMax */
    put_u16 (grpprl, &n, 720);
    put_u16 (grpprl, &n, 1440);
    put_u16 (grpprl, &n, 2160);
    put_u8 (grpprl, &n, (U8) (1 | (1 << 3))); /* jc=1, tlc=1 */
    put_u8 (grpprl, &n, (U8) (2 | (2 << 3))); /* jc=2, tlc=2 */
    put_u8 (grpprl, &n, (U8) (3 | (3 << 3))); /* jc=3, tlc=3 */
    put_u16 (grpprl, &n, sprmPJc);
    put_u8 (grpprl, &n, 1);

    memset (&upxf, 0, sizeof (upxf));
    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
    assert (pap.itbdMac == 3);
    assert (pap.rgdxaTab[0] == 720 && pap.rgtbd[0].jc == 1 && pap.rgtbd[0].tlc == 1);
    assert (pap.rgdxaTab[1] == 1440 && pap.rgtbd[1].jc == 2 && pap.rgtbd[1].tlc == 2);
    assert (pap.rgdxaTab[2] == 2160 && pap.rgtbd[2].jc == 3 && pap.rgtbd[2].tlc == 3);
    assert (pap.jc == 1);

    /* sprmPChgTabs with cch == 255 (extended >255 byte payload) and >itbdMax tabs */
    wvInitPAP (&pap);
    pap.itbdMac = 20;
    for (i = 0; i < 20; i++)
      {
	  pap.rgdxaTab[i] = (S16) ((i + 1) * 10);
	  pap.rgtbd[i].jc = 0;
	  pap.rgtbd[i].tlc = 0;
      }

    n = 0;
    put_u16 (grpprl, &n, sprmPChgTabs);
    put_u8 (grpprl, &n, 255); /* extended length sentinel */
    put_u8 (grpprl, &n, 50);  /* itbdDelMax = 50 -> 200 bytes */
    for (i = 0; i < 50; i++)
	put_u16 (grpprl, &n, (U16) (10000 + i * 10));
    for (i = 0; i < 50; i++)
	put_u16 (grpprl, &n, 0);
    put_u8 (grpprl, &n, 50);  /* itbdAddMax = 50 -> 150 bytes (total payload 352) */
    for (i = 0; i < 50; i++)
	put_u16 (grpprl, &n, (U16) (500 + i * 10));
    for (i = 0; i < 50; i++)
	put_u8 (grpprl, &n, (U8) ((i % 4) | (((i + 1) % 4) << 3)));
    /* Sentinel after the 353-byte sprmPChgTabs operand */
    put_u16 (grpprl, &n, sprmPJc);
    put_u8 (grpprl, &n, 3);

    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
    assert (pap.itbdMac == itbdMax); /* clamped at 64, not 70 */
    assert (pap.rgdxaTab[20] == 500 && pap.rgtbd[20].jc == 0 && pap.rgtbd[20].tlc == 1);
    assert (pap.rgdxaTab[21] == 510 && pap.rgtbd[21].jc == 1 && pap.rgtbd[21].tlc == 2);
    assert (pap.rgdxaTab[22] == 520 && pap.rgtbd[22].jc == 2 && pap.rgtbd[22].tlc == 3);
    assert (pap.jc == 3);

    /* Crafted sprmPChgTabsPapx with cch=2 claiming itbdDelMax=50: must not OOB */
    wvInitPAP (&pap);
    n = 0;
    put_u16 (grpprl, &n, sprmPChgTabsPapx);
    put_u8 (grpprl, &n, 2);
    put_u8 (grpprl, &n, 50);
    put_u8 (grpprl, &n, 0);
    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
}

static void
test_table_sprms_bounds (void)
{
    U8 grpprl[512];
    size_t n = 0;
    UPXF upxf;
    PAP pap;
    STSH stsh;
    U16 pos = 0;
    int i;

    memset (&stsh, 0, sizeof (stsh));

    /* 1. sprmTDefTable with len == 0 must NOT infinite-loop in wvEatSprm or wvApply */
    {
	U8 buf[2] = { 0, 0 };
	pos = 0;
	wvEatSprm (sprmTDefTable, buf, &pos);
	assert (pos == 2);

	wvInitPAP (&pap);
	pos = 0;
	wvApplysprmTDefTable (&pap.ptap, buf, &pos);
	assert (pos == 2);
	assert (pap.ptap.itcMac == 0);
    }

    /* 2. sprmTDefTable with itcMac = 80 > itcMax (64): must clamp and not overflow */
    wvInitPAP (&pap);
    n = 0;
    put_u16 (grpprl, &n, sprmTDefTable);
    /* payload = 1 (itcMac) + 81 * 2 (rgdxaCenter) = 163 -> cb = payload + 1 = 164 */
    put_u16 (grpprl, &n, 164);
    put_u8 (grpprl, &n, 80);
    for (i = 0; i < 81; i++)
	put_u16 (grpprl, &n, (U16) (i * 100));
    /* Sentinel: sprmPJc = 2 */
    put_u16 (grpprl, &n, sprmPJc);
    put_u8 (grpprl, &n, 2);

    memset (&upxf, 0, sizeof (upxf));
    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
    assert (pap.ptap.itcMac == itcMax);
    assert (pap.ptap.rgdxaCenter[0] == 0);
    assert (pap.ptap.rgdxaCenter[itcMax] == itcMax * 100);
    assert (pap.jc == 2);

    /* 3. sprmTDefTableShd with odd len=5 followed by sentinel + oversized len=200 */
    wvInitPAP (&pap);
    n = 0;
    put_u16 (grpprl, &n, sprmTDefTableShd);
    put_u8 (grpprl, &n, 5);
    put_u16 (grpprl, &n, 0x0001);
    put_u16 (grpprl, &n, 0x0002);
    put_u8 (grpprl, &n, 0xff); /* trailing odd byte */
    put_u16 (grpprl, &n, sprmPJc);
    put_u8 (grpprl, &n, 1);
    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
    assert (pap.jc == 1);

    wvInitPAP (&pap);
    n = 0;
    put_u16 (grpprl, &n, sprmTDefTableShd);
    put_u8 (grpprl, &n, 200); /* 100 cells > itcMax */
    for (i = 0; i < 200; i++)
	put_u8 (grpprl, &n, 0x11);
    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);

    /* 4. sprmTDxaCol valid shift & out-of-range table SPRMs must not overflow */
    wvInitPAP (&pap);
    pap.ptap.itcMac = 3;
    pap.ptap.rgdxaCenter[0] = 0;
    pap.ptap.rgdxaCenter[1] = 1000;
    pap.ptap.rgdxaCenter[2] = 2000;
    pap.ptap.rgdxaCenter[3] = 3000;
    n = 0;
    /* Change col 0 width from 1000 to 1500 -> col 1 & 2 right edges shift by +500 */
    put_u16 (grpprl, &n, sprmTDxaCol);
    put_u8 (grpprl, &n, 0);
    put_u8 (grpprl, &n, 1);
    put_u16 (grpprl, &n, 1500);
    /* Out-of-bounds merge/split/insert/delete/shd/brc must not crash */
    put_u16 (grpprl, &n, sprmTMerge);
    put_u8 (grpprl, &n, 100);
    put_u8 (grpprl, &n, 200);
    put_u16 (grpprl, &n, sprmTSplit);
    put_u8 (grpprl, &n, 100);
    put_u8 (grpprl, &n, 200);
    put_u16 (grpprl, &n, sprmTSetShd);
    put_u8 (grpprl, &n, 100);
    put_u8 (grpprl, &n, 200);
    put_u16 (grpprl, &n, 0x0001);
    put_u16 (grpprl, &n, sprmTInsert);
    put_u8 (grpprl, &n, 100);
    put_u8 (grpprl, &n, 10);
    put_u16 (grpprl, &n, 500);
    put_u16 (grpprl, &n, sprmTDelete);
    put_u8 (grpprl, &n, 100);
    put_u8 (grpprl, &n, 200);
    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
    assert (pap.ptap.rgdxaCenter[1] == 1500);
    assert (pap.ptap.rgdxaCenter[2] == 2500);
    assert (pap.ptap.rgdxaCenter[3] == 3500);
}

static void
test_truncated_grpprls_and_clx (void)
{
    STSH stsh;
    PAP pap;
    CHP chp;
    SEP sep;
    UPXF upxf;
    CHPX chpx;
    SEPX sepx;
    CLX clx;
    PCD pcd;

    memset (&stsh, 0, sizeof (stsh));

    /* Exact heap-allocated truncated buffers so ASan catches any 1-byte OOB read */
    {
	U8 *trunc3 = (U8 *) malloc (3);
	assert (trunc3 != NULL);
	/* sprmCHps (2-byte operand) with only 1 byte available */
	trunc3[0] = (U8) (sprmCHps & 0xff);
	trunc3[1] = (U8) (sprmCHps >> 8);
	trunc3[2] = 0x20;

	wvInitCHP (&chp);
	memset (&chpx, 0, sizeof (chpx));
	chpx.cbGrpprl = 3;
	chpx.grpprl = trunc3;
	wvApplyCHPXFromBucket (&chp, &chpx, &stsh);

	wvInitPAP (&pap);
	memset (&upxf, 0, sizeof (upxf));
	upxf.cbUPX = 2 + 3;
	upxf.upx.papx.grpprl = trunc3;
	wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);

	memset (&sep, 0, sizeof (sep));
	memset (&sepx, 0, sizeof (sepx));
	sepx.cb = 3;
	sepx.grpprl = trunc3;
	wvAddSEPXFromBucket (&sep, &sepx, &stsh);

	free (trunc3);
    }

    /* CLX out-of-bounds igrpprl must be ignored cleanly */
    memset (&clx, 0, sizeof (clx));
    memset (&pcd, 0, sizeof (pcd));
    pcd.prm.fComplex = 1;
    pcd.prm.para.var2.igrpprl = 99;
    clx.pcd = &pcd;
    clx.nopcd = 1;
    clx.grpprl_count = 0;

    memset (&sep, 0, sizeof (sep));
    wvInitCHP (&chp);
    assert (wvGetComplexSEP (WORD8, &sep, 0, &stsh, &clx) == 0);
    assert (wvAssembleComplexCHP (WORD8, &chp, 0, &stsh, &clx) == 0);
}

static void
test_word2000_color_and_nesting_sprms (void)
{
    U8 grpprl[128];
    size_t n = 0;
    UPXF upxf;
    PAP pap;
    CHP chp;
    STSH stsh;
    CHPX chpx;

    memset (&stsh, 0, sizeof (stsh));

    wvInitPAP (&pap);
    n = 0;
    put_u16 (grpprl, &n, sprmPItap);
    put_u16 (grpprl, &n, 2);
    put_u16 (grpprl, &n, 0);
    put_u16 (grpprl, &n, sprmPFInnerTableCell);
    put_u8 (grpprl, &n, 1);
    put_u16 (grpprl, &n, sprmPFInnerTtp);
    put_u8 (grpprl, &n, 1);
    put_u16 (grpprl, &n, sprmPShdEx);
    put_u8 (grpprl, &n, 10);
    /* cvFore = RGB(0x11,0x22,0x33), fAuto=0; cvBack auto; ipat=0 */
    put_u8 (grpprl, &n, 0x11);
    put_u8 (grpprl, &n, 0x22);
    put_u8 (grpprl, &n, 0x33);
    put_u8 (grpprl, &n, 0x00);
    put_u8 (grpprl, &n, 0x00);
    put_u8 (grpprl, &n, 0x00);
    put_u8 (grpprl, &n, 0x00);
    put_u8 (grpprl, &n, 0xFF);
    put_u16 (grpprl, &n, 0);
    memset (&upxf, 0, sizeof (upxf));
    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.istd = 0;
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
    assert (pap.itap == 2);
    assert (pap.fInTable == 1);
    assert (pap.fInnerTableCell == 1);
    assert (pap.fInnerTtp == 1);
    assert (wvParaIsRowMark (&pap) == 1);
    assert (wvParaTableDepth (&pap) == 2);
    assert (pap.shd.fHasCv == 1);
    assert ((pap.shd.cvFore & 0x00FFFFFF) == 0x00332211);
    assert (wvCvIsAuto (pap.shd.cvBack));

    wvInitCHP (&chp);
    n = 0;
    put_u16 (grpprl, &n, sprmCCv);
    put_u8 (grpprl, &n, 0xAA);
    put_u8 (grpprl, &n, 0xBB);
    put_u8 (grpprl, &n, 0xCC);
    put_u8 (grpprl, &n, 0x00);
    put_u16 (grpprl, &n, sprmCCvUl);
    put_u8 (grpprl, &n, 0x01);
    put_u8 (grpprl, &n, 0x02);
    put_u8 (grpprl, &n, 0x03);
    put_u8 (grpprl, &n, 0x00);
    memset (&chpx, 0, sizeof (chpx));
    chpx.cbGrpprl = (U8) n;
    chpx.grpprl = grpprl;
    chpx.istd = istdNormalChar;
    wvApplyCHPXFromBucket (&chp, &chpx, &stsh);
    assert (chp.fHasCv == 1);
    assert ((chp.cv & 0x00FFFFFF) == 0x00CCBBAA);
    assert ((chp.cvUl & 0x00FFFFFF) == 0x00030201);
}

static void
test_word2000_aliases_and_section_sprms (void)
{
    U8 grpprl[128];
    size_t n = 0;
    UPXF upxf;
    PAP pap;
    SEP sep;
    SEPX sepx;
    STSH stsh;
    CHP chp;
    CHPX chpx;

    memset (&stsh, 0, sizeof (stsh));

    /* Word 2000 paragraph aliases take effect when they follow Word 97 opcodes. */
    wvInitPAP (&pap);
    n = 0;
    put_u16 (grpprl, &n, sprmPJc);
    put_u8 (grpprl, &n, 0);
    put_u16 (grpprl, &n, sprmPJc2000);
    put_u8 (grpprl, &n, 1);
    put_u16 (grpprl, &n, sprmPDxaLeft2000);
    put_u16 (grpprl, &n, 720);
    put_u16 (grpprl, &n, sprmPFDyaBeforeAuto);
    put_u8 (grpprl, &n, 1);
    memset (&upxf, 0, sizeof (upxf));
    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.istd = 0;
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
    assert (pap.jc == 1);
    assert (pap.dxaLeft == 720);
    assert (pap.fDyaBeforeAuto == 1);
    assert (pap.dyaBefore == 280);

    /* sprmPTableProps / HugePapx stop remaining Prls in the containing array. */
    wvInitPAP (&pap);
    n = 0;
    put_u16 (grpprl, &n, sprmPHugePapx2);
    put_u16 (grpprl, &n, 0);
    put_u16 (grpprl, &n, 0);
    put_u16 (grpprl, &n, sprmPJc);
    put_u8 (grpprl, &n, 2);
    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
    assert (pap.jc != 2);

    /* Character scale, picture bullet index, and rsid. */
    wvInitCHP (&chp);
    n = 0;
    put_u16 (grpprl, &n, sprmCCharScale);
    put_u16 (grpprl, &n, 80);
    put_u16 (grpprl, &n, sprmCPbiIBullet);
    put_u8 (grpprl, &n, 3);
    put_u8 (grpprl, &n, 0);
    put_u8 (grpprl, &n, 0);
    put_u8 (grpprl, &n, 0);
    put_u16 (grpprl, &n, sprmCRsidProp);
    put_u8 (grpprl, &n, 0x11);
    put_u8 (grpprl, &n, 0x22);
    put_u8 (grpprl, &n, 0x33);
    put_u8 (grpprl, &n, 0x44);
    memset (&chpx, 0, sizeof (chpx));
    chpx.cbGrpprl = (U8) n;
    chpx.grpprl = grpprl;
    chpx.istd = istdNormalChar;
    wvApplyCHPXFromBucket (&chp, &chpx, &stsh);
    assert (chp.wCharScale == 80);
    assert (chp.pbiIBullet == 3);
    assert (chp.rsidProp == 0x44332211);

    /* Word 2000 page start and page border. */
    wvInitSEP (&sep);
    n = 0;
    put_u16 (grpprl, &n, sprmSPgnStart2000);
    put_u8 (grpprl, &n, 12);
    put_u8 (grpprl, &n, 0);
    put_u8 (grpprl, &n, 0);
    put_u8 (grpprl, &n, 0);
    put_u16 (grpprl, &n, sprmSBrcTop2000);
    put_u8 (grpprl, &n, 8);
    put_u8 (grpprl, &n, 0x00);
    put_u8 (grpprl, &n, 0x00);
    put_u8 (grpprl, &n, 0x00);
    put_u8 (grpprl, &n, 0x00);
    put_u8 (grpprl, &n, 8);
    put_u8 (grpprl, &n, 1);
    put_u8 (grpprl, &n, 0);
    put_u8 (grpprl, &n, 0);
    memset (&sepx, 0, sizeof (sepx));
    sepx.cb = (U16) n;
    sepx.grpprl = grpprl;
    wvAddSEPXFromBucket (&sep, &sepx, &stsh);
    assert (sep.pgnStart97 == 12);
    assert (sep.brcTop.brcType == 1);
    assert (sep.brcTop.dptLineWidth == 8);

    /* Word 2000 table width and cantSplit. */
    wvInitPAP (&pap);
    n = 0;
    put_u16 (grpprl, &n, sprmTFCantSplit2000);
    put_u8 (grpprl, &n, 1);
    put_u16 (grpprl, &n, sprmTTableWidth);
    put_u8 (grpprl, &n, 3);
    put_u16 (grpprl, &n, 5000);
    upxf.cbUPX = (U16) (2 + n);
    upxf.upx.papx.grpprl = grpprl;
    wvAddPAPXFromBucket (&pap, &upxf, &stsh, NULL);
    assert (pap.ptap.fCantSplit == 1);
    assert (pap.ptap.ftsTableWidth == 3);
    assert (pap.ptap.wTableWidth == 5000);
}

static void
test_merge_chpx_bounds (void)
{
    CHPX dest;
    UPXF src;
    U8 dest_grp[3];
    U8 *src_grp;
    size_t n;
    int i;

    /* dest: sprmCFBold, allocated on the heap because merge replaces it */
    wvInitCHPX (&dest);
    dest_grp[0] = (U8) (sprmCFBold & 0xff);
    dest_grp[1] = (U8) ((sprmCFBold >> 8) & 0xff);
    dest_grp[2] = 1;
    dest.grpprl = (U8 *) wvMalloc (sizeof (dest_grp));
    memcpy (dest.grpprl, dest_grp, sizeof (dest_grp));
    dest.cbGrpprl = (U8) sizeof (dest_grp);

    /*
     * sprmTDefTable with a 300-byte payload: wvEatSprm used to return a
     * wrapped U8 length, so the merged buffer was too small for the copy.
     * A single PRL longer than 255 bytes cannot fit in CHPX.cbGrpprl.
     */
    src_grp = (U8 *) malloc (304);
    assert (src_grp != NULL);
    n = 0;
    put_u16 (src_grp, &n, sprmTDefTable);
    put_u16 (src_grp, &n, 301);
    for (i = 0; i < 300; i++)
	put_u8 (src_grp, &n, (U8) i);
    memset (&src, 0, sizeof (src));
    src.cbUPX = (U16) n;
    src.upx.chpx.grpprl = src_grp;

    wvMergeCHPXFromBucket (&dest, &src);
    assert (dest.cbGrpprl <= 255);
    if (dest.grpprl != NULL)
      {
	  /* The oversized table sprm is dropped; the original bold sprm stays. */
	  assert (dest.cbGrpprl == 3);
	  assert (dest.grpprl[0] == dest_grp[0]);
	  assert (dest.grpprl[1] == dest_grp[1]);
	  assert (dest.grpprl[2] == 1);
      }
    wvFree (dest.grpprl);
    free (src_grp);

    /* Truncated trailing sprm must stop the walk without reading past cbUPX. */
    wvInitCHPX (&dest);
    src_grp = (U8 *) malloc (3);
    assert (src_grp != NULL);
    src_grp[0] = (U8) (sprmCFItalic & 0xff);
    src_grp[1] = (U8) ((sprmCFItalic >> 8) & 0xff);
    src_grp[2] = 1;
    memset (&src, 0, sizeof (src));
    src.cbUPX = 2;		/* missing operand byte */
    src.upx.chpx.grpprl = src_grp;
    wvMergeCHPXFromBucket (&dest, &src);
    assert (dest.cbGrpprl == 0);
    assert (dest.grpprl == NULL);
    free (src_grp);

    /* Valid short merge still keeps both unique character sprms. */
    wvInitCHPX (&dest);
    dest.grpprl = (U8 *) wvMalloc (sizeof (dest_grp));
    memcpy (dest.grpprl, dest_grp, sizeof (dest_grp));
    dest.cbGrpprl = (U8) sizeof (dest_grp);
    src_grp = (U8 *) malloc (3);
    assert (src_grp != NULL);
    src_grp[0] = (U8) (sprmCFItalic & 0xff);
    src_grp[1] = (U8) ((sprmCFItalic >> 8) & 0xff);
    src_grp[2] = 1;
    memset (&src, 0, sizeof (src));
    src.cbUPX = 3;
    src.upx.chpx.grpprl = src_grp;
    wvMergeCHPXFromBucket (&dest, &src);
    assert (dest.cbGrpprl == 6);
    assert (dest.grpprl != NULL);
    wvFree (dest.grpprl);
    free (src_grp);
}

int
main (void)
{
    test_chp_sprms_no_desync ();
    test_pap_sep_tap_field_fixes ();
    test_pchgtabs_tbd_and_extended_len ();
    test_table_sprms_bounds ();
    test_truncated_grpprls_and_clx ();
    test_word2000_color_and_nesting_sprms ();
    test_word2000_aliases_and_section_sprms ();
    test_merge_chpx_bounds ();
    printf ("All wv SPRM tests passed.\n");
    return 0;
}
