// SPDX-License-Identifier: MIT
/* max_repl.cpp -- a console for messages to Max and to patchers. Syntax:
 * max_message.h.
 *
 * Messages to a patcher go to the patcher object itself, as [thispatcher]
 * forwards them. What would leave thispatcher's outlets is lost, so `path` is
 * answered here and `window get...` is refused.
 *
 * Runs are deferred: a message can delete this box or its patcher (`dispose`,
 * `script delete`), and the box must not be on the call stack then. */

#include "mxcode/max/repl/mxrepl.h"

#include "ext_systhread.h"
#include "max_patcher.h"
#include "max_syntax.h"

#include <deque>

using namespace mxc;
using namespace mxc::repl;
using namespace maxc;

namespace {

/* Receives replies (it is bound to kReplyName) and console errors while a
 * message is sent. One per process, never freed: it outlives every box. */
struct t_bridge {
	t_object ob;
};
t_bridge *s_bridge = nullptr;
const char kReplyName[] = "max_repl_reply";

struct Job {
	long box;
	std::string code;
};
std::deque<Job> s_jobs; /* main thread only */
long s_active = 0;      /* the box whose message is being sent, or was sent last */
int s_sending = 0;      /* nesting: a message can open a modal dialog, which runs the queue */

void print(long box, Kind kind, const std::string &line) {
	if (t_mxrepl *x = find_box(box))
		x->st->tr.append(kind, line + "\n");
}

/* ---- the bridge's methods ---- */

void reply(const std::string &text) {
	if (!systhread_ismainthread())
		return;
	print(s_active, Kind::Result, text);
	if (!s_sending) /* an answer after the run */
		if (t_mxrepl *x = find_box(s_active))
			show_end(x);
}

void bridge_bang(t_bridge *) { reply("bang"); }
void bridge_int(t_bridge *, t_atom_long n) { reply(std::to_string((long long)n)); }
void bridge_float(t_bridge *, double f) {
	t_atom a;
	atom_setfloat(&a, f);
	reply(code_text(1, &a));
}
void bridge_list(t_bridge *, t_symbol *, long argc, t_atom *argv) { reply(code_text(argc, argv)); }
void bridge_anything(t_bridge *, t_symbol *s, long argc, t_atom *argv) {
	std::string t = argc && s == gensym("symbol") ? "" : sym_str(s);
	if (argc)
		t += (t.empty() ? "" : " ") + code_text(argc, argv);
	reply(t);
}

/* error_subscribe: called inside the console's post, on the posting thread. */
void bridge_error(t_bridge *, t_symbol *, long argc, t_atom *argv) {
	if (s_sending && systhread_ismainthread())
		print(s_active, Kind::Err, code_text(argc, argv));
}

void make_bridge() {
	t_class *c = class_new("max_repl_bridge", (method) nullptr, (method) nullptr, sizeof(t_bridge), 0L, 0);
	class_addmethod(c, (method)bridge_bang, "bang", 0);
	class_addmethod(c, (method)bridge_int, "int", A_LONG, 0);
	class_addmethod(c, (method)bridge_float, "float", A_FLOAT, 0);
	class_addmethod(c, (method)bridge_list, "list", A_GIMME, 0);
	class_addmethod(c, (method)bridge_anything, "anything", A_GIMME, 0);
	class_addmethod(c, (method)bridge_error, "error", A_GIMME, 0);
	class_register(CLASS_NOBOX, c);
	s_bridge = (t_bridge *)object_alloc(c);
	gensym(kReplyName)->s_thing = (t_object *)s_bridge;
}

/* ---- sending ---- */

t_atom to_atom(const Value &v) {
	t_atom a;
	if (v.type == Value::Int)
		atom_setlong(&a, (t_atom_long)v.i);
	else if (v.type == Value::Float)
		atom_setfloat(&a, v.f);
	else
		atom_setsym(&a, gensym(v.s.c_str()));
	return a;
}

/* `values` to `to`, selected as a message box does. */
void send(long box, t_object *to, const std::vector<Value> &values) {
	std::vector<t_atom> av;
	for (const Value &v : values)
		av.push_back(to_atom(v));
	t_symbol *s;
	size_t skip = 0;
	if (values[0].type == Value::Symbol) {
		s = atom_getsym(&av[0]);
		skip = 1;
	} else
		s = gensym(av.size() > 1 ? "list" : values[0].type == Value::Int ? "int" : "float");

	const long outer = s_active;
	s_active = box;
	if (!s_sending++)
		error_subscribe((t_object *)s_bridge);
	typedmess(to, s, (short)(av.size() - skip), av.data() + skip);
	if (!--s_sending)
		error_unsubscribe((t_object *)s_bridge);
	else
		s_active = outer;
}

/* `get<attribute>`, answered from the patcher's attributes. */
bool get_attribute(long box, t_object *patcher, const std::string &selector) {
	if (selector.compare(0, 3, "get") != 0 || selector.size() == 3)
		return false;
	t_symbol *name = gensym(selector.c_str() + 3);
	if (!object_attr_get(patcher, name))
		return false;
	long argc = 0;
	t_atom *argv = nullptr;
	object_attr_getvalueof(patcher, name, &argc, &argv);
	print(box, Kind::Result, argc && argv ? code_text(argc, argv) : "");
	if (argv)
		sysmem_freeptr(argv);
	return true;
}

void send_to_patcher(long box, t_mxrepl *x, Message m) {
	const std::string target = sym_str(x->target);
	t_object *p = find_patcher((t_object *)x, target);
	if (!p)
		return print(box, Kind::Err, "patcher '" + target + "' not found");
	if (m.values[0].type != Value::Symbol)
		return print(box, Kind::Err, "a message to a patcher starts with a name");
	const std::string selector = m.values[0].s;

	if (selector == "path") {
		const std::string path = sym_str(jpatcher_get_filepath(jpatcher_get_toppatcher(p)));
		return print(box, path.empty() ? Kind::Info : Kind::Result, path.empty() ? "not saved" : path);
	}
	if (selector == "window" && m.values.size() > 1 && m.values[1].s.compare(0, 3, "get") == 0)
		return print(box, Kind::Err, "window " + m.values[1].s + ": needs a thispatcher outlet; try getrect");
	if (m.values.size() == 1 && get_attribute(box, p, selector == "getbgcolor" ? "getlocked_bgcolor" : selector))
		return;
	if (selector == "bgcolor") /* as thispatcher does */
		m.values[0].s = "locked_bgcolor";

	/* Max ignores most unknown names without an error. */
	for (const Value &v : object_names(m))
		if (v.s.find("::") == std::string::npos && !find_object(p, v.s))
			print(box, Kind::Err, "no object named '" + v.s + "'");
	const int k = script_keyword(m);
	if (k > 0 && k < (int)m.values.size() && !find_entry(Scope::Script, m.values[(size_t)k].s))
		print(box, Kind::Info, "script " + m.values[(size_t)k].s + ": not a documented keyword");
	send(box, p, m.values);
}

void send_message(long box, t_mxrepl *x, Message m) {
	if (!m.named)
		return send_to_patcher(box, x, std::move(m));
	if (m.values.empty())
		return print(box, Kind::Err, "no message for '" + m.receiver.s + "'");
	t_object *to = gensym(m.receiver.s.c_str())->s_thing;
	if (!to || NOGOOD(to))
		return print(box, Kind::Err, "no receiver named '" + m.receiver.s + "'");
	if (lacks_reply_name(m)) {
		Value v;
		v.s = kReplyName;
		m.values.push_back(v);
	}
	send(box, to, m.values);
}

/* defer_low: one job. */
void run_job(t_bridge *, t_symbol *, short, t_atom *) {
	if (s_jobs.empty())
		return;
	const Job job = s_jobs.front();
	s_jobs.pop_front();
	for (const Message &m : parse(job.code).messages) {
		t_mxrepl *x = find_box(job.box); /* each message can delete it */
		if (!x)
			return;
		send_message(job.box, x, m);
	}
	if (t_mxrepl *x = find_box(job.box))
		show_end(x);
}

/* ---- the console's language ---- */

class MaxRepl : public Language {
  public:
	using Language::Language;

