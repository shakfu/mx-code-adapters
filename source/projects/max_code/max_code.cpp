// SPDX-License-Identifier: MIT
/* max_code.cpp -- an editor for messages to Max and to patchers. Emits
 * `run <text>`, which a connected [max_repl] executes.
 *
 *   bang          run the whole script
 *   read [path]   load a script, as setting @file does; a dialog without a path
 *   write [path]  save it; without a path to @file, or by a dialog when unset */

#include "mxcode/max/mxcode.h"

#include "ext_systhread.h"
#include "mxcode/core/paths.h"

#include "max_patcher.h"
#include "max_syntax.h"

namespace {

class MaxCode : public mxc::Language {
  public:
	using Language::Language;
	mxc::Syntax &syntax() override { return mSyntax; }

	bool complete(bool trigger_only) override {
		const std::string &t = x->st->ed.text();
		const int caret = x->st->ed.caret();
		int at = caret;
		while (at > 0 && maxc::kMaxChars.tail(t[(size_t)at - 1]))
			--at;
		std::vector<mxc::CompletionItem> items =
			maxc::complete(t, at, maxc::object_names_in(jbox_get_patcher((t_object *)x)));
		return items.empty() ? Language::complete(trigger_only) : mxc::open_completion(x, std::move(items));
	}

  private:
	maxc::MaxSyntax mSyntax;
};

/* ---- messages, on the main thread ---- */

void do_bang(t_mxcode *x, t_symbol *, short, t_atom *) {
	const std::string text = x->st->ed.text();
	if (text.empty())
		return;
	mxc::EvalSpan sp;
	sp.start = 0;
	sp.end = (int)text.size();
	mxc::flash(x, sp);
	x->lang->emit(text, sp, mxc::EvalModeDocument, 0);
}

void set_file(t_mxcode *x, const std::string &path) {
	object_attr_setsym(x, gensym("file"), gensym(path.c_str()));
	if (t_object *p = jbox_get_patcher((t_object *)x))
		jpatcher_set_dirty(p, 1);
}

void do_read(t_mxcode *x, t_symbol *, short argc, t_atom *argv) {
	const std::string name = mxc::join_atoms(argc, argv);
	if (name.empty())
		return mxc::menu_load(x);
	/* Checked first: a failed read must not leave @file on the wrong path. */
	const std::string path = mxc::resolve(gensym(name.c_str()));
	std::string text;
	if (!mxc::read_file(path, &text)) {
		object_error((t_object *)x, "cannot read %s", path.c_str());
		return;
	}
	const long autoload = x->autoload;
	x->autoload = 1; /* setting @file reads it */
	set_file(x, name);
	x->autoload = autoload;
	x->st->write_pending = false;
}

void do_write(t_mxcode *x, t_symbol *, short argc, t_atom *argv) {
	const std::string name = mxc::join_atoms(argc, argv);
	if (name.empty())
		return mxc::menu_save(x);
	/* No search path: a bare name could overwrite any file Max finds. */
	const std::string path =
		mxc::expand_home(mxc::home_dir(), mxc::posix_path(mxc::unquote(name)));
	if (!mxc::is_absolute_path(path)) {
		object_error((t_object *)x, "write: needs an absolute path, not %s", path.c_str());
		return;
	}
	if (!mxc::write_file(path, x->st->ed.text())) {
		object_error((t_object *)x, "cannot write %s", path.c_str());
		return;
	}
	object_post((t_object *)x, "wrote %s", path.c_str());
	x->st->write_pending = false;
	x->st->no_reload = true;
	set_file(x, path);
	x->st->no_reload = false;
}

/* At once on the main thread, so `read a.txt, bang` runs a.txt; from the
 * scheduler defer_low, which keeps that order. */
using Fn = void (*)(t_mxcode *, t_symbol *, short, t_atom *);
void on_main(t_mxcode *x, Fn fn, long argc, t_atom *argv) {
	if (systhread_ismainthread())
		fn(x, nullptr, (short)argc, argv);
	else
		defer_low(x, (method)fn, nullptr, (short)argc, argv);
}

void max_code_bang(t_mxcode *x) { on_main(x, do_bang, 0, nullptr); }
void max_code_read(t_mxcode *x, t_symbol *, long argc, t_atom *argv) { on_main(x, do_read, argc, argv); }
void max_code_write(t_mxcode *x, t_symbol *, long argc, t_atom *argv) { on_main(x, do_write, argc, argv); }

void init(t_class *c) {
	class_addmethod(c, (method)max_code_bang, "bang", 0);
	class_addmethod(c, (method)max_code_read, "read", A_GIMME, 0);
	class_addmethod(c, (method)max_code_write, "write", A_GIMME, 0);
}

} // namespace

void ext_main(void *r) {
	mxc::Spec s;
	s.name = "max_code";
	s.color_labels[mxc::RoleKeyword] = "Script Keyword Color";
	s.color_labels[mxc::RoleFunction] = "Script Command Color";
	s.color_labels[mxc::RoleBuiltin] = "Message Color";
	s.color_labels[mxc::RoleType] = "Receiver Color";
	s.color_labels[mxc::RoleMeta] = "Script Argument Color";
	s.create = [](t_mxcode *x) -> mxc::Language * { return new MaxCode(x); };
	s.init = init;
	s.label = "max";
	s.ext = "txt";
	s.eval_selector = "run";
	s.outlet_assist = "run <text>, for max_repl";
	s.chars = maxc::kMaxChars;
	mxc::register_class(s);
}
