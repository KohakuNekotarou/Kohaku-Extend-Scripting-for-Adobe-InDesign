//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESRubyMarkText.h - ruby written out in text, as a manuscript writes it: a bar, a base, and its reading in book title
//  marks - Aozora Bunko's way (https://www.aozora.gr.jp/annotation/etc.html).
//
//  WITH NO BAR, AOZORA BUNKO'S RULE: the run of one kind of character just before the reading is the base (BaseKindOf), each
//  character with the marks it carries (IsAttachedMark). So the title of a book in a body text, which stands in the same marks,
//  reads as ruby over the hiragana before it: MayBeTitle tells such a one, and KESRubyMarks leaves it as it is unless told.
//
//  STD ONLY: its test runs outside InDesign, and another plug-in takes these
//  same rules from here.
//
//========================================================================================

#pragma once
#ifndef __KESRubyMarkText_h__
#define __KESRubyMarkText_h__

#include <cstddef>
#include <string>
#include <vector>

namespace KESRubyMarkText
{
	// U+300A and U+300B: the reading's marks. U+FF5C or U+007C: the bar.
	const char32_t kMarkOpen = 0x300A;
	const char32_t kMarkClose = 0x300B;

	inline bool IsBar(char32_t c)
	{
		return c == 0xFF5C || c == 0x007C;
	}

	/** The spaces a reading is parted by, and is not made of. */
	inline bool IsSpace(char32_t c)
	{
		return c == 0x20 || c == 0x3000 || c == 0x09;
	}

	/** Kanji, and the characters Aozora Bunko counts as kanji though JIS does not (U+3005, U+3006, U+3007, U+30F6; U+4EDD is one
		already). */
	inline bool IsKanji(char32_t c)
	{
		return (c >= 0x3400 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0x20000 && c <= 0x3FFFF)
			|| c == 0x3005 || c == 0x3006 || c == 0x3007 || c == 0x30F6;
	}

	/** The kinds a base with no bar is a run of (Aozora Bunko's): kanji (IsKanji); hiragana with its iteration marks; katakana with
		the prolonged sound mark and its iteration marks (U+30F6 is kanji's, above); full-width letters and digits; ASCII letters
		and digits. Anything else - a bracket, a space, the middle dot, half-width katakana - is no base: a bar says where such a
		base starts. */
	enum BaseKind { kNoBase = 0, kKanjiBase, kHiraganaBase, kKatakanaBase, kFullWidthBase, kAsciiBase };

	inline BaseKind BaseKindOf(char32_t c)
	{
		if (IsKanji(c))
			return kKanjiBase;
		if ((c >= 0x3041 && c <= 0x3096) || c == 0x309D || c == 0x309E)
			return kHiraganaBase;
		if ((c >= 0x30A1 && c <= 0x30FA) || c == 0x30FC || c == 0x30FD || c == 0x30FE)
			return kKatakanaBase;
		if ((c >= 0xFF10 && c <= 0xFF19) || (c >= 0xFF21 && c <= 0xFF3A) || (c >= 0xFF41 && c <= 0xFF5A))
			return kFullWidthBase;
		if ((c >= 0x30 && c <= 0x39) || (c >= 0x41 && c <= 0x5A) || (c >= 0x61 && c <= 0x7A))
			return kAsciiBase;
		return kNoBase;
	}

	/** No mark runs over these, InDesign's own marks in the text: every character below U+0020 (a paragraph's end, a forced line
		break, a tab, a table's anchor and its continuation, a footnote's reference, a page number or a text variable, a section
		name), U+FEFF (an XML tag's mark, a note's anchor) and U+E02C (kTextChar_IndexMarker - the one private use character
		InDesign keeps in the text; the DOM reads it as U+FEFF). The rest of the private use area is a gaiji font's, a person's
		text. An anchored object's U+FFFC stops nothing: InDesign's own Find/Change finds a warichu with one inside as one match. */
	inline bool StopsMark(char32_t c)
	{
		return c < 0x20 || c == 0xFEFF || c == 0xE02C;
	}

	/** A mark that goes with the character before it, of whatever kind that one is: a variation selector (U+FE00..U+FE0F, and the
		ideographic ones U+E0100..U+E01EF - the text holds one as a character of its own after its kanji), the combining voiced and
		semi-voiced sound marks (U+3099, U+309A) and the combining marks a letter carries. */
	inline bool IsAttachedMark(char32_t c)
	{
		return (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0xE0100 && c <= 0xE01EF) || c == 0x3099 || c == 0x309A
			|| (c >= 0x0300 && c <= 0x036F) || (c >= 0x1AB0 && c <= 0x1AFF) || (c >= 0x1DC0 && c <= 0x1DFF)
			|| (c >= 0x20D0 && c <= 0x20FF) || (c >= 0xFE20 && c <= 0xFE2F);
	}

	struct MarkPlace
	{
		size_t	first;		// the bar, or the base when there is none
		size_t	baseStart;
		size_t	open;		// the opening mark; the base ends here
		size_t	close;		// the closing mark
	};

