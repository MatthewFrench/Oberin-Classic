#pragma once

#include <string>

// Some toolchains (notably clang-cl/MSVC modes) don't set __cplusplus unless
// specific flags are passed, so use _MSVC_LANG there.
#if (defined(_MSC_VER) && defined(_MSVC_LANG) && _MSVC_LANG > 201703L) \
 || (defined(__cplusplus) && __cplusplus > 201703L && defined(__cpp_char8_t))
	using u8string = std::u8string;
#else
	using u8string = std::string;
	#if !defined(__cpp_char8_t)
	typedef char char8_t;
	#endif
#endif

u8string UppercaseCopy(const u8string&);
