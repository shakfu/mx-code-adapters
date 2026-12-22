// SPDX-License-Identifier: MIT
#include "max_message.h"
#include "test.h"

using namespace maxc;

/* "receiver|a b c" per message; the target patcher is "". */
static std::string show(const std::string &text) {
	std::string o;
	for (const Message &m : parse(text).messages) {
		o += (o.empty() ? "" : " / ") + m.receiver.s + "|";
		for (size_t i = 0; i < m.values.size(); ++i)
			o += (i ? " " : "") + m.values[i].s;
	}
	return o;
}

TEST(a_line_is_a_message_to_the_patcher) {
	CHECK_EQ(show("script delete a"), std::string("|script delete a"));
	CHECK_EQ(show("front\n\n  dirty \r\n"), std::string("|front / |dirty"));
	CHECK_EQ(show(""), std::string(""));
}

TEST(semicolon_names_the_receiver) {
	CHECK_EQ(show("; max preempt 1; foo 2"), std::string("max|preempt 1 / foo|2"));
	CHECK_EQ(show("front; max quit\ndirty"), std::string("|front / max|quit / |dirty"));
	CHECK_EQ(show(";max preempt 1;"), std::string("max|preempt 1"));
}

TEST(message_box_text_with_a_newline_after_the_semicolon) {
	CHECK_EQ(show(";\nmax preempt 1;\nmax clean"), std::string("max|preempt 1 / max|clean"));
}

TEST(known_receivers_may_start_a_line) {
	CHECK_EQ(show("max getversion\ndsp start\n#SM inportinfo a b\njitter parallel 0"),
			 std::string("max|getversion / dsp|start / #SM|inportinfo a b / jitter|parallel 0"));
	CHECK_EQ(show("title max"), std::string("|title max"));
	CHECK_EQ(show("\"max\" 1"), std::string("|max 1"));
}

TEST(comma_repeats_the_receiver) {
	CHECK_EQ(show("script hide a, script hide b"), std::string("|script hide a / |script hide b"));
	CHECK_EQ(show("; foo 1, 2; bar 3"), std::string("foo|1 / foo|2 / bar|3"));
	CHECK_EQ(show("; foo 1,"), std::string("foo|1"));
	CHECK_EQ(show(", front"), std::string("|front"));
}

TEST(a_receiver_without_a_message_is_kept) {
	CHECK_EQ(show("; foo"), std::string("foo|"));
	CHECK_EQ(show("max\nfront"), std::string("max| / |front"));
}

TEST(comments_start_a_word) {
	CHECK_EQ(show("// all\nfront // now"), std::string("|front"));
	CHECK_EQ(show("max launchbrowser http://a.b/c"), std::string("max|launchbrowser http://a.b/c"));
	CHECK_EQ(show("title \"a // b\""), std::string("|title a // b"));
}

TEST(value_types) {
	const Parsed p = parse("x 1 -2 1. -.5 1e3 - . 1a e5 \"7\" 99999999999999999999 1e");
	const std::vector<Value> &v = p.messages.at(0).values;
	const Value::Type want[] = {Value::Symbol, Value::Int, Value::Int, Value::Float, Value::Float,
								Value::Float, Value::Symbol, Value::Symbol, Value::Symbol, Value::Symbol,
								Value::Symbol, Value::Float, Value::Symbol};
	CHECK_EQ(v.size(), sizeof want / sizeof *want);
	for (size_t i = 0; i < v.size(); ++i)
		CHECK_EQ((int)v[i].type, (int)want[i]);
	CHECK_EQ(v[2].i, -2LL);
	CHECK_EQ(v[4].f, -0.5);
	CHECK_EQ(v[5].f, 1000.0);
}

TEST(strings_and_escapes) {
	CHECK_EQ(show("title \"a, b; c\""), std::string("|title a, b; c"));
	CHECK_EQ(show("title \"say \\\"hi\\\"\""), std::string("|title say \"hi\""));
	CHECK_EQ(show("title a\\, b \\$1 c\\ d"), std::string("|title a, b $1 c d"));
	CHECK_EQ(show("title \"C:\\dir\""), std::string("|title C:\\dir"));
	CHECK_EQ(show("title \"\""), std::string("|title "));
	CHECK_EQ(parse("title \"\"").messages.at(0).values.size(), (size_t)2);
	CHECK(parse("x \\1").messages.at(0).values.at(1).type == Value::Symbol);
}

TEST(unclosed_string) {
	CHECK_EQ(parse("title \"a\nb").open_string, 6);
	CHECK_EQ(parse("title \"a\nb\"").open_string, -1);
	CHECK_EQ(parse("title \"a\\\"").open_string, 6);
	CHECK_EQ(parse("// \"").open_string, -1);
}

static std::string objects(const std::string &text) {
	std::string o;
	for (const Value &v : object_names(parse(text).messages.at(0)))
		o += v.s + " ";
	return o;
}

TEST(object_names_of_script_messages) {
	CHECK_EQ(objects("script connect a 0 b 1"), std::string("a b "));
	CHECK_EQ(objects("script hidden connect a 0 b 1"), std::string("a b "));
	CHECK_EQ(objects("script offsetfrom a b 1 2 3"), std::string("a b "));
	CHECK_EQ(objects("script newdefault a 1 2 toggle"), std::string(""));
	CHECK_EQ(objects("script connect a"), std::string("a "));
	CHECK_EQ(objects("script"), std::string(""));
	CHECK_EQ(objects("; foo script delete a"), std::string(""));
}

static bool lacks(const std::string &text) { return lacks_reply_name(parse(text).messages.at(0)); }

TEST(queries_without_a_receive_name) {
	CHECK(lacks("max getversion"));
	CHECK(!lacks("max getversion foo"));
	CHECK(lacks("#SM inportinfo \"a port\""));
	CHECK(!lacks("#SM inportinfo"));
	CHECK(!lacks("#SM inportinfo a b"));
	CHECK(!lacks("max preempt"));
	CHECK(!lacks("; foo getversion"));
	CHECK(!lacks("getversion"));
}
