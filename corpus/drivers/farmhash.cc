/* SPDX-License-Identifier: MIT */ // farmhash (MIT): the per-variant hash functions of src/farmhash.cc called directly by namespace (not the util:: selectors,
// which pick a variant from the compile flags): Hash64 of farmhashna (= Fingerprint64), farmhashuo and farmhashte (SSE4.1),
// Hash32 of farmhashmk (= Fingerprint32), farmhashsa (SSE4.2) and farmhashsu (SSE4.2 + AES-NI). farmhash.cc is compiled with
// -msse4.2 -maes (one file holds all variants). Not used: farmhashcc (Hash32, Fingerprint128), which is CityHash v1.1, in the
// cityhash driver.
#include "harness.h"
#include "farmhash.h"
namespace farmhashna { uint64_t Hash64(const char *s, size_t len); }
namespace farmhashuo { uint64_t Hash64(const char *s, size_t len); }
namespace farmhashte { uint64_t Hash64(const char *s, size_t len); }
namespace farmhashmk { uint32_t Hash32(const char *s, size_t len); }
namespace farmhashsa { uint32_t Hash32(const char *s, size_t len); }
namespace farmhashsu { uint32_t Hash32(const char *s, size_t len); }
#define S ((const char *)IN)
static void rna(long n) { SINK += farmhashna::Hash64(S, n); }
static void ruo(long n) { SINK += farmhashuo::Hash64(S, n); }
static void rte(long n) { SINK += farmhashte::Hash64(S, n); }
static void rmk(long n) { SINK += farmhashmk::Hash32(S, n); }
static void rsa(long n) { SINK += farmhashsa::Hash32(S, n); }
static void rsu(long n) { SINK += farmhashsu::Hash32(S, n); }
const kernel KERNELS[] = {
  K("na_hash64", "_ZN10farmhashna6Hash64EPKcm", 1, 0, 6144, 12288, 0, rna),
  K("uo_hash64", "_ZN10farmhashuo6Hash64EPKcm", 1, 0, 6144, 12288, 0, ruo),
  K("te_hash64", "_ZN10farmhashte6Hash64EPKcm", 1, 0, 6144, 12288, 0, rte),
  K("mk_hash32", "_ZN10farmhashmk6Hash32EPKcm", 1, 0, 5120, 10240, 0, rmk),
  K("sa_hash32", "_ZN10farmhashsa6Hash32EPKcm", 1, 0, 5120, 10240, 0, rsa),
  K("su_hash32", "_ZN10farmhashsu6Hash32EPKcm", 1, 0, 5120, 10240, 0, rsu),
};
NK(KERNELS);
