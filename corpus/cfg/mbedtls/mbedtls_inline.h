/* SPDX-License-Identifier: Apache-2.0 OR GPL-2.0-or-later */
/* hold-out drivers (force-included into base64.c): inline the constant-time character mapping into the encoding loop (gcc
   keeps this static function out of line at -O2). */
static unsigned char mbedtls_ct_base64_enc_char(unsigned char value) __attribute__((always_inline));
