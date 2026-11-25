/* SPDX-License-Identifier: Apache-2.0 */
/* Minimal stand-in for the generated <openssl/crypto.h> (crypto.h.in needs Configure's perl templates): only what
 * crypto/poly1305/poly1305.c uses. OPENSSL_cleanse is defined in the driver. */
#ifndef OPENSSL_CRYPTO_H
#define OPENSSL_CRYPTO_H
#pragma once
#include <stddef.h>
#include <openssl/e_os2.h>
void OPENSSL_cleanse(void *ptr, size_t len);
#endif
