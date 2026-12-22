// SPDX-License-Identifier: MIT
/* max_message.cpp -- see max_message.h. */

#include "max_message.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>

namespace maxc {

namespace {

bool space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
bool word_char(char c) { return c && !space(c) && c != ';' && c != ',' && c != '"'; }
bool digit(char c) { return c >= '0' && c <= '9'; }

/* Characters a backslash makes literal; before any other it stays, as in "C:\dir". */
bool escapable(char c) { return c && std::strchr(" ;,$\"\\", c); }

/* -?digits, or a decimal with a point or an exponent. */
void classify(Value *v) {
	const std::string &s = v->s;
	size_t i = !s.empty() && s[0] == '-' ? 1 : 0;
	size_t digits = 0;
	bool real = false;
	for (; i < s.size() && (digit(s[i]) || (s[i] == '.' && !real)); ++i) {
		if (s[i] == '.')
			real = true;
		else
			++digits;
	}
	if (!digits)
		return;
	if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
		++i;
		if (i < s.size() && (s[i] == '+' || s[i] == '-'))
			++i;
		if (i >= s.size())
			return;
		for (; i < s.size() && digit(s[i]); ++i)
			;
		real = true;
	}
	if (i != s.size())
		return;
	if (!real) {
		errno = 0;
		v->i = std::strtoll(s.c_str(), nullptr, 10);
		real = errno == ERANGE;
	}
	v->type = real ? Value::Float : Value::Int;
	v->f = std::strtod(s.c_str(), nullptr);
}

} // namespace

const mxc::WordChars kMaxChars{word_char, word_char};

Parsed parse(const std::string &t) {
	Parsed p;
	Message &m = p.tail;
	const size_t n = t.size();

	auto finish = [&](bool keep_receiver) {
		Message next;
		if (keep_receiver) {
			next.named = m.named;
			next.receiver = m.receiver;
		}
		/* A receiver with no message is kept: the caller reports it. */
		if (!m.values.empty() || (m.named && !keep_receiver))
			p.messages.push_back(m);
		m = next;
	};
	bool after_comma = false; /* `; foo a,` leaves a tail with a receiver and no values */
	auto end_message = [&] {
		if (after_comma && m.values.empty())
			m = Message();
		finish(false);
		after_comma = false;
	};

	size_t i = 0;
	while (i < n) {
		const char c = t[i];
		if (c == '\n') {
			if (!p.want_receiver)
				end_message();
			++i;
		} else if (space(c)) {
			++i;
		} else if (c == ';') {
			end_message();
			p.want_receiver = true;
			p.separators.push_back((int)i++);
		} else if (c == ',') {
			finish(true);
			after_comma = true;
			p.separators.push_back((int)i++);
		} else if (c == '/' && i + 1 < n && t[i + 1] == '/') {
			const size_t a = i;
			while (i < n && t[i] != '\n')
				++i;
			p.comments.push_back(Comment{(int)a, (int)i});
			p.in_comment = i == n;
		} else {
			Value v;
			v.start = (int)i;
			const bool quoted = c == '"';
			bool closed = !quoted, escaped = false;
			if (quoted)
				++i;
			for (; i < n; ++i) {
				if (t[i] == '\\' && i + 1 < n && escapable(t[i + 1])) {
					v.s += t[++i];
					escaped = true;
				} else if (quoted && t[i] == '"') {
					closed = true;
					++i;
					break;
				} else if (!quoted && !word_char(t[i]))
					break;
				else
					v.s += t[i];
			}
			v.end = (int)i;
			if (!closed)
				p.open_string = v.start;
			if (!quoted && !escaped)
				classify(&v);

			Scope scope;
			if (p.want_receiver || (!quoted && !m.named && m.values.empty() && !after_comma && scope_of(v.s, &scope))) {
				m.named = true;
				m.receiver = v;
				p.want_receiver = false;
			} else
				m.values.push_back(v);
		}
	}
	const Message tail = m;
	end_message();
	m = tail;
	return p;
}

/* ---- vocabulary ----
 * From docs.cycling74.com: userguide/controlling_max_with_messages and
 * reference/thispatcher (Max 9.2). */

