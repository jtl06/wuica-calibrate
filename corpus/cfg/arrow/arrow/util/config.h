/* SPDX-License-Identifier: Apache-2.0 */
// Hand-written arrow/util/config.h (from cpp/src/arrow/util/config.h.cmake) for compiling single Arrow files standalone.
#pragma once
#define ARROW_VERSION_MAJOR 23
#define ARROW_VERSION_MINOR 0
#define ARROW_VERSION_PATCH 0
#define ARROW_VERSION ((ARROW_VERSION_MAJOR * 1000) + ARROW_VERSION_MINOR) * 1000 + ARROW_VERSION_PATCH
#define ARROW_VERSION_STRING "23.0.0-SNAPSHOT"
#define ARROW_SO_VERSION "2300"
#define ARROW_FULL_SO_VERSION "2300.0.0"
#define ARROW_CXX_COMPILER_ID "GNU"
#define ARROW_CXX_COMPILER_VERSION ""
#define ARROW_BUILD_TYPE "RELEASE"
#define ARROW_PACKAGE_KIND ""
#define ARROW_COMPUTE
