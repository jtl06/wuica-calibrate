/* SPDX-License-Identifier: MIT */ // FiniteStateEntropy (BSD-2-Clause): only the loops whose code differs from zstd's copies (zstd is in the pilot set).
// Kernels: the 16-bit-symbol FSE coder of fseU16.c (FSE_countU16 histogram, FSE_compressU16_usingCTable encoder,
// FSE_decompressU16_usingDTable decoder; no zstd counterpart), Huff0's HUF_compress1X_usingCTable (this repository's older
// BIT_CStream encoder, not zstd's HUF_CStream one) and HUF_decompress1X2_usingDTable (HUF_decodeStreamX2 with 4 symbols per
// reload, zstd's has 5; the loops are in the static *_internal functions). huf_compress.c / huf_decompress.c are compiled
// with the driver (included here); DYNAMIC_BMI2=0, so there is no BMI2 dispatch. Tables are built once in prep from the n2
// sample (Huff0 max code length 11, FSE-U16 tableLog 10).
// Data: skewed 8-bit symbols (sum of three uniform fields, 0..37) and 16-bit symbols (0..189).
// Dropped as duplicates of zstd's code: FSE_compress_usingCTable and FSE_decompress_usingDTable (same loops), HIST_count_simple
// and HIST_countFast (same loops; zstd's HIST_count_wksp is a pilot kernel), HUF_decompress1X1/4X1 (same decodeStreamX1 /
// 4-stream loops), HUF_compress4X (the same 1X loop four times).
#include "harness.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "huf_compress.c"
#include "huf_decompress.c"
// fseU16.c: FSE_count_generic etc. renamed to *U16; these are not declared in fseU16.h
size_t FSE_countU16(unsigned *count, unsigned *maxSymbolValuePtr, const U16 *src, size_t srcSize);
size_t FSE_compressU16_usingCTable(void *dst, size_t maxDstSize, const U16 *src, size_t srcSize, const FSE_CTable *ct);
size_t FSE_decompressU16_usingDTable(U16 *dst, size_t maxDstSize, const void *cSrc, size_t cSrcSize, const FSE_DTable *dt);
size_t FSE_buildCTableU16(FSE_CTable *ct, const short *normalizedCounter, unsigned maxSymbolValue, unsigned tableLog);
size_t FSE_buildDTableU16(FSE_DTable *dt, const short *normalizedCounter, unsigned maxSymbolValue, unsigned tableLog);

// called through volatile pointers so that both compilers keep them out of line under their own names
static size_t (*volatile HC1)(void *, size_t, const void *, size_t, const HUF_CElt *) = HUF_compress1X_usingCTable;
static size_t (*volatile HD12)(void *, size_t, const void *, size_t, const HUF_DTable *) = HUF_decompress1X2_usingDTable;
static size_t k_huf_c1x(void *dst, size_t cap, const void *src, size_t n, const HUF_CElt *ct) { return HC1(dst, cap, src, n, ct); }
static size_t k_huf_d1x2(void *dst, size_t n, const void *src, size_t cn, const HUF_DTable *dt) { return HD12(dst, n, src, cn, dt); }

