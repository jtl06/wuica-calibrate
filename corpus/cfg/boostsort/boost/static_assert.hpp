/* SPDX-License-Identifier: BSL-1.0 */
// minimal stand-in for Boost.StaticAssert (no Boost installation on the build host)
#pragma once
#define BOOST_STATIC_ASSERT(...) static_assert(__VA_ARGS__, #__VA_ARGS__)
