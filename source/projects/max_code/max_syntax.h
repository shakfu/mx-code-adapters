// SPDX-License-Identifier: MIT
/* max_syntax.h -- highlighting and evaluation units for Max messages, from
 * parse() (max_message.h). Hand-written: the syntax is too flat for a grammar. */

#pragma once

#include "max_message.h"
#include "mxcode/core/completion_item.h"
#include "mxcode/syntax/syntax.h"

#include <string>
#include <vector>

namespace maxc {

class MaxSyntax : public mxc::Syntax {
  public:
	void update(const std::string &text, int revision) override;
	const std::vector<mxc::Token> &tokens(int line) override;
	/* Block: the paragraph (run of non-blank lines) around the caret. */
	mxc::EvalSpan eval_span(int caret, int sel_start, int sel_end, mxc::EvalMode mode) const override;
	std::vector<mxc::Mark> errors() const override; /* an unclosed string */

  private:
	std::vector<std::vector<mxc::Token>> mTokens;
	int mOpenString = -1;
};

/* Completions of the word that starts at `at`. `objects`: scripting names of
 * the target patcher. */
std::vector<mxc::CompletionItem> complete(const std::string &text, int at, const std::vector<std::string> &objects);

} // namespace maxc
