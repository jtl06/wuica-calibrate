/* SPDX-License-Identifier: MIT */ // base64 (aklomp, BSD-2-Clause): encode and decode with the plain, SSSE3 and AVX2 codecs (forced by flag).
#include "harness.h"
#include "libbase64.h"
static void prep(long n) { (void)n; size_t ol; base64_encode((char *)IN, 6144, (char *)AUX, &ol, 0); }
#define E(fn, fl) static void fn(long n) { size_t ol; base64_encode((char *)IN, n, (char *)OUT, &ol, fl); SINK += ol; }
#define D(fn, fl) static void fn(long n) { size_t ol; base64_decode((char *)AUX, n, (char *)OUT, &ol, fl); SINK += ol; }
E(ep, BASE64_FORCE_PLAIN) E(es, BASE64_FORCE_SSSE3) E(ea, BASE64_FORCE_AVX2)
D(dp, BASE64_FORCE_PLAIN) D(ds, BASE64_FORCE_SSSE3) D(da, BASE64_FORCE_AVX2)
const kernel KERNELS[] = {
  K("enc_plain", "base64_stream_encode_plain", 3, 4, 3072, 6144, prep, ep), K("enc_ssse3", "base64_stream_encode_ssse3", 3, 4, 3072, 6144, prep, es),
  K("enc_avx2", "base64_stream_encode_avx2", 3, 4, 3072, 6144, prep, ea), K("dec_plain", "base64_stream_decode_plain", 1, 0, 4096, 8192, prep, dp),
  K("dec_ssse3", "base64_stream_decode_ssse3", 1, 0, 4096, 8192, prep, ds), K("dec_avx2", "base64_stream_decode_avx2", 1, 0, 4096, 8192, prep, da),
};
NK(KERNELS);
