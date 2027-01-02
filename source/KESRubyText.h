//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESRubyText.h - the ruby on a story's text, as a script asks for it: taken off a range, and whether a reader sees one
//
//========================================================================================

#pragma once
#ifndef __KESRubyText_h__
#define __KESRubyText_h__

#include <string>
#include <vector>

#include "TextRange.h"		// TextIndex
#include "KESDoor.h"			// KES_API

class ITextModel;

namespace KESRubyText
{
	/** text.kesClearRuby() (2026-10-05): all thirty ruby attributes off [at, at+len) (ClearOverridesCmd, through a command) -
		what the tool ruby's own apply does before it writes. kSuccess, or why InDesign refused. */
	KES_API ErrorCode Clear(ITextModel* model, TextIndex at, int32 len);

	/** character.kesRubyOn / kesRubyBase (2026-10-05): whether a ruby a reader would SEE sits on the character at
		`at` - its reading holds something visible (HasVisible) and its paragraph's composer draws ruby (Drawn: rubyFlag can be
		on with nothing drawn) - and, when it does, the base text its run covers, UTF-8. */
	bool At(ITextModel* model, TextIndex at, std::string& outBaseUtf8);

	/** Whether the paragraph at `at` is set by a composer that DRAWS ruby and kenten: InDesign's two Japanese composers
		(Adobe Japanese Paragraph / Single-line Composer) - the two SnpPerformTextAttrRuby.cpp refuses to run without.
		Under any other (the Adobe, Single-line and World-Ready composers - measured 2026-12-16 on 21.6.1: the page's
		pixels the same with ruby or kenten on and off) both are stored and nothing is drawn. true when it cannot be read
		(nothing is claimed); false with outComposer naming the composer when it is known. */
	KES_API bool Drawn(ITextModel* model, TextIndex at, std::string* outComposer);

	/** Whether a reading (UTF-8) holds anything a person could see - a footnote's marker carries rubyFlag with a control
		character as its reading, by InDesign's own doing. */
	KES_API bool HasVisible(const std::string& utf8);

	/** The words whose ruby stands over their first character alone: per-character ruby (rubyType PER_CHARACTER_RUBY, InDesign's default) gives each
		character the part of the reading between two spaces, and a reading with none goes whole over the first (measured: whatever the order the
		values are given in). Said of a word with a kanji after its first character - kana there need no reading. In text order. */
	KES_API void OnFirstAlone(ITextModel* model, std::vector<RangeData>& out);
}

#endif // __KESRubyText_h__

// End, KESRubyText.h.
