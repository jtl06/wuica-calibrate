/* SPDX-License-Identifier: BSL-1.0 */
// Minimal stand-in for boost/config/workaround.hpp: no workaround applies to gcc 15 / clang 22.
#ifndef BOOST_CONFIG_WORKAROUND_HPP
#define BOOST_CONFIG_WORKAROUND_HPP
#define BOOST_WORKAROUND(symbol, test) 0
#endif
