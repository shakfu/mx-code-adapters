// SPDX-License-Identifier: MIT
/* max_message.h -- parses message-box text into messages. No Max dependency.
 *
 *   script new b toggle 10 10 15 0    a line is a message to the target patcher
 *   ; max preempt 1; dsp start        `;` names a receiver, as in a message box
 *   max preempt 1                     same: max, dsp, jitter and #SM may start a line
 *   script hide a, script hide b      `,` repeats the receiver
 *   // comment                        at the start of a word, so URLs are safe
 *
 * The one departure from a message box: a newline ends a message. */

#pragma once

#include "mxcode/core/chars.h"

#include <string>
#include <vector>

namespace maxc {

/* Any byte that does not end a word in a message box. */
extern const mxc::WordChars kMaxChars;

struct Value {
	enum Type { Int, Float, Symbol } type = Symbol;
	long long i = 0;
	double f = 0;
	std::string s; /* the text, unescaped, for every type */
	int start = 0, end = 0; /* source bytes */
};

struct Message {
	bool named = false; /* false: to the target patcher */
	Value receiver;     /* when named */
	std::vector<Value> values;
};

struct Comment {
	int start, end;
};

struct Parsed {
	std::vector<Message> messages;
	std::vector<Comment> comments;
	std::vector<int> separators; /* offsets of `;` and `,` */
	int open_string = -1;        /* offset of an unclosed quote */

	/* State at the end of the text, for completion. */
	Message tail;               /* the unfinished message, maybe empty */
	bool want_receiver = false; /* after `;` */
	bool in_comment = false;
};

Parsed parse(const std::string &text);

/* ---- vocabulary ---- */

enum class Scope { Patcher, Script, Max, Dsp, Jitter, Sm, Midi };

struct Entry {
	const char *name;
	const char *args; /* "<required> [optional]" */
	/* Script only. One character per argument: v = existing object's scripting
	 * name, n = a name the message assigns, . = other. */
	const char *names = "";
};

const std::vector<Entry> &entries(Scope s);
const Entry *find_entry(Scope s, const std::string &name); /* null when undocumented */

/* Scope of a named receiver's messages; false when it has no vocabulary. */
bool scope_of(const std::string &receiver, Scope *out);
const std::vector<std::string> &receivers(); /* those with a vocabulary */

/* Index in `m.values` of the script keyword, after `script` and `hidden`; -1
 * when `m` is not a script message. May equal values.size(). */
int script_keyword(const Message &m);
/* The existing objects a script message refers to. */
std::vector<Value> object_names(const Message &m);
/* True when `m` queries Max and lacks the name of the `receive` to answer. */
bool lacks_reply_name(const Message &m);

/* What can complete the word that starts at `at`. */
struct Expect {
	std::vector<Scope> scopes;
	bool receivers = false;
	bool objects = false; /* scripting names of the target patcher */
};
Expect expect_at(const std::string &text, int at);

} // namespace maxc
