/* SPDX-License-Identifier: BSL-1.0 */
// minimal stand-in for boost/cstdint.hpp
#pragma once
#include <cstdint>
namespace boost { using std::int32_t; using std::int64_t; using std::uint32_t; using std::uint64_t; using std::uintmax_t; using std::intmax_t; }
