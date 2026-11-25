/* SPDX-License-Identifier: BSL-1.0 */
// minimal stand-in for boost/type_traits.hpp (the names pdqsort.hpp uses)
#pragma once
#include <type_traits>
namespace boost { using std::decay; using std::false_type; using std::true_type; using std::is_arithmetic; }
