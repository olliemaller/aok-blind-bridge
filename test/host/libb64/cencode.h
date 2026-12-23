#pragma once
inline int base64_encode_expected_len(int n) { return n * 2; }
inline int base64_encode_chars(const char*, int, char*) { return 0; }
