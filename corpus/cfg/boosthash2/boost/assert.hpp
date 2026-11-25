/* SPDX-License-Identifier: BSL-1.0 */
// Minimal stand-in for Boost.Assert: BOOST_ASSERT is assert(), as in Boost's default configuration.
#include <cassert>
#ifndef BOOST_ASSERT
#define BOOST_ASSERT(expr) assert(expr)
#endif