	std::unique_ptr<Syntax> make_syntax() override { return std::make_unique<MaxSyntax>(); }

	/* Ok without a target patcher too: messages to Max need none. */
	Link link() override { return Link::Ok; }
	std::string unlinked(Link) override { return ""; }

	std::string title_right() override {
		const std::string t = sym_str(x->target);
		return "patcher: " + (t.empty() ? "this" : t) + (find_patcher((t_object *)x, t) ? "" : " | not found");
	}

	Completeness completeness(const std::string &code) override {
		return parse(code).open_string >= 0 ? Completeness::Incomplete : Completeness::Complete;
	}

	RunStatus run(const std::string &code, Transcript &out) override {
		if (parse(code).open_string >= 0) {
			out.append(Kind::Err, "unclosed string\n");
			return RunStatus::Error;
		}
		s_jobs.push_back(Job{x->st->id, code});
		defer_low(s_bridge, (method)run_job, nullptr, 0, nullptr);
		return RunStatus::Ok;
	}

	int name_start(const std::string &text, int caret) override {
		const int at = Language::name_start(text, caret);
		mItems = complete(text, at, object_names_in(find_patcher((t_object *)x, sym_str(x->target))));
		return at;
	}
	std::vector<CompletionItem> names(const std::string &) override { return mItems; }
	/* Only where nothing else is known: an object's arguments. */
	bool local_words(const std::string &) override { return mItems.empty(); }

  private:
	std::vector<CompletionItem> mItems; /* for the word name_start() found */
};

} // namespace

void ext_main(void *r) {
	make_bridge();
	Spec s;
	s.name = "max_repl";
	s.color_labels[RoleKeyword] = "Script Keyword Color";
	s.color_labels[RoleFunction] = "Script Command Color";
	s.color_labels[RoleBuiltin] = "Message Color";
	s.color_labels[RoleType] = "Receiver Color";
	s.color_labels[RoleMeta] = "Script Argument Color";
	s.create = [](t_mxrepl *x) -> Language * { return new MaxRepl(x); };
	s.target_label = "Target Patcher"; /* not @patcher: that key embeds a subpatcher in a saved box */
	s.prompt = ">";
	s.continuation = ".";
	s.chars = kMaxChars;
	register_class(s);
}
