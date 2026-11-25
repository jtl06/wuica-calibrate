# Hot loops dropped while writing drivers (scaled set, phase 1)

Loops that were examined and not given a kernel, because the hot loop has taken branches inside its body, calls, a nested
fixed-count loop, or a trip count that does not grow with the input. Measured = seen in a disassembly or in `perf stat` taken-branch
counts; source = judged from the source only. The pipeline's own drops (sample share, stride, mispredicts) are counted separately
by `rl.py analyze`. The pilot's drops are in `docs/plans/real-loop-benchmark.md`.

## Whole libraries dropped

| Library | Domain | Reason |
|---|---|---|
| bzip2 | compression | no standalone CRC function; `copy_input_until_stop` has several taken branches on its hot path (gcc, clang) |
| lzfse | compression | all loops inside branchy encode/decode state machines with large state |
| zfp | compression | loops fixed at the block size (4^d values) or data-dependent bit-plane coding |
| fmt | formatting | UTF conversions 2–5 taken branches per code unit (measured); width padding ends in memcpy; `{:?}` calls per code point; fills are memset or nested; number formatting has no loop that grows with n |
| utf8proc | transcoding | normalisation single-path only in gcc-O2 (2–3 taken branches per code point elsewhere, measured); decompose/map/iterate call per character |
| ryu | formatting | `d2fixed`/`d2exp` block loop has an inner loop (`append_nine_digits`); `d2s`/`f2s` fixed trip count |
| tweetnacl | crypto | fixed-count round/limb loops inside every loop (from knowledge of the code; not checked) |
| jerasure | error correction | no loops of its own: region work is gf-complete via function pointers plus memcpy |
| liberasurecode | error correction | `region_multiply` calls `rs_galois_mult` per element; dot products call memset and per-row helpers |
| libcorrect | error correction | RS blocks at most 255 bytes; encode has a fixed-trip inner loop |
| leopard | error correction | FF8 kernels static and gated on a runtime backend dispatcher |
| BLIS | numerics | reference kernels need configure-generated config, framework headers and a context object (source) |
| Eytzinger / branchless lower_bound | searching | log2(n) steps; a loop over queries nests it (not attempted) |

## Loops dropped inside kept libraries