namespace {

const std::vector<Entry> kPatcher = {
	{"script", "<keyword> ..."},
	{"clean", ""},
	{"dirty", ""},
	{"dispose", ""},
	{"front", ""},
	{"loadbang", ""},
	{"lockdown", ""},
	{"locked", "<0/1>"},
	{"path", ""},
	{"presentation", "<0/1>"},
	{"showparameterwindow", "<0/1>"},
	{"title", "<name>"},
	{"topmost", "<0/1>"},
	{"write", ""},
	{"window", "<flags|size|exec|...>"},
};

const std::vector<Entry> kScript = {
	{"bringtofront", "<var>", "v"},
	{"class", "<var> <class> [args]", "n"},
	{"connect", "<var> <outlet> <var> <inlet>", "v.v."},
	{"connectcolor", "<var> <outlet> <var> <inlet> <color>", "v.v.."},
	{"delete", "<var>", "v"},
	{"disconnect", "<var> <outlet> <var> <inlet>", "v.v."},
	{"hidden", "<new|connect ...>"},
	{"hide", "<var>", "v"},
	{"ignoreclick", "<var>", "v"},
	{"move", "<var> <x> <y>", "v"},
	{"new", "<var> <creation message>", "n"},
	{"newdefault", "<var> <x> <y> <class> [args]", "n"},
	{"nth", "<var> <class> <index>", "n"},
	{"offset", "<var> <dx> <dy>", "v"},
	{"offsetfrom", "<var> <target> <top-left 0/1> <dx> <dy>", "vv"},
	{"respondtoclick", "<var>", "v"},
	{"selected", "<var>", "n"},
	{"send", "<var> <message>", "v"},
	{"sendbox", "<var> <message>", "v"},
	{"sendtoback", "<var>", "v"},
	{"show", "<var>", "v"},
	{"size", "<var> <width> <height>", "v"},
};

const std::vector<Entry> kMax = {
	{"buildcollective", "<patcher> <outputfile>"},
	{"checkpreempt", "<receive>"},
	{"clean", ""},
	{"clearmaxwindow", ""},
	{"closefile", "<patcher>"},
	{"crash", ""},
	{"db.exportmetadata", "[filename]"},
	{"db.importmetadata", "[filename]"},
	{"db.reset", ""},
	{"debug", "<0/1>"},
	{"disablevirtualmididestinations", "<0/1>"},
	{"enablepathcache", "<0/1>"},
	{"externaleditor", "<editor>"},
	{"externs", ""},
	{"fileformat", "<extension> <filetype>"},
	{"fixwidthratio", "<ratio>"},
	{"getarch", "<receive>"},
	{"getdefaultpatcherheight", "<receive>"},
	{"getdefaultpatcherwidth", "<receive>"},
	{"getenablepathcache", "<receive>"},
	{"geteventinterval", "<receive>"},
	{"getfixwidthratio", "<receive>"},
	{"getpollthrottle", "<receive>"},
	{"getqueuethrottle", "<receive>"},
	{"getrefreshrate", "<receive>"},
	{"getruntime", "<receive>"},
	{"getslop", "<receive>"},
	{"getsysqelemthrottle", "<receive>"},
	{"getsystem", "<receive>"},
	{"getversion", "<receive>"},
	{"hidecursor", ""},
	{"hidemenubar", ""},
	{"htmlref", "<filename>"},
	{"launchbrowser", "<url>"},
	{"maxcharheightforsubpixelantialiasing", "<points>"},
	{"maxinwmenu", "<0/1>"},
	{"maxwindow", ""},
	{"midi", "<message> ..."},
	{"midilist", ""},
	{"notypeinfo", "<0/1>"},
	{"objectfile", "<object> <filename> [helpname] [helptab]"},
	{"openfile", "<name> <filename>"},
	{"paths", ""},
	{"preempt", "<0/1>"},
	{"pupdate", "<x> <y>"},
	{"purgemididevices", ""},
	{"quit", ""},
	{"refresh", ""},
	{"refreshrate", "<fps>"},
	{"relaunchmax", ""},
	{"runtime", "<0/1> <message>"},
	{"sendapppath", "<receive>"},
	{"sendinterval", "<receive>"},
	{"setdefaultpatcherheight", "<height>"},
	{"setdefaultpatcherwidth", "<width>"},
	{"seteventinterval", "<ms>"},
	{"setmirrortoconsole", "<0/1>"},
	{"setmixergbitmode", "<0/1/2>"},
	{"setmixerlatency", "<ms>"},
	{"setmixerparallel", "<0/1>"},
	{"setmixerramptime", "<ms>"},
	{"setpollthrottle", "<events>"},
	{"setqueuethrottle", "<events>"},
	{"setsleep", "<60ths>"},
	{"setslop", "<ms>"},
	{"setsysqelemthrottle", "<events>"},
	{"showcursor", ""},
	{"showmenubar", ""},
	{"size", ""},
	{"system", "<windows|macintosh> <message>"},
	{"useexternaleditor", "<0/1>"},
	{"useslowbutcompletesearching", "<0/1>"},
};

const std::vector<Entry> kDsp = {
	{"cpulimit", "<0-100>"},
	{"inremap", "<physical> <logical>"},
	{"iovs", "<size>"},
	{"open", ""},
	{"outremap", "<physical> <logical>"},
	{"set", "<0/1>"},
	{"setdriver", "<index|name> [subdriver]"},
	{"sigvs", "<size>"},
	{"sr", "<hz>"},
	{"start", ""},
	{"status", ""},
	{"stop", ""},
	{"takeover", "<0/1>"},
	{"timecode", "<0/1>"},
	{"wclose", ""},
};

const std::vector<Entry> kJitter = {
	{"cursor", "<0/1>"},
	{"html_ref", "<object>"},
	{"javaload", "<0/1>"},
	{"launch_browser", "<url>"},
	{"menubar", "<0/1>"},
	{"parallel", "<0/1>"},
	{"parallelthreads", "<count>"},
	{"parallelthresh", "<cells>"},
	{"pollthrottle", "<events>"},
	{"queuethrottle", "<events>"},
};

const std::vector<Entry> kSm = {
	{"createinport", "<port> <driver>"},
	{"createoutport", "<port> <driver>"},
	{"deleteinport", "<port> <driver>"},
	{"deleteoutport", "<port> <driver>"},
	{"driver", "<loadbank|reverb|latency> ..."},
	{"inportinfo", "<port> <receive>"},
	{"outportinfo", "<port> <receive>"},
};

const std::vector<Entry> kMidi = {
	{"portabbrev", "<innum|outnum> <port> <0-26>"},
	{"portenable", "<port> <0/1> <in 0/out 1>"},
	{"portoffset", "<innum|outnum> <port> <offset>"},
};

} // namespace

