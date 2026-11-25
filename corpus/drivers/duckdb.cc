/* SPDX-License-Identifier: MIT */ // DuckDB (MIT): duckdb::Hash(const char *, size_t) -> HashBytes<false> (src/common/types/hash.cpp, compiled standalone), the
// string/blob hash behind DuckDB's hash joins and aggregates: 8 bytes per step, xor then multiply. (Other self-contained pieces
// were not usable: see the report.)
#include "harness.h"
#include "duckdb/common/types/hash.hpp"
static void r_hash(long n) { SINK += duckdb::Hash((const char *)IN, (size_t)n); }
const kernel KERNELS[] = {
  K("hash_bytes", "_ZN6duckdb4HashEPKcm", 1, 0, 6144, 12288, 0, r_hash),
};
NK(KERNELS);
