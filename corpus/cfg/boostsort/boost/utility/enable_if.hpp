/* SPDX-License-Identifier: BSL-1.0 */
// minimal stand-in for boost/utility/enable_if.hpp (enable_if_c / disable_if_c only)
#pragma once
namespace boost {
template <bool B, class T = void> struct enable_if_c { typedef T type; };
template <class T> struct enable_if_c<false, T> {};
template <bool B, class T = void> struct disable_if_c { typedef T type; };
template <class T> struct disable_if_c<true, T> {};
}
