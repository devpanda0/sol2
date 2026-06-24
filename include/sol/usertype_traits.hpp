// sol2

// The MIT License (MIT)

// Copyright (c) 2013-2022 Rapptz, ThePhD and contributors

// Permission is hereby granted, free of charge, to any person obtaining a copy of
// this software and associated documentation files (the "Software"), to deal in
// the Software without restriction, including without limitation the rights to
// use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
// the Software, and to permit persons to whom the Software is furnished to do so,
// subject to the following conditions:

// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.

// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
// FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
// COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
// IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
// CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

#ifndef SOL_USERTYPE_TRAITS_HPP
#define SOL_USERTYPE_TRAITS_HPP

#include <sol/demangle.hpp>

#include <atomic>

namespace sol {

	namespace detail {
		// Bamboo patch (Linux/GCC bad-free fix): GCC's __PRETTY_FUNCTION__-based
		// demangle() renders ALL lambdas declared in the same function with the
		// same call signature identically — it drops the per-lambda "#N" lexical
		// index. e.g. two distinct lambdas `[a,s,b](sol::table)->sol::table` and
		// `[p](sol::table)->sol::table` in one function both demangle to
		// "...::<lambda(sol::table)>". usertype_traits<T>::user_gc_metatable()
		// keys the per-type Lua __gc metatable on that demangled string, so the
		// two DIFFERENT functor types (different sizeof/member-offsets) end up
		// sharing ONE metatable: only the first-registered type installs its
		// __gc = user_alloc_destroy<FirstT>, and every later same-signature
		// functor reuses it (luaL_newmetatable returns 0 for an existing name).
		// At lua_close each userdata is then destroyed with the WRONG layout —
		// a captured std::string is read at the wrong offset, yielding a garbage
		// _M_p that free() rejects ("free(): invalid pointer" / glibc abort /
		// ASan bad-free). MSVC's __FUNCSIG__ embeds a unique per-lambda hash so
		// the names never collide there, which is why this only ever fired on
		// Linux. Fix: append a process-stable, per-type unique id to the
		// metatable key so distinct C++ types never share a metatable, even when
		// their demangled names collide. The suffix is harmless on every
		// platform (names were already unique on MSVC), so this is fully
		// platform-neutral.
		inline unsigned long unique_metatable_id() noexcept {
			static std::atomic<unsigned long> counter{0};
			return counter.fetch_add(1, std::memory_order_relaxed);
		}

		template <typename T>
		inline unsigned long metatable_type_id() noexcept {
			// One id per distinct T: the function-local static is initialized
			// exactly once per instantiation (the linker merges the inline
			// template's static across TUs), so a given T always maps to the
			// same id for the lifetime of the process.
			static const unsigned long id = unique_metatable_id();
			return id;
		}
	} // namespace detail

	template <typename T>
	struct usertype_traits {
		static const std::string& name() {
			static const std::string& n = detail::short_demangle<T>();
			return n;
		}
		static const std::string& qualified_name() {
			static const std::string& q_n = detail::demangle<T>();
			return q_n;
		}
		static const std::string& metatable() {
			static const std::string m = std::string("sol.")
			     .append(detail::demangle<T>())
			     .append("#")
			     .append(std::to_string(detail::metatable_type_id<T>()));
			return m;
		}
		static const std::string& user_metatable() {
			static const std::string u_m = std::string("sol.")
			     .append(detail::demangle<T>())
			     .append("#")
			     .append(std::to_string(detail::metatable_type_id<T>()))
			     .append(".user");
			return u_m;
		}
		static const std::string& user_gc_metatable() {
			static const std::string u_g_m = std::string("sol.")
			     .append(detail::demangle<T>())
			     .append("#")
			     .append(std::to_string(detail::metatable_type_id<T>()))
			     .append(".user\xE2\x99\xBB");
			return u_g_m;
		}
		static const std::string& gc_table() {
			static const std::string g_t = std::string("sol.")
			     .append(detail::demangle<T>())
			     .append("#")
			     .append(std::to_string(detail::metatable_type_id<T>()))
			     .append(".\xE2\x99\xBB");
			return g_t;
		}
	};

} // namespace sol

#endif // SOL_USERTYPE_TRAITS_HPP
