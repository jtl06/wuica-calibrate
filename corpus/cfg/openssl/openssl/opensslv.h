/* SPDX-License-Identifier: Apache-2.0 */
/* Hand-written stand-in for the opensslv.h that OpenSSL's Configure generates from opensslv.h.in (VERSION.dat: 4.2.0-dev). */
#ifndef OPENSSL_OPENSSLV_H
#define OPENSSL_OPENSSLV_H
#pragma once
#define OPENSSL_VERSION_MAJOR 4
#define OPENSSL_VERSION_MINOR 2
#define OPENSSL_VERSION_PATCH 0
#define OPENSSL_VERSION_PRE_RELEASE "-dev"
#define OPENSSL_VERSION_BUILD_METADATA ""
#define OPENSSL_SHLIB_VERSION 4
#define OPENSSL_VERSION_PREREQ(maj, min) ((OPENSSL_VERSION_MAJOR << 16) + OPENSSL_VERSION_MINOR >= ((maj) << 16) + (min))
#define OPENSSL_VERSION_STR "4.2.0"
#define OPENSSL_FULL_VERSION_STR "4.2.0-dev"
#define OPENSSL_RELEASE_DATE ""
#define OPENSSL_VERSION_TEXT "OpenSSL 4.2.0-dev"
#define OPENSSL_VERSION_NUMBER ((OPENSSL_VERSION_MAJOR << 28) | (OPENSSL_VERSION_MINOR << 20) | (OPENSSL_VERSION_PATCH << 4) | 0x0L)
#include <openssl/macros.h>
#endif