const std::vector<Entry> &entries(Scope s) {
	switch (s) {
	case Scope::Script: return kScript;
	case Scope::Max: return kMax;
	case Scope::Dsp: return kDsp;
	case Scope::Jitter: return kJitter;
	case Scope::Sm: return kSm;
	case Scope::Midi: return kMidi;
	default: return kPatcher;
	}
}

const Entry *find_entry(Scope s, const std::string &name) {
	for (const Entry &e : entries(s))
		if (name == e.name)
			return &e;
	return nullptr;
}

const std::vector<std::string> &receivers() {
	static const std::vector<std::string> v = {"max", "dsp", "jitter", "#SM"};
	return v;
}

bool scope_of(const std::string &r, Scope *out) {
	static const Scope scopes[] = {Scope::Max, Scope::Dsp, Scope::Jitter, Scope::Sm};
	for (size_t i = 0; i < receivers().size(); ++i)
		if (r == receivers()[i]) {
			*out = scopes[i];
			return true;
		}
	return false;
}

int script_keyword(const Message &m) {
	if (m.named || m.values.empty() || m.values[0].s != "script")
		return -1;
	return m.values.size() > 1 && m.values[1].s == "hidden" ? 2 : 1;
}

std::vector<Value> object_names(const Message &m) {
	std::vector<Value> out;
	const int k = script_keyword(m);
	if (k < 0 || k >= (int)m.values.size())
		return out;
	if (const Entry *e = find_entry(Scope::Script, m.values[(size_t)k].s))
		for (size_t a = 0; e->names[a] && (size_t)k + 1 + a < m.values.size(); ++a)
			if (e->names[a] == 'v')
				out.push_back(m.values[(size_t)k + 1 + a]);
	return out;
}

bool lacks_reply_name(const Message &m) {
	Scope s;
	if (!m.named || m.values.empty() || !scope_of(m.receiver.s, &s))
		return false;
	const Entry *e = find_entry(s, m.values[0].s);
	const char *r = e ? std::strstr(e->args, "<receive>") : nullptr;
	if (!r)
		return false;
	size_t before = 0; /* arguments ahead of the receive name */
	for (const char *q = e->args; q < r; ++q)
		before += *q == '<';
	return m.values.size() == 1 + before;
}

Expect expect_at(const std::string &text, int at) {
	Expect x;
	const Parsed p = parse(text.substr(0, (size_t)at));
	if (p.in_comment || p.open_string >= 0)
		return x;
	const Message &m = p.tail;
	if (p.want_receiver) {
		x.receivers = true;
	} else if (m.named) {
		Scope s;
		if (scope_of(m.receiver.s, &s)) {
			if (m.values.empty())
				x.scopes.push_back(s);
			else if (s == Scope::Max && m.values.size() == 1 && m.values[0].s == "midi")
				x.scopes.push_back(Scope::Midi);
		}
	} else if (m.values.empty()) {
		x.scopes.push_back(Scope::Patcher);
		x.receivers = true;
	} else if (const int k = script_keyword(m); k > 0) {
		const int n = (int)m.values.size();
		if (n <= k)
			x.scopes.push_back(Scope::Script);
		else if (const Entry *e = find_entry(Scope::Script, m.values[(size_t)k].s)) {
			const size_t a = (size_t)(n - k - 1);
			x.objects = a < std::strlen(e->names) && e->names[a] == 'v';
		}
	}
	return x;
}

} // namespace maxc
