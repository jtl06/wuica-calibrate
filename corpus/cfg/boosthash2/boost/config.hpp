/* SPDX-License-Identifier: BSL-1.0 */
// Minimal stand-in for Boost.Config (not installed on the build machine), covering the macros Boost.Hash2's algorithm
// headers use, with the values Boost.Config gives for gcc/clang in C++17 mode.
#ifndef BOOST_CONFIG_HPP
#define BOOST_CONFIG_HPP
#define BOOST_CXX14_CONSTEXPR constexpr
#define BOOST_FORCEINLINE inline __attribute__((__always_inline__))
#if defined(__GNUC__) && !defined(__clang__)
#define BOOST_GCC (__GNUC__ * 10000 + __GNUC_MINOR__ * 100 + __GNUC_PATCHLEVEL__)
#endif
#if defined(__SIZEOF_INT128__)
#define BOOST_HAS_INT128
#endif
#include <boost/config/workaround.hpp>
#endif
