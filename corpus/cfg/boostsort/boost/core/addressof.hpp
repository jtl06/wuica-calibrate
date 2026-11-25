/* SPDX-License-Identifier: BSL-1.0 */
// minimal stand-in for boost/core/addressof.hpp
#pragma once
#include <memory>
namespace boost { using std::addressof; }
