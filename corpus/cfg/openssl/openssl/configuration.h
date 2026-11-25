/* SPDX-License-Identifier: Apache-2.0 */
/* Hand-written stand-in for the configuration.h that OpenSSL's Configure generates from configuration.h.in, as for
 * "./Configure linux-x86_64 no-asm" (C implementations only). */
#ifndef OPENSSL_CONFIGURATION_H
#define OPENSSL_CONFIGURATION_H
#pragma once
#define OPENSSL_CONFIGURED_API 40200
#ifndef OPENSSL_NO_ASM
#define OPENSSL_NO_ASM
#endif
#undef I386_ONLY
#undef BN_LLONG
#define SIXTY_FOUR_BIT_LONG
#undef SIXTY_FOUR_BIT
#undef THIRTY_TWO_BIT
#define RC4_INT unsigned int
#endif
