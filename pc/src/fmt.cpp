// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: the functions of fmt's library, for Azahar, which is built to link with it. The app and Cemu have
// fmt in their headers, and the library's own file would define those a second time: these are the headers' too.
#include <fmt/format.h>
#include <fmt/format-inl.h>

#include <cstdio>
#include <locale>

template std::locale fmt::locale_ref::get<std::locale>() const;

namespace
{
	template <class... Functions>
	bool Keep(Functions... functions)
	{
		const void* const kept[] = {(const void*)functions...};
		const void* volatile last = nullptr;
		for (const void* function : kept)
			last = function;
		return last != nullptr;
	}
}

// (called by nothing: what it names is made with it)
bool KeepFmt()
{
	void (*print)(fmt::string_view, fmt::format_args) = fmt::vprint;
	void (*printTo)(FILE*, fmt::string_view, fmt::format_args) = fmt::vprint;
	bool (*printable)(uint32_t) = fmt::detail::is_printable;
	void* (*allocate)(size_t) = fmt::detail::allocate;
	return Keep(print, printTo, printable, allocate);
}
