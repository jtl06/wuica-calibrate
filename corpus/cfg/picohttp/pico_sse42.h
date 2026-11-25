/* SPDX-License-Identifier: MIT */
/* picohttp hold-out driver: compile picohttpparser.c a second time under distinct names (the sse42 copy); statics renamed too, so
   that each copy's local symbols are unique in the binary. */
#define phr_parse_request rl_sse42_phr_parse_request
#define phr_parse_response rl_sse42_phr_parse_response
#define phr_parse_headers rl_sse42_phr_parse_headers
#define phr_decode_chunked rl_sse42_phr_decode_chunked
#define phr_decode_chunked_is_in_data rl_sse42_phr_decode_chunked_is_in_data
#define findchar_fast rl_sse42_findchar_fast
#define get_token_to_eol rl_sse42_get_token_to_eol
#define is_complete rl_sse42_is_complete
#define parse_token rl_sse42_parse_token
#define parse_http_version rl_sse42_parse_http_version
#define parse_headers rl_sse42_parse_headers
#define parse_request rl_sse42_parse_request
#define parse_response rl_sse42_parse_response
#define decode_hex rl_sse42_decode_hex
