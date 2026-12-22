// SPDX-License-Identifier: MIT
#include "max_syntax.h"
#include "mxcode/core/palette.h"
#include "test.h"

#include <algorithm>

using namespace maxc;

/* "text:role" for each token of `line` that is not plain text. */
static std::string roles(const std::string &text, int line = 0) {
	MaxSyntax s;
	s.update(text, 1);
	const std::string t = text.substr((size_t)s.line_start(line), (size_t)(s.line_end(line) - s.line_start(line)));
	std::string o;
	int at = 0;
	for (const mxc::Token &k : s.tokens(line)) {
		CHECK_EQ(k.col, at); /* no gaps */
		at += k.length;
		if (k.role != mxc::RoleText)
			o += t.substr((size_t)k.col, (size_t)k.length) + ":" + mxc::role_name(k.role) + " ";
	}
	CHECK_EQ(at, (int)t.size());
	return o;
}

TEST(highlight_script) {
	CHECK_EQ(roles("script connect a 0 b 1"),
			 std::string("script:keyword connect:function a:meta 0:number b:meta 1:number "));
	CHECK_EQ(roles("script hidden new a toggle"), std::string("script:keyword hidden:keyword new:function a:meta "));
	CHECK_EQ(roles("script nosuch a"), std::string("script:keyword "));
}

TEST(highlight_receivers) {
	CHECK_EQ(roles("; max preempt 1 // x"), std::string(";:operator max:type preempt:builtin 1:number // x:comment "));
	CHECK_EQ(roles("; foo preempt"), std::string(";:operator foo:type "));
	CHECK_EQ(roles("title \"a b\""), std::string("title:builtin \"a b\":string "));
}

TEST(highlight_a_string_over_two_lines) {
	CHECK_EQ(roles("title \"a\nb\" 1", 1), std::string("b\":string 1:number "));
}

TEST(update_after_an_edit) {
	MaxSyntax s;
	s.update("", 1);
	CHECK(s.tokens(0).empty());
	CHECK(s.tokens(5).empty());
	s.update("front\ndirty", 2);
	CHECK_EQ(s.tokens(1).size(), (size_t)1);
}

static std::string block(const std::string &t, int caret) {
	MaxSyntax s;
	s.update(t, 1);
	const mxc::EvalSpan e = s.eval_span(caret, caret, caret, mxc::EvalModeBlock);
	return e.has_value() ? t.substr((size_t)e.start, (size_t)(e.end - e.start)) : "";
}

TEST(block_is_the_paragraph) {
	const std::string t = "a\nb\n\nc\n";
	CHECK_EQ(block(t, 0), std::string("a\nb"));
	CHECK_EQ(block(t, 3), std::string("a\nb"));
	CHECK_EQ(block(t, 4), std::string(""));
	CHECK_EQ(block(t, 5), std::string("c"));
}

TEST(unclosed_string_is_marked) {
	MaxSyntax s;
	s.update("title \"a", 1);
	CHECK_EQ(s.errors().size(), (size_t)1);
	s.update("title \"a\"", 2);
	CHECK(s.errors().empty());
}

/* Whether `name` completes the word at the end of `text`. */
static bool offers(const std::string &text, const std::string &name) {
	const std::vector<mxc::CompletionItem> v = complete(text, (int)text.size(), {"osc"});
	return std::any_of(v.begin(), v.end(), [&](const mxc::CompletionItem &i) { return i.label == name; });
}

TEST(completion_follows_the_position) {
	CHECK(offers("", "script"));
	CHECK(offers("", "max"));
	CHECK(offers("front\n", "script"));
	CHECK(!offers("", "getversion"));
	CHECK(offers("max ", "getversion"));
	CHECK(offers("; max ", "getversion"));
	CHECK(offers("; ", "max"));
	CHECK(!offers("; ", "script"));
	CHECK(offers("max midi ", "portenable"));
	CHECK(offers("script ", "connect"));
	CHECK(offers("script hidden ", "connect"));
	CHECK(offers("script connect ", "osc"));
	CHECK(!offers("script connect a ", "osc"));
	CHECK(offers("script connect a 0 ", "osc"));
	CHECK(!offers("script new ", "osc"));
	CHECK(!offers("title \"", "script"));
	CHECK(!offers("// ", "script"));
	CHECK(offers("script hide a, ", "script"));
}
