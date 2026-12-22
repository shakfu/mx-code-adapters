// SPDX-License-Identifier: MIT
/* max_syntax.cpp -- see max_syntax.h. */

#include "max_syntax.h"

#include "mxcode/core/palette.h"
#include "mxcode/core/words.h"

#include <algorithm>

using namespace mxc;

namespace maxc {

void MaxSyntax::update(const std::string &t, int revision) {
	if (!set_text(t, revision) && !mTokens.empty())
		return;
	const Parsed p = parse(t);
	mOpenString = p.open_string;

	std::vector<int> roles(t.size(), RoleText);
	auto fill = [&](int a, int b, int role) { std::fill(roles.begin() + a, roles.begin() + b, role); };
	auto fill_value = [&](const Value &v, int role) {
		fill(v.start, v.end, t[(size_t)v.start] == '"' ? RoleString : role);
	};
	for (const Comment &c : p.comments)
		fill(c.start, c.end, RoleComment);
	for (int s : p.separators)
		fill(s, s + 1, RoleOperator);
	for (const Message &m : p.messages) {
		Scope scope = Scope::Patcher;
		const bool known = !m.named || scope_of(m.receiver.s, &scope);
		if (m.named)
			fill_value(m.receiver, RoleType);
		const int k = script_keyword(m);
		for (int i = 0; i < (int)m.values.size(); ++i) {
			const Value &v = m.values[(size_t)i];
			int role = v.type == Value::Symbol ? RoleText : RoleNumber;
			if (i < k)
				role = RoleKeyword; /* script, hidden */
			else if (i == k)
				role = find_entry(Scope::Script, v.s) ? RoleFunction : RoleText;
			else if (i == 0 && known && find_entry(scope, v.s))
				role = RoleBuiltin;
			fill_value(v, role);
		}
		if (k > 0 && k + 1 < (int)m.values.size())
			if (const Entry *e = find_entry(Scope::Script, m.values[(size_t)k].s))
				for (size_t a = 0; e->names[a] && (size_t)k + 1 + a < m.values.size(); ++a)
					if (e->names[a] != '.')
						fill_value(m.values[(size_t)k + 1 + a], RoleMeta);
	}

	mTokens.assign((size_t)line_count(), {});
	for (int l = 0; l < line_count(); ++l) {
		const int a = line_start(l), b = line_end(l);
		for (int i = a; i < b;) {
			int e = i + 1;
			while (e < b && roles[(size_t)e] == roles[(size_t)i])
				++e;
			mTokens[(size_t)l].push_back(Token{i - a, e - i, roles[(size_t)i]});
			i = e;
		}
	}
}

const std::vector<Token> &MaxSyntax::tokens(int line) {
	static const std::vector<Token> none;
	return line >= 0 && line < (int)mTokens.size() ? mTokens[(size_t)line] : none;
}

EvalSpan MaxSyntax::eval_span(int caret, int sel_start, int sel_end, EvalMode mode) const {
	if (mode != EvalModeBlock || (sel_start >= 0 && sel_end > sel_start))
		return Syntax::eval_span(caret, sel_start, sel_end, mode);
	auto blank = [&](int l) { return line_start(l) + line_indent(l) >= line_end(l); };
	int first = line_of(std::max(0, std::min(caret, (int)text().size())));
	if (blank(first))
		return {};
	int last = first;
	while (first > 0 && !blank(first - 1))
		--first;
	while (last + 1 < line_count() && !blank(last + 1))
		++last;
	EvalSpan s;
	s.start = line_start(first);
	s.end = line_end(last);
	return s;
}

std::vector<Mark> MaxSyntax::errors() const {
	if (mOpenString < 0)
		return {};
	return {Mark{mOpenString, mOpenString + 1, RoleError, "unclosed string"}};
}

std::vector<CompletionItem> complete(const std::string &text, int at, const std::vector<std::string> &objects) {
	std::vector<CompletionItem> out;
	auto add = [&](const std::string &name, const std::string &detail, int kind) {
		CompletionItem it;
		it.label = it.insert = name;
		it.detail = detail;
		it.kind = kind;
		out.push_back(it);
	};
	const Expect x = expect_at(text, at);
	for (Scope s : x.scopes)
		for (const Entry &e : entries(s))
			add(e.name, e.args, Words::KindFunction);
	if (x.receivers)
		for (const std::string &r : receivers())
			add(r, "<message>", Words::KindKeyword);
	if (x.objects)
		for (const std::string &o : objects)
			add(o, "", Words::KindText);
	return out;
}

} // namespace maxc
