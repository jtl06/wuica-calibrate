/* SPDX-License-Identifier: MIT */ // LevelDB (BSD-3-Clause): leveldb::Hash (util/hash.cc), the murmur-like 4-bytes-per-step hash behind the bloom filter and the
// block cache's sharding. (crc32c is in the set elsewhere; the bloom CreateFilter/KeyMayMatch and varint loops are not single
// loops, see the report.)
#include "harness.h"
#include "util/hash.h"
static void r(long n) { SINK += leveldb::Hash((const char *)IN, (size_t)n, 0xbc9f1d34); }
const kernel KERNELS[] = { K("hash", "_ZN7leveldb4HashEPKcmj", 1, 0, 6144, 12288, 0, r) };
NK(KERNELS);
