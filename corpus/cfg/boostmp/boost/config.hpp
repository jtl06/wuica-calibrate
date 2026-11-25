/* SPDX-License-Identifier: BSL-1.0 */
// Minimal stand-in for Boost.Config (not installed on the build machine), covering the macros Boost.Multiprecision's cpp_int
// headers use in standalone mode (BOOST_MP_STANDALONE), with the values Boost.Config gives for gcc/clang on x86-64 Linux in
// C++17 mode. BOOST_NO_* feature macros stay undefined (feature present).
#ifndef BOOST_CONFIG_HPP
#define BOOST_CONFIG_HPP
#define BOOST_CXX14_CONSTEXPR constexpr
#define BOOST_INLINE_CONSTEXPR inline constexpr
#define BOOST_IF_CONSTEXPR if constexpr
#define BOOST_FORCEINLINE inline __attribute__((__always_inline__))
#define BOOST_PREVENT_MACRO_SUBSTITUTION
#define BOOST_FALLTHROUGH [[fallthrough]]
#define BOOST_DO_JOIN2(X, Y) X##Y
#define BOOST_DO_JOIN(X, Y) BOOST_DO_JOIN2(X, Y)
#define BOOST_JOIN(X, Y) BOOST_DO_JOIN(X, Y)
#define BOOST_DO_STRINGIZE(X) #X
#define BOOST_STRINGIZE(X) BOOST_DO_STRINGIZE(X)
#define BOOST_HAS_LONG_LONG
#define BOOST_ATTRIBUTE_UNUSED __attribute__((__unused__))
#define BOOST_TRY try
#define BOOST_CATCH(x) catch (x)
#define BOOST_RETHROW throw;
#define BOOST_CATCH_END
#define BOOST_HAS_THREADS
#if defined(__clang__)
#define BOOST_CLANG 1
#define BOOST_CLANG_VERSION (__clang_major__ * 10000 + __clang_minor__ * 100 + __clang_patchlevel__)
#elif defined(__GNUC__)
#define BOOST_GCC_VERSION (__GNUC__ * 10000 + __GNUC_MINOR__ * 100 + __GNUC_PATCHLEVEL__)
#define BOOST_GCC BOOST_GCC_VERSION
#endif
#if defined(__SIZEOF_INT128__)
#define BOOST_HAS_INT128
#endif
#if defined(__SIZEOF_FLOAT128__) && !defined(__STRICT_ANSI__) && defined(__GNUC__) && !defined(__clang__)
#define BOOST_HAS_FLOAT128
#endif
#include <boost/config/workaround.hpp>
#endif