	/** Why the reading at `open` is no mark (MarkAtOpen's outFault). */
	enum MarkFault
	{
		kMarkRead = 0,
		kMarkNotClosed,			// no closing mark before the line ends or another reading opens
		kMarkEmpty,				// nothing between the marks but spaces
		kMarkBarWithoutBase,	// a bar right before the reading
		kMarkWithoutBase		// no bar, and no character of a base's kind right before the reading
	};

	/** The mark whose reading opens at `open`, if it is one: a reading of something, closed before the line ends, after a base -
		the text from a bar since the last mark (the bar's reach), or else the run of one kind just before it (BaseKindOf), each
		character of it with the marks it carries. outFault, when given: why it is not one. */
	inline bool MarkAtOpen(const std::u32string& text, size_t open, MarkPlace& out, MarkFault* outFault = nullptr)
	{
		const auto fault = [outFault](MarkFault why) -> bool
		{
			if (outFault != nullptr)
				*outFault = why;
			return why == kMarkRead;
		};
		size_t close = open + 1;
		while (close < text.size() && text[close] != kMarkClose && text[close] != kMarkOpen && !StopsMark(text[close]))
			++close;
		if (close >= text.size() || text[close] != kMarkClose)
			return fault(kMarkNotClosed);
		size_t said = open + 1;
		while (said < close && IsSpace(text[said]))
			++said;
		if (said == close)
			return fault(kMarkEmpty);
		size_t back = open;
		while (back > 0 && !IsBar(text[back - 1]) && text[back - 1] != kMarkClose && text[back - 1] != kMarkOpen && !StopsMark(text[back - 1]))
			--back;
		if (back > 0 && IsBar(text[back - 1]))
		{
			if (back == open)
				return fault(kMarkBarWithoutBase);
			out.first = back - 1;
			out.baseStart = back;
		}
		else
		{
			// The character right before the reading, past the marks it carries, says the kind; each one of that kind before it,
			// with its marks, is the base too (a mark at the text's head goes with nothing: the run ends).
			size_t base = open;
			while (base > 0 && IsAttachedMark(text[base - 1]))
				--base;
			const BaseKind kind = (base > 0) ? BaseKindOf(text[base - 1]) : kNoBase;
			if (kind == kNoBase)
				return fault(kMarkWithoutBase);
			--base;
			for (;;)
			{
				size_t before = base;
				while (before > 0 && IsAttachedMark(text[before - 1]))
					--before;
				if (before == 0 || BaseKindOf(text[before - 1]) != kind)
					break;
				base = before - 1;
			}
			out.first = base;
			out.baseStart = base;
		}
		out.open = open;
		out.close = close;
		return fault(kMarkRead);
	}

	/** Whether what was read as a mark may be a title in a sentence: no bar, and hiragana right before it. A manuscript seldom
		gives hiragana a reading, and one that does can say so with a bar. */
	inline bool MayBeTitle(const std::u32string& text, const MarkPlace& mark)
	{
		return mark.first == mark.baseStart && mark.baseStart < text.size() && BaseKindOf(text[mark.baseStart]) == kHiraganaBase;
	}

	/** One ruby of a mark: the characters it stands over - `start` counted in the text the mark was read in - and its reading. */
	struct Run
	{
		size_t			start;
		size_t			length;
		bool			oneCharacter;	// one, with the marks it carries: mono ruby; more: a group
		std::u32string	reading;
	};

	/** The rubies of one mark: one over the whole base; or, when the reading's words, parted by spaces, are as many as the base's
		characters, one over each - InDesign's own way of writing ruby a character at a time. The spaces at a reading's ends are
		none of it. */
	inline void RunsOf(const std::u32string& text, const MarkPlace& mark, std::vector<Run>& out)
	{
		out.clear();
		std::vector<size_t> starts;		// each character of the base, the marks it carries left out
		for (size_t k = mark.baseStart; k < mark.open; ++k)
			if (starts.empty() || !IsAttachedMark(text[k]))
				starts.push_back(k);
		size_t from = mark.open + 1, to = mark.close;
		while (from < to && IsSpace(text[from]))
			++from;
		while (to > from && IsSpace(text[to - 1]))
			--to;
		std::vector<std::u32string> words;
		for (size_t k = from; k < to; )
		{
			size_t end = k;
			while (end < to && !IsSpace(text[end]))
				++end;
			words.push_back(std::u32string(text, k, end - k));
			while (end < to && IsSpace(text[end]))
				++end;
			k = end;
		}
		if (starts.empty() || words.empty())
			return;
		if (words.size() > 1 && words.size() == starts.size())
		{
			for (size_t w = 0; w < words.size(); ++w)
			{
				const size_t end = (w + 1 < starts.size()) ? starts[w + 1] : mark.open;
				out.push_back(Run{ starts[w], end - starts[w], true, words[w] });
			}
			return;
		}
		out.push_back(Run{ mark.baseStart, mark.open - mark.baseStart, starts.size() == 1, std::u32string(text, from, to - from) });
	}
}

#endif // __KESRubyMarkText_h__

// End, KESRubyMarkText.h.