**Compression and checksums.** zlib-ng `compare256` (capped at 256 bytes per call); miniz tdefl/tinfl (state far above the L1
budget); blosc2 `unshuffle4_generic` (runtime trip count of 4 inside); streamvbyte `validate_stream` (gcc-O2 keeps a 4-trip inner
loop); spng SSE2 sub3/avg4 (duplicates of libpng's).

**Strings and memory.** FreeBSD `strchr` (wrapper calling `__strchrnul`); bionic/OpenBSD `stpncpy` (inner NUL-pad loop), `strcat`,
`strncat` (two loops), `strcspn`, `strpbrk` (nested loop over the set); cosmopolitan `memcasecmp` (nested loop with break), its
`memset`/`memmove` above the cache threshold (`rep stosb` / non-temporal branch, compiled out here); FreeBSD `memchr`/`strchrnul`
(identical to musl's), OpenBSD `memcmp`/`strcmp`/`bcopy` (identical to FreeBSD's), OpenBSD `memcpy` (aborts via syslog on overlap).

**Error correction.** jerasure `jerasure_matrix_dotprod`, `jerasure_bitmatrix_dotprod`, `jerasure_do_scheduled_operations`,
`reed_sol_r6_encode`, `galois_region_xor` (calls per device or packet); gf-complete `gf_w8_bytwo_b_sse_multiply_region` for a
general value (inner loop over the bits of the value), `gf_w32_split_8_32_lazy_multiply_region` (data-dependent inner loop),
`gf_w16_log_multiply_region`, `gf_w8_table_multiply_region` (tables above 24 KiB); reedsolomon-c `code_some_shards` (calls per
shard), `invert_mat`; wirehair `gf256_muladd_multi_mem`, `gf256_add_multi_mem` (runtime-gated AVX-512/GFNI, inner loop over
destinations).

**Parsing and transcoding.** rapidjson parse with encoding validation (calls `UTF8::Validate` per character, gcc-O2),
UTF-8→UTF-16 transcoding (calls `UTF8::Decode`, clang-O3), writer validation, writer to an ASCII target (decode and branch chain per
character), long integer parts (error after about 308 digits); fast_float doubles with more than 19 digits (two passes); yyjson copy
path after an escape (O(n) restore or memcpy), `write_str` for non-ASCII (switch per character); fastvalidate-utf-8 AVX-512 (needs
VBMI); curl `Curl_urldecode` (2 taken branches per `%XX`), `curlx_base64_decode` (starts with strlen), `curl_easy_escape` on
unreserved input (count then memcpy); simdjson `val_2byte`/minify kept but have extra jumps in the loop (left to the pipeline's
sample-share filter); curl `easy_escape_utf8` nested with 3 taken branches per byte in every clang build; fastvalidate-utf-8
`utf8_sse41`/`utf8_avx2` with a call in the loop at gcc-O2-v3; `utf8_avx2_asciipath` with 2 taken branches per iteration at
gcc-O3-v3.

**Hashing.** highwayhash portable C and C++ Portable (packet loop calls a non-inlined `Update()`); farmhash cc (CityHash v1.1,
duplicate), xo/nt (run the uo/te loops at these lengths); CityHashCrc256 (same loop as 128).

**Cryptography.** XKCP 2-way SSSE3 (permutation called out of line); BearSSL AES (key-size branches in x86ni, out-of-line calls in
ct64), ChaCha20 and hashes (round loops); libsodium ChaCha20/Salsa20 (10-iteration round loops), SHA-256/512 (round loop), software
AEGIS (AES round out of line), AES-GCM (inner loops); mbedTLS SHA-1/MD5/RIPEMD-160/SHA-2 (glibc `explicit_bzero` per block; SHA-2
8-round loops), AES/ChaCha20/ARIA/Camellia (round loops); libtomcrypt SHA-256/512, SHA-1, ChaCha (schedule or round loops), Tiger
(passes out of line); hash-library SHA-1 (loops survive at -O3), SHA-3/Keccak (round loops).

**Numerics and DSP.** OpenBLAS `sgemv_n` (memset per call), AVX-512 skylakex kernels (only under `__AVX512CD__`); speexdsp
`spectral_mul_accum` (zeroing loop becomes memset); pffft double build (static name clash with the float build).

**Image and video.** libjpeg-turbo IDCT/FDCT (trip count fixed at 8×8); pixman `c_over_ca` (call in the loop at gcc-O2); openjpeg
5/3 transforms (end in memcpy or a second copy loop).

**Sorting, searching, bits, structures.** x86-simd-sort `array_has_nan` (forward branch taken every iteration, clang -O3),
`sort_n` networks (call stays in the loop; straight-line network), `xss_qsort` (recursive call kept by clang), `move_nans_*`
(data-dependent); pdqsort `partition_right_branchless` offset fill (fixed 8-trip loop inside the block loop), `insertion_sort` on
sorted input (forward branch every element, clang), `swap_offsets` (data-dependent); ska_sort counting/scatter (two O(n) loops in one
function), swap loop (data-dependent), multi-byte keys (one pass per byte); BitMagic fixed-block functions (trip count fixed at
8 KiB); GLM `packUnorm4x8` loop (calls `roundf` at baseline, gcc-O2); xsimd `sin` (range-reduction branches with a call path),
`tanh` (two approximations per batch), `cbrt` (inner loop at gcc-O2); Highway `Crc64Xz` (carry-less multiply emulated with an
inner loop at SSE2); Abseil `absl/crc` (runtime dispatch), `city.cc` (copy of cityhash); CRoaring `bitset_container_*` ops (fixed
8 KiB container).

## Round 2

**Image and video (libaom, SVT-AV1, dav1d, libgav1, Simd, libjxl).** libaom `aom_int_pro_row`/`int_pro_col` (nested fixed-height
loop), `aom_convolve8_horiz_c` (fixed 8-tap inner loop), `aom_sse_avx2` width cases (fixed-width row loop); SVT-AV1
`svt_enc_msb_un_pack2_d` (+AVX2; `if (outn_bit_buffer)` in the body), `svt_c_unpack_compressed_10bit` (per-pixel `col % 4` chain),
`svt_residual_kernel8bit/16bit_avx2` (fixed-width rows); dav1d itx (trip counts fixed by transform size), loopfilter (per-4-pixel
edge-mask branches), `w_mask_420` (row-parity branches), `emu_edge` (memcpy), `put_8tap` h+v (two loops through a 128-wide buffer);
libgav1 weight_mask (fixed block sizes), C `MvProjection*` (fixed 2-trip inner loops); libjxl `PerformAlphaBlending` with clamp
(out-of-line jump per pixel at gcc-O2, measured), everything Highway-dispatched; Simd base AlphaBlending with several channels
(per-channel inner loop). All from the source unless marked measured.

**Dense numerics (Fastor, SIMDe, VCL, MIPP, openlibm, CORE-MATH, Blaze, xtensor).** Boost.Math dropped as a library (range-dispatch
chains of 3–7 taken branches per element at gcc-O2 and 6–15 at clang-O3-v3; `expm1`/`log1p` forward to libm and mispredict;
several functions stay out of line under clang; measured). openlibm `expf`, `logf`, `exp`, `log`, `tanhf`, `atanf`, `sincosf`
(2–9 taken branches per element in both compilers), `expm1f` (6 per element plus mispredicts), `erff`, `asinf` (2–3); CORE-MATH
`exp2f` (2 per element, the correction path is the common one), `log1pf` (3); VCL `tanh_f8` (2 per iteration, clang), `pow_f8` (3,
clang). All measured with taken-branch counts. Kept kernels that are not one block in some builds (the pipeline drops those
builds): openlibm trig and cbrt at gcc-O2, `exp2f`/`exp2` at clang-O3-v3; SIMDe nested per-lane loops at gcc-O2; Fastor `expr44d`,
`matmul44d` at gcc-O2; VCL exp/log/cbrt at gcc-O2 (`horizontal_and` join).

**Cryptography (PQClean, HACL*, RHash, Crypto++, OpenSSL C, libhydrogen).** Botan dropped as a library (headers assembled by
configure.py). PQClean polynomial coefficient loops (fixed N = 256 per call; measured), NTT/invNTT (nested; the AVX2 ones are
unrolled asm), AVX2 `rej_uniform_avx` (fixed buffer), Keccak absorb/squeeze (12-round loop); RHash SHA-256/512 (3–4-trip round
loop in the block function), Whirlpool, GOST94/12, BLAKE2s/b, SHA-3 (round loops), Snefru (nested); OpenSSL md4/md5/sha1/ripemd160/
sm3/rc4 (need Configure-generated headers; measured), chacha_enc (10-round loop), keccak1600 (round loop), `gcm_ghash_4bit`
(16-trip nibble loop), SHA-2 C (round loop); Crypto++ chacha_simd/avx (round loop), blake2 SIMD (block loop behind the dispatcher),
gf2n_simd (fixed size), rijndael_simd (round loop), sosemanuk (dispatch); libhydrogen Gimli (6-round loop inside every block loop),
`hydro_hex2bin` (3–6 branches per iteration; measured), `hydro_memzero` (glibc explicit_bzero). Source unless marked measured.

**Compression and integer codecs, round 2 (brotli, snappy, FSE, lzav, FastLZ, LZSSE, MaskedVByte, FastLanes, libbsc).** density
dropped as a library (current repository is Rust; the last C release has dictionaries of 256 KiB and more). brotli decoder (state
machine; ring buffer copied out with memcpy), `RingBufferWrite` (memcpy), hashers' `StoreRange` (tables of 2^14–2^17 entries),
fast/two-pass compression on incompressible input (match skipping: not linear in n), `BrotliEstimateBitCostsForLiterals` (calls
log2), Huffman/bit-depth/population-cost loops (trip count fixed by the alphabet), dictionary transforms (a few bytes per word);
snappy long-literal decode (glibc memcpy), compression of incompressible input (skipping), `Compress`/`RawCompress` (allocation and
memset growing with n); FSE `FSE_compress_usingCTable`, `FSE_decompress_usingDTable`, `HIST_count_simple`, `HIST_countFast`,
`HUF_decompress1X1/4X1`, `HUF_compress4X` (identical to zstd's code); lzav compression of incompressible data (skip acceleration),
`compress_hi` (same match loop), format-3 decoder (legacy); FastLZ compressors (32 KiB hash table cleared per call), decompressors
(memcpy/memmove per chunk, or a nested byte loop); LZSSE compressors (data-dependent branches, nested search); MaskedVByte SSE
decoders `decode`, `decode_delta`, `fromcompressedsize`, `search`, `select` (scan loop around a data-dependent group loop; call to
`read_group` at gcc-O2; not linear below 112 values; measured); FastLanes `unpack`/`unffor` (32-trip lane loop nested in all 11
builds; measured); libbsc `bsc_reorder_*` (malloc and memcpy of the whole block), adler32 (duplicate of zlib's tail loop; nested
above NMAX), BWT/ST/QLFC (recursive or data-dependent). Kept with caveats: snappy `uncompress_*` has a call in the loop at gcc-O2
and gcc-O3 (only the clang and gcc -v3/-v4 builds are usable); FastLanes `rsum_u16` is a single loop only in four builds.

**Hashing and checksums, round 2 (SpookyHash, MetroHash, Meow, CLHash, Boost.Hash2, UMASH, polymur, mum-hash, crcany, CRCpp,
Boost.CRC, crcutil, ISA-L base).** SpookyHash `Short` (trip count capped below 192 bytes); Meow prefetching block loop (only
above 256 KiB); `clhash()` (fixed 32-trip inner loop per 1 KiB block; measured); UMASH `oh_varblock` path (nested; long inputs take
another path); mum512 (`_mc_mum` out of line under gcc, partly rolled product loops under clang; measured); vmum tail loop (below
512 bytes); mum-prng (one value per call); Boost.Hash2 XXH3-128 (16-stripe loop nested per 1 KiB block; measured); crcutil
`Crc32cSSE4` (fixed 21-trip loop per 4 KiB block; 32 KiB block over the L1 budget), `CrcBlockword` (15 KiB stripes), 128-bit SSE2
multiword (32 KiB of tables); MetroHash `*_2` and `Hash()` (same loops, other constants); ISA-L `ec_encode_data_base` (nested
`dests` loop), `*_check` functions (early exits). Kept, flat only in some builds: mum, CRCpp/Boost.CRC/crcany bit loops, crcutil
word loops, ISA-L `gf_vect_dot_prod4`/`pq_gen4` at gcc-O2; polymur at gcc-O2-v3; vmum only in clang -O3 AVX2 builds. Note: gcc 15
and clang 22 rewrite some CRC bit loops into byte-table loops (crcany `_bit`), duplicating the `_byte` kernels in those builds.

## Round 3

**Text search and random-number generation (Vectorscan, StringZilla, sse4-strstr, PCG, xoshiro, Random123, SFMT, dSFMT).**
StringZilla `sz_hash_serial` (8–13 out-of-line helper calls per iteration; measured), SHA-256 update (nested 64-round loop);
SFMT `sfmt_genrand_uint32`/`res53` fill loops (call `sfmt_gen_rand_all` every 624/312 outputs; about 6.5 mispredicts per call
difference; measured), `sfmt_gen_rand_all` and the fixed parts of the fill functions (trip count fixed at SFMT_N), `fill_array64`
(same loop as fill_array32); dSFMT `dsfmt_genrand_close_open` fill (refill call every 382 outputs; measured); Vectorscan
case-insensitive noodle (same loop, another constant); sse4-strstr swar32, `avx2_naive_strstr64`, `avx2_naive_unrolled`
(near-duplicates). Kept with a caveat: PCG `pcg32_k64` advances its table by a call once every 2^16 outputs.

**Sorting, searching, bits and structures, round 2 (quadsort, fluxsort, crumsort, Boost.Sort, libmorton, xor filters, libbloom,
parallel-hashmap, EWAH, compact_vector, SIMDCompressionAndIntersection).** quadsort `quad_swap` (two n-proportional loops in
sequence on ordered input), `cross_merge` (nested 8-trip loop), partial merges (glibc memcpy in the hot path), tail/trinity/quad
merges (memcpy, calls, nesting), `monobound_binary_first` (log n), the CMPFUNC instantiations (comparison call in the loop);
fluxsort `flux_reverse_partition` (memcpy and a call after the loop), `flux_analyze` (nested 32-trip loop), median helpers (log n or
constant); crumsort `crum_analyze` (as flux_analyze), fulcrum partitions at -O2 (nested 16-trip loop; measured); Boost.Sort pdqsort
(same as the pdqsort driver), spreadsort bin-count/swap loops (inline in the recursion; branchy), `move_forward/backward`
(memmove), `merge_half` (same loop as merge), `number_stable_sorted_forward` (two scans plus reverse), `insert_sorted` (upper_bound
per element), merge in gcc builds (two-path alternating branch; measured); libmorton LUT/sLUT (nested per-byte loop at gcc-O2;
measured), 32-bit magic bits (library bug on LP64; folded to stores; measured), for/ET methods (data-dependent trip counts),
AVX512BITALG (not in x86-64-v4); xor filters `populate` (malloc, retry loop, peeling), `_pack/_unpack` (memset, data-dependent
continue); libbloom probe loop (constant number of hashes, modulo and bit-test branch per probe); parallel-hashmap
find/insert/count (data-dependent probing), clear/rehash (memset, per-slot checks), btree search (branchy); EWAH logical ops into a
container (multi-block addWord/push_back; measured), `BoolArray::logicalandnot` (heap vectors 4K-alias; measured),
`numberOfOnes` (same code as ones64), `toArray` (data-dependent), u16 words (nested RLW loop); compact_vector run-time widths 7 and
11 (mispredicts, frequent straddles; measured), resize at 20 bits (straddles; measured), push_back/assign (call in the loop under
clang; measured), ts_vector set (same code as set_idx16); SIMDCompressionAndIntersection scalar/match_scalar/lemire/v3/galloping
intersections (data-dependent branches), for.c (function-pointer table per block), varint codecs (data-dependent lengths),
simdbitpacking/delta.h/RegularDelta (duplicates of simdcomp and FastPFor). Kept with caveats: crumsort flat only in the seven -O3
builds; Boost.Sort merge kernels only in clang builds; `hs_intersect` not one block in gcc builds.

**ML inference kernels (ggml, XNNPACK, MLAS, gemmlowp, ruy).** ggml `quantize_row_q8_0_ref` (calls `roundf` at -O2; two nested
32-trip loops in gcc; measured); ruy `Pack8bitColMajorForAvx` (2 taken branches per chunk; measured); gemmlowp logistic/tanh (the
3-step Newton loop stays a loop; scalar versions mispredict at gcc-O2; measured), output pipeline (per-row uint8 store loop; scalar
register blocks in v3 builds; measured). Not attempted: gemmlowp pack routines (allocator machinery), ggml SSSE3/AVX quant paths
(about 40 functions to rename), XNNPACK `.S` gemm kernels and MLAS SGEMM assembly (nested loops), ruy AVX-512 (v4 only). Kept,
flat only in some builds: ggml `a_q4_K`/`a_q6_K` (gcc-O2 inner loop), `a_dot_f16` (every gcc build), SSE2 silu/softmax (gcc-O2),
`a_quant_q8_0` (clang-O3-v3); MLAS `x_exp`, `a2_qladd_u8` (clang-O3-v3); ruy `a2_pack8col` (gcc-O2); ruy `gemv8` kernels exist
only in clang builds (gcc's inline-asm legacy-SSE load inside VEX code runs at about 70 cycles per unit). MLAS comes from the
archived standalone copy microsoft/MLAS (the onnxruntime repository was not reachable).

**Audio and DSP, round 2 (FLAC, libvorbis, Speex, rnnoise, minimp3, dr_libs, muFFT, meow_fft, OTFFT, r8brain).** FLAC window
functions with cosf/exp per sample, bartlett/triangle (two loops), LPC residual/restore above order 12 (inner loop over the order),
fixed residual at order 0 (memcpy), partition sums above order 0 (nested), LP coefficient computation (trip count is the order);
libvorbis `mdct_forward/backward` (whole transforms), `vorbis_lpc_predict` (order loop), render_line0 (forward taken branch in
clang; measured), `accumulate_fit` (data-dependent), floor0/`lsp_to_curve` (nested), noise/tone masks (several loops,
data-dependent breaks), `_vp_couple_quantize_normalize` (qsort), window/envelope (fixed by block-size tables); Speex C filters (order
loop), QMF (nested over taps), SSE `pitch_xcorr` (nested), VQ searches (nested, branchy), `lsp_interpolate` (two loops),
`_spx_autocorr` (nested over lags), multicomb/interp_pitch (nested); rnnoise pitch/LPC (same as opus CELT), int8 cgemv (two n-loops
per call), gru/glu/conv1d/dense (call compute_linear), `vec_swish` (two loops), `rnn_biquad` (needs the downloaded model); minimp3
C `L3_imdct36` (inner loop at -O2, branches at gcc-O3; measured), `mp3d_DCT_II`, `mp3d_synth`, `L3_change_sign` (fixed trip
counts), `mp3d_synth_granule` (calls, memcpy, memset), `L3_reorder` (nested, memcpy), Huffman/scalefactor/stereo decoding
(data-dependent); dr_libs generic PCM conversion (inner loop over bytes per sample), FLAC rice decode (branchy), prediction (fixed-
order inner loop); muFFT vertical passes (nested), plan execution (function pointers); meow_fft `meow_dft_n_dit` (radix × radix
nest), recursive drivers, twiddle setup (libm); OTFFT avxdif/avxdit, six/eight-step (compile-time sizes), RFFT/DCT/Bluestein
(dispatcher), `fwdfftany` (nested); r8brain `convolve0` (nested at gcc-O2; measured), `convolve2` (tap loop nested per sample),
half-band `process` (memcpy, function pointer), block convolver (FFT-based), Ooura fft4g (license not stated; used only in setup).
All from the source unless marked measured.

**Physics/geometry and columnar/database engines (Box2D, Bullet, Jolt, Recast; Arrow, FSST, LevelDB, DuckDB, RocksDB).** Box2D
`b2IntegratePositionsTask` (lock and speed-clamp branches, 3–4 taken per body; measured), `b2PrepareContacts_Wide`/
`b2StoreImpulses_Wide` (nested lane loops, data-dependent), overflow contact stages (nested per point); Bullet `_maxdot_large`/
`_mindot_large` (16-trip inner loop per 256-vertex segment), SSE4.1/FMA3 rows (need MSVC `<intrin.h>`), the library's own sweeps
(row through a function pointer); Recast `rcOffsetPoly` (6–9 taken branches per vertex; measured), `dtDistancePtPolyEdgesSqr` (2–5
per edge; measured), `rcFilter*`, distance field, box blur, erode (nested over cells and spans); Arrow
`ByteStreamSplitDecodeScalar`/`DoMergeStreams` (nested at gcc-O2; measured), uint16 unpack (nested in gcc, a call per 32 values in
clang; measured), `SetBitsTo`/`SetBitmap`/`ClearBitmap` (memset), `bits_to_indexes` (data-dependent inner loop), `ReverseBitmap`
(branch per byte); FSST `compressBulk` (data-dependent, 128 KiB table, memcpy per chunk), fsst12 decompress (does not compile;
measured); LevelDB bloom `CreateFilter`/`KeyMayMatch` (nested probes plus a hash call per key), varint (branch per byte, at most 5
trips); RocksDB `AddHash` (probe loop per key; measured), `MayMatch`/`DynamicBloom` batches (capped at 32 keys; double-probe loop),
legacy bloom and Ribbon (nested or data-dependent), varint (branchy); DuckDB bit operations (`bit.cpp` pulls in the engine;
measured), ALP encode (calls `Value::IsFinite` per value), bitpacking and FSST (vendored copies of libraries already in the set),
vectorized operators (need the engine's Vector type). Not examined: Box2D joint solvers, Bullet write-back, Jolt engine loops,
Recast rasterization, Arrow compute kernels, libccd. Kept with caveats: Box2D wide kernels clean only in gcc builds; Bullet `*_ref`
clean only in gcc builds; Jolt `mul_mat44` nested at gcc-O2; Recast walkable marking calls `calcTriNormal` at gcc-O2.

**Big-number arithmetic and bioinformatics (libtommath, Boost.Multiprecision, intx, ttmath; parasail, SSW, ksw2, minimap2,
htslib).** BigInt (faheel) dropped as a library (string-building with std::to_string: calls, allocation, quadratic). libtommath
`s_mp_mul_comba` (inner trip count bounded by the shorter operand), Montgomery reduction (quadratic, data-dependent carry loop),
`mp_div_d` (`__udivti3` call in the loop; measured), `s_mp_div_3` (fix-up loop), `mp_mul_2d`/`mp_div_2d` (copy loop first),
`mp_and/or/xor` (selects on sign and length); Boost.Multiprecision division by a limb (`__udivti3`, branches), Karatsuba (recursive,
allocates), conversions; intx `udivrem_knuth_normalized` (in place on the numerator); ttmath `UInt<N>` methods (trip count fixed by
N); parasail `sw_striped_sse41_32` (not linear in n, mispredicts; measured), `nw_striped_sse41_16` (data-dependent lazy-F loop;
measured); ksw2 `ksw_extd` (data-dependent branches under clang; measured), the SSE anti-diagonal kernels `extz2/extd2/exts2/extf2/
gg2` (trip count at most min(qlen, tlen)); minimap2 `mm_sketch` (per-base branches, rescans, calls), chaining DP (nested,
data-dependent exits); htslib `sam.c` loops (does not link standalone), `probaln_glocal` (several loops per row, calloc'd tables).

**Strings and parsing, round 2 (PDCLib, Zephyr libc, nolibc, plan9 lib9, mlibc; picohttpparser, double-conversion, base64simd,
pugixml, expat, zsv, utf8.h).** Embedded Artistry libc dropped as a library (its string files are imports of musl, FreeBSD and
OpenBSD code already in the set). Equivalent to code already in the set: PDCLib/Zephyr/nolibc/mlibc memchr, strlen, strnlen, strchr,
strrchr (OpenBSD's), memcmp (musl's), strcmp (FreeBSD's), strncmp (OpenBSD's), Zephyr memcpy word loop (FreeBSD bcopy); duplicates
among the new libcs (strcpy, backward memmove, memcpy, strncpy, strncmp, cistrncmp); two loops or a call first (strrchr, strncat,
strxfrm, wcsrchr); a call per character (strspn, strcspn, strpbrk, plan9 dec32); taken branches per character (plan9 dec16, dec64;
cistrcmp in gcc, measured); plan9 utflen (strlen with a counter, chartorune otherwise). double-conversion BigitsShiftLeft (negative
slope after clang vectorization; measured), StringToDouble digit loops (Advance not inlined or called per character; measured),
ToHexString (7-trip inner loop), AssignDecimalString/Square (O(n²)), AssignHexString (taken branch every 7 characters); pugixml
UTF-8 decoding of 2–3-byte text (3–4 taken per code point; measured), UTF-16→UTF-8 (4 per unit; measured), latin1/utf32 writers
(jump per unit in clang; measured), trims (rescan), attribute/comment/CDATA scans (same loop as pcdata), strconv_escape (memmove
per gap), XPath translate (find_char per character); picohttpparser SSE4.2 name/path (same loop as the value scan), trailing-space
trim, chunked data (memmove); base64simd SSE lookup_base decode (call left by clang; measured); utf8.h 2–3-byte utf8nlen (nested;
measured), utf8nvalid on 3-byte text (taken jumps in every build; measured), utf8rchr (inner continuation loop; measured),
utf8ncasecmp/casestr match (case-mapping calls; measured), utf8makevalid, utf8cspn/spn/pbrk (nested over the set), utf8upr
(duplicate), utf8size/cmp/cpy (plain strlen/strcmp/strcpy); expat contentTok, attributeValueTok, ignoreSectionTok, scanPi,
utf8_toUtf16 on ASCII (jump table or taken default case; measured), scanComment/latin1_toUtf16 (near-duplicates); zsv fast engine
cell-storing loop (taken jump per 64-byte block; measured; nested with delimiters), delimiter/fixed scans (same loop as kept).
