/* SPDX-License-Identifier: MIT */
/* picohttp hold-out driver: compile picohttpparser.c a second time under distinct names (the scalar copy); statics renamed too, so
   that each copy's local symbols are unique in the binary. */
#define phr_parse_request rl_scalar_phr_parse_request
#define phr_parse_response rl_scalar_phr_parse_response
#define phr_parse_headers rl_scalar_phr_parse_headers
#define phr_decode_chunked rl_scalar_phr_decode_chunked
#define phr_decode_chunked_is_in_data rl_scalar_phr_decode_chunked_is_in_data
#define findchar_fast rl_scalar_findchar_fast
#define get_token_to_eol rl_scalar_get_token_to_eol
#define is_complete rl_scalar_is_complete
#define parse_token rl_scalar_parse_token
#define parse_http_version rl_scalar_parse_http_version
#define parse_headers rl_scalar_parse_headers
#define parse_request rl_scalar_parse_request
#define parse_response rl_scalar_parse_response
#define decode_hex rl_scalar_decode_hex
