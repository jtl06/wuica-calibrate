/* SPDX-License-Identifier: MIT */ // Apache Arrow C++ (Apache-2.0): bitmap and columnar-encoding loops from cpp/src/arrow/util and cpp/src/arrow/compute, compiled
// standalone with a hand-written arrow/util/config.h (no CPU dispatch: the scalar paths are called with hardware_flags = 0, the
// AVX2/SSE4.2 files are compiled with per-file flags and their functions called directly).
//  count_set_bits         arrow::internal::CountSetBits (util/bitmap_ops.cc, built with -msse4.2 -mpopcnt as Arrow's default
//                         SSE4_2 SIMD level does; otherwise gcc calls __popcountdi2): 4x unrolled 64-bit popcount loop
//  bitmap_and             arrow::internal::BitmapAnd, byte-aligned offsets: byte loop out = a & b
//  bitmap_or_unaligned    arrow::internal::BitmapOr, offsets 3/5 -> 0: 64-bit word reader/writer loop with shifts
//  copy_bitmap_unaligned  arrow::internal::CopyBitmap, offset 3 -> 0 (bitmap transfer): word loop with shifts
//  bits_to_bytes          arrow::util::bit_util::bits_to_bytes (compute/util.cc), scalar multiply trick, 8 bits per step
//  bits_to_bytes_avx2     ..::avx2::bits_to_bytes_avx2 (compute/util_avx2.cc), 32 bits per step
//  bytes_to_bits_avx2     ..::avx2::bytes_to_bits_avx2, movemask, 32 bytes per step
//  bss_decode4_sse42      arrow::util::internal::ByteStreamSplitDecodeSimd<sse4_2, 4> (Parquet BYTE_STREAM_SPLIT, float)
//  bss_decode8_avx2       ByteStreamSplitDecodeSimd<avx2, 8> (double)
//  bss_encode4_avx2       ByteStreamSplitEncodeAvx2<4>
//  unpack32_w5 / w13      arrow::internal::bpacking::unpack_scalar<uint32_t> (util/bpacking_scalar.cc; Parquet bit unpacking,
//                         unpack_width<W>'s loop over ScalarUnpackerForWidth<uint32_t, W>::unpack, 32 values per step), widths 5, 13
//  unpack32_w11_avx2      arrow::internal::bpacking::unpack_avx2<uint32_t> (util/bpacking_simd_256.cc, xsimd::default_arch: AVX2,
//                         AVX-512 in the x86-64-v4 configurations), width 11
// Units: bitmaps = bytes; bits_to_bytes = 1 byte of bits -> 8 bytes (bytes_to_bits the reverse); bss = values; unpack = groups of 8 values (W bytes in).
#define ARROW_HAVE_RUNTIME_AVX2 // declarations of the AVX2 functions only (the scalar library files are built without it)
#define ARROW_HAVE_RUNTIME_BMI2
#include "harness.h"
#include <cstdlib>
#include "arrow/buffer.h"
#include "arrow/device.h"
#include "arrow/status.h"
#include "arrow/util/bitmap_ops.h"
#include "arrow/compute/util.h"
#include "arrow/util/byte_stream_split_internal.h"
#include "arrow/util/bpacking_scalar_internal.h"
#include "arrow/util/bpacking_simd_internal.h"

// never called: symbols referenced by the pool-allocating functions of bitmap_ops.cc
namespace arrow {
Result<std::shared_ptr<Buffer>> AllocateEmptyBitmap(int64_t, MemoryPool *) { abort(); }
std::shared_ptr<MemoryManager> default_cpu_memory_manager() { abort(); }
void Status::CopyFrom(const Status &) { abort(); }
std::string Status::ToString() const { abort(); }
namespace internal {
void DieWithMessage(const std::string &) { abort(); }
}
} // namespace arrow