#define N1 2048
#define NS 5  // measured sizes per kernel (see SZ)
#define TL 11  // Huff0 max code length (X2 DTable: 8 KiB)
#define TL16 10  // FSE-U16 table log (DTable: 8 KiB)
static U32 HCT[HUF_CTABLE_SIZE_U32(255)];
static HUF_DTable HDT[HUF_DTABLE_SIZE(TL)];
static FSE_CTable FCT[FSE_CTABLE_SIZE_U32(TL16, 255)];
static U32 FDT[2 * (1 + (1 << TL16))];
static unsigned char HS[NS][6000], FS[NS][9000];  // Huff0 1X and FSE-U16 streams for n = 0.5, 0.75, 1, 1.5, 2 x n1
static size_t HL[NS], FLN[NS];
static U16 *SYM16;  // 16-bit symbols (in AUX)
static unsigned CNT[256];
// one precompressed stream per measured size: n = 0.5, 0.75, 1, 1.5, 2 x n1 (the default RL_PAIRS); any other n aborts
static const long SZ[NS] = {N1 / 2, 3 * N1 / 4, N1, 3 * N1 / 2, 2 * N1};
static int slot(long n) {
  for (int s = 0; s < NS; s++)
    if (SZ[s] == n) return s;
  fprintf(stderr, "no precompressed stream for n = %ld\n", n);
  abort();
}
static void prep(long n) {
  (void)n;
  SYM16 = (U16 *)(void *)AUX;
  uint64_t x = 88172645463325252ull;
  for (int i = 0; i < 2 * N1; i++) {
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    unsigned v = (unsigned)x;
    IN[i] = (unsigned char)((v & 15) + ((v >> 4) & 15) + ((v >> 8) & 7));
    SYM16[i] = (U16)(((v >> 11) & 63) + ((v >> 17) & 63) + ((v >> 23) & 63));
  }
  // Huff0: CTable from the byte histogram, DTable (X2) from the written CTable
  unsigned mx = 255;
  memset(CNT, 0, sizeof CNT);
  for (int i = 0; i < 2 * N1; i++) CNT[IN[i]]++;
  while (!CNT[mx]) mx--;
  HUF_CElt *ct = (HUF_CElt *)(void *)HCT;
  size_t bits = HUF_buildCTable(ct, CNT, mx, TL);
  unsigned char hdr[300];
  size_t hl = HUF_writeCTable(hdr, sizeof hdr, ct, mx, (unsigned)bits);
  HDT[0] = (U32)TL * 0x01000001;
  HUF_readDTableX2(HDT, hdr, hl);
  // FSE-U16: normalized counts from the 16-bit histogram
  static unsigned c16[255 + 1];
  short norm[255 + 1];
  unsigned m16 = 255;
  FSE_countU16(c16, &m16, SYM16, 2 * N1);
  FSE_normalizeCount(norm, TL16, c16, 2 * N1, m16);
  FSE_buildCTableU16(FCT, norm, m16, TL16);
  FSE_buildDTableU16((FSE_DTable *)FDT, norm, m16, TL16);
  for (int s = 0; s < NS; s++) {
    size_t m = (size_t)SZ[s];
    HL[s] = HUF_compress1X_usingCTable(HS[s], sizeof HS[s], IN, m, ct);
    FLN[s] = FSE_compressU16_usingCTable(FS[s], sizeof FS[s], SYM16, m, FCT);
  }
}
static void rc16(long n) { unsigned m = 255; SINK += FSE_countU16(CNT, &m, SYM16, n); }
static void re16(long n) { SINK += FSE_compressU16_usingCTable(OUT, 16384, SYM16, n, FCT); }
static void rd16(long n) { int s = slot(n); SINK += FSE_decompressU16_usingDTable((U16 *)(void *)OUT, n, FS[s], FLN[s], (const FSE_DTable *)FDT); }
static void rhc(long n) { SINK += k_huf_c1x(OUT, 16384, IN, n, (const HUF_CElt *)(void *)HCT); }
static void rhd(long n) { int s = slot(n); SINK += k_huf_d1x2(OUT, n, HS[s], HL[s], HDT); }
const kernel KERNELS[] = {
  K("count_u16", "FSE_countU16", 2, 0, N1, 2 * N1, prep, rc16),
  K("compress_u16", "FSE_compressU16_usingCTable", 2, 0, N1, 2 * N1, prep, re16),
  K("decompress_u16", "FSE_decompressU16_usingDTable", 0, 2, N1, 2 * N1, prep, rd16),
  K("huf_compress_1x", "HUF_compress1X_usingCTable_internal", 1, 0, N1, 2 * N1, prep, rhc),
  K("huf_decompress_1x2", "HUF_decompress1X2_usingDTable_internal", 0, 1, N1, 2 * N1, prep, rhd),
};
NK(KERNELS);
