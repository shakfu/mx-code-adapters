// SPDX-License-Identifier: MIT
/* max_patcher.h -- finds objects and patchers by scripting name. Header-only:
 * max_code and max_repl both use it, and max_code_core has no Max dependency. */

#pragma once

#include "ext.h"
#include "ext_obex.h"
#include "jpatcher_api.h"

#include <string>
#include <vector>

namespace maxc {

inline std::string name_of(t_symbol *s) { return s && s->s_name ? s->s_name : ""; }

/* The box with that scripting name, or null. */
inline t_object *find_object(t_object *patcher, const std::string &name) {
	for (t_object *b = patcher ? jpatcher_get_firstobject(patcher) : nullptr; b; b = jbox_get_nextobject(b))
		if (!name.empty() && name_of(jbox_get_varname(b)) == name)
			return b;
	return nullptr;
}

inline std::vector<std::string> object_names_in(t_object *patcher) {
	std::vector<std::string> v;
	for (t_object *b = patcher ? jpatcher_get_firstobject(patcher) : nullptr; b; b = jbox_get_nextobject(b))
		if (const std::string n = name_of(jbox_get_varname(b)); !n.empty())
			v.push_back(n);
	return v;
}

/* From the patcher that holds `box`, follows a "::"-separated path of `parent`,
 * `top` and scripting names of subpatchers. "" is that patcher. Null when a
 * step does not exist. */
inline t_object *find_patcher(t_object *box, const std::string &path) {
	t_object *p = jbox_get_patcher(box);
	for (size_t i = 0; p && i < path.size();) {
		size_t e = path.find("::", i);
		if (e == std::string::npos)
			e = path.size();
		const std::string step = path.substr(i, e - i);
		i = e + 2;
		if (step == "parent")
			p = jpatcher_get_parentpatcher(p);
		else if (step == "top")
			p = jpatcher_get_toppatcher(p);
		else {
			t_object *b = find_object(p, step);
			t_object *o = b ? jbox_get_object(b) : nullptr;
			long index = 0;
			/* [p] and bpatcher hold the patcher itself; poly~ and others answer `subpatcher`. */
			p = !o ? nullptr
				: object_classname(o) == gensym("jpatcher") ? o
				: (t_object *)object_subpatcher(o, &index, nullptr);
		}
	}
	return p;
}

} // namespace maxc