namespace bp = arrow::internal::bpacking;
namespace ai = arrow::internal;
namespace su = arrow::util::internal;
namespace bu = arrow::util::bit_util;
static void prep(long n) {
  (void)n;
  uint64_t x = 0x9e3779b97f4a7c15ull;
  for (int i = 0; i < 24576; i++) x ^= x << 13, x ^= x >> 7, x ^= x << 17, IN[i] = (unsigned char)x;
}
#define U8 ((const uint8_t *)IN)
static void r_cnt(long n) { SINK += ai::CountSetBits(U8, 0, n * 8); }
static void r_and(long n) { ai::BitmapAnd(U8, 0, U8 + 8192, 0, n * 8, 0, OUT); SINK += OUT[7]; }
static void r_oru(long n) { ai::BitmapOr(U8, 3, U8 + 8192, 5, n * 8, 0, OUT); SINK += OUT[7]; }
static void r_cpu(long n) { ai::CopyBitmap(U8, 3, n * 8, OUT, 0); SINK += OUT[7]; }
static void r_b2b(long n) { bu::bits_to_bytes(0, (int)n * 8, U8, OUT, 0); SINK += OUT[7]; }
static void r_b2b2(long n) { bu::avx2::bits_to_bytes_avx2((int)n * 8, U8, OUT); SINK += OUT[7]; }
static void r_y2b2(long n) { bu::avx2::bytes_to_bits_avx2((int)n * 8, U8, OUT); SINK += OUT[7]; }
static void r_d4s(long n) { su::ByteStreamSplitDecodeSimd<xsimd::sse4_2, 4>(U8, 4, n, n, OUT); SINK += OUT[7]; }
static void r_d8a(long n) { su::ByteStreamSplitDecodeSimd<xsimd::avx2, 8>(U8, 8, n, n, OUT); SINK += OUT[7]; }
static void r_e4a(long n) { su::ByteStreamSplitEncodeAvx2<4>(U8, 4, n, OUT); SINK += OUT[7]; }
static void r_u5(long n) {
  ai::UnpackOptions o{(int)n * 8, 5, 0, -1};
  bp::unpack_scalar<uint32_t>(U8, (uint32_t *)(void *)OUT, o);
  SINK += OUT[7];
}
static void r_u13(long n) {
  ai::UnpackOptions o{(int)n * 8, 13, 0, -1};
  bp::unpack_scalar<uint32_t>(U8, (uint32_t *)(void *)OUT, o);
  SINK += OUT[7];
}
static void r_u11(long n) {
  ai::UnpackOptions o{(int)n * 8, 11, 0, -1};
  bp::unpack_avx2<uint32_t>(U8, (uint32_t *)(void *)OUT, o);
  SINK += OUT[7];
}
const kernel KERNELS[] = {
  K("count_set_bits", "_ZN5arrow8internal12CountSetBitsEPKhll", 1, 0, 4096, 8192, prep, r_cnt),
  K("bitmap_and", "_ZN5arrow8internal9BitmapAndEPKhlS2_lllPh", 2, 1, 2048, 4096, prep, r_and),
  K("bitmap_or_unaligned", "_ZN5arrow8internal8BitmapOrEPKhlS2_lllPh", 2, 1, 2048, 4096, prep, r_oru),
  K("copy_bitmap_unaligned", "_ZN5arrow8internal10CopyBitmapEPKhllPhl", 1, 1, 4096, 8192, prep, r_cpu),
  K("bits_to_bytes", "_ZN5arrow4util8bit_util13bits_to_bytesEliPKhPhi", 1, 8, 1024, 2048, prep, r_b2b),
  K("bits_to_bytes_avx2", "_ZN5arrow4util8bit_util4avx218bits_to_bytes_avx2EiPKhPh", 1, 8, 1024, 2048, prep, r_b2b2),
  K("bytes_to_bits_avx2", "_ZN5arrow4util8bit_util4avx218bytes_to_bits_avx2EiPKhPh", 8, 1, 512, 1024, prep, r_y2b2),
  K("bss_decode4_sse42", "_ZN5arrow4util8internal25ByteStreamSplitDecodeSimdIN5xsimd6sse4_2ELi4EEEvPKhillPh", 4, 4, 1024, 2048, prep, r_d4s),
  K("bss_decode8_avx2", "_ZN5arrow4util8internal25ByteStreamSplitDecodeSimdIN5xsimd4avx2ELi8EEEvPKhillPh", 8, 8, 512, 1024, prep, r_d8a),
  K("bss_encode4_avx2", "_ZN5arrow4util8internal25ByteStreamSplitEncodeAvx2ILi4EEEvPKhilPh", 4, 4, 1024, 2048, prep, r_e4a),
  K("unpack32_w5", "_ZN5arrow8internal8bpacking13unpack_scalarIjEEvPKhPT_RKNS0_13UnpackOptionsE", 5, 32, 128, 256, prep, r_u5),
  K("unpack32_w13", "_ZN5arrow8internal8bpacking13unpack_scalarIjEEvPKhPT_RKNS0_13UnpackOptionsE", 13, 32, 128, 256, prep, r_u13),
  K("unpack32_w11_avx2", "_ZN5arrow8internal8bpacking11unpack_avx2IjEEvPKhPT_RKNS0_13UnpackOptionsE", 11, 32, 128, 256, prep, r_u11),
};
NK(KERNELS);
