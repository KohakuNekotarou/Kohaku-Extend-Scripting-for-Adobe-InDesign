//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESRubyMarks.h - a manuscript's ruby marks made ruby: text.kesRubyMarks() tells what a text holds of them, and
//  text.kesRubyFromMarks() makes them ruby. How a mark is read is KESRubyMarkText.h's (Aozora Bunko's way); this is where the
//  document is read and written.
//
//  A script can do the same with rubyFlag, rubyString and remove(), a mark at a time from the last to the first; for the 714
//  marks of one short novel that took 48 seconds (measured 2026-12-29). Here it is one call and one step of undo.
//
//========================================================================================

#pragma once
#ifndef __KESRubyMarks_h__
#define __KESRubyMarks_h__

#include "IPMUnknown.h"

#include <string>

class IScript;
class IScriptRequestData;

namespace KESRubyMarks
{
	/** kesRubyMarks() on a story, a document (every story a person can reach) or a text (the marks that lie whole inside it):
		[[text, base, reading, why], ...] in text order. text is the whole mark as it stands, its bar with it. why is "" for one
		that kesRubyFromMarks makes ruby, or says why it leaves it. Nothing is changed. */
	ErrorCode List(IScriptRequestData* data, IScript* script, std::string& why);

	/** kesRubyFromMarks([leave], [titles too]) on the same: each mark's reading put over its base as ruby, and the marks, the
		reading in the text and the bar taken out - one step of undo, all of it or nothing. Answers what was left as it was, in
		kesRubyMarks' form. Refused before anything is changed where a paragraph's composer draws no ruby (the reading would be
		gone from the page), and undone where Track Changes keeps what is deleted. */
	ErrorCode Make(IScriptRequestData* data, IScript* script, std::string& why);
}

#endif // __KESRubyMarks_h__

// End, KESRubyMarks.h.
