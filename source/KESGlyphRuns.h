//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - text.kesGlyphs and text.kesGlyphSubstitutions (2026-12-19): the glyphs a composed line
//  draws for each character, and what a glyph that is not its character's own is.
//
//      story.texts[0].kesGlyphs                // [[80], [271], [], [], [68], [70]]   "office": one glyph for f, f and i
//      story.kesGlyphSubstitutions             // [[text, "ligature", [271], ["liga"], ""], ...]
//      font.kesGlyphAccess(271)                // [["ffi", ["liga"]]]
//      font.kesGlyphsOf("ffi")                 // [71, 71, 74]
//
//  WHY HERE AND NOT IN A SCRIPT: character.kesGlyphID answers one character at a time, and reads a ligature's glyph for each of
//  its characters - a script cannot tell one glyph drawn for two equal letters from two equal glyphs, has no way from a
//  glyph back to the characters and features that reach it, and none to a font's own glyph of a character. Read here from
//  the wax (IWaxGlyphs: which glyphs stand for which characters) and the font (IPMFont::GetGlyphID, GetAllOTGlyphAccess;
//  IGlyphUtils::GetUnicodeForGlyphID); what a place is, is decided by rust/kid-glyphs (kid_glyphs.h), where the measurements
//  this rests on are written down.
//
//  WHAT IT CANNOT SAY: which feature drew a glyph when several reach it (the first that is not aalt is named); a glyph a
//  script's shaping reaches only in context (the World-Ready composer's joining forms and conjuncts) reads "unexplained"
//  where the font names no characters for it.

//
//========================================================================================

#pragma once
#ifndef __KESGlyphRuns_h__
#define __KESGlyphRuns_h__

#include "IPMUnknown.h"
#include "OMTypes.h"			// ScriptID

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class IDataBase;
class IPMFont;
class IScript;
class IScriptRequestData;
class ScriptData;
class WideString;

namespace KESGlyphRuns
{
	/** text.kesGlyphs (read-only): for each character of the text a script object stands for - as text.characters counts them -
		the IDs of the glyphs drawn for it, in the font that draws them (a composite font's: the setting's font). A ligature's
		glyph stands at its first character and the others are []; a character that draws nothing (a paragraph's end) is [];
		one laid out nowhere (overset, hidden) is NothingEnum.NOTHING. The story is composed first where an edit left it; the
		document is not marked changed. */
	ErrorCode Glyphs(const ScriptID& propID, IScriptRequestData* data, IScript* script, std::string& why);

	/** text.kesGlyphSubstitutions (read-only): every place of the text where what is drawn is not each character's own glyph -
		[[text, kind, [glyph IDs], [features], glyphOf], ...] in the text's order. kind: "ligature", "alternate", "case",
		"glyph ID", "variation", "composed", "other character", "unexplained", "extra". features: the OpenType features that give the glyph for
		these characters ("liga", "aalt:2"), none where the font names none. glyphOf: the characters the glyphs are the own
		glyphs of, "" where one is no character's. Neighbouring places of one kind and feature come as one. Glyphs a line draws
		that are no character's (Gathered::stray) are "extra", at the last character their run draws. */
	ErrorCode Substitutions(const ScriptID& propID, IScriptRequestData* data, IScript* script, std::string& why);

	/** Glyphs drawn for characters of a run (Gather): charCount of its characters from charFrom, and the glyphs' places in the run,
		the place holders of a ligature left out. stray: glyphs drawn after the run's characters that are none's, told at the last one drawn. */
	struct Gathered
	{
		Gathered() : charFrom(0), charCount(0), stray(false) {}
		size_t				charFrom, charCount;
		std::vector<size_t>	glyphs;
		bool				stray;
	};

	/** What a run of a composed line draws for which of its characters, in the characters' order. ids: its glyphs, each with the
		characters the wax maps it to (from, count); chars: its characters; hyphenated: the line it ends breaks a word. */
	void Gather(IDataBase* db, IPMFont* font, const std::vector<int32_t>& ids, const std::vector<uint32_t>& from,
		const std::vector<uint32_t>& count, const std::vector<uint32_t>& chars, bool hyphenated, std::vector<Gathered>& out);

	/** font.kesGlyphAccess(glyph): how the font reaches a glyph - [[characters, [features]], ...]; the character the glyph is
		the own glyph of comes first, with no features. `font` is on this computer. False with `why` for no glyph of the font. */
	bool GlyphAccess(IPMFont* font, int32 glyph, ScriptData& out, std::string& why);

	/** font.kesGlyphsOf(text): the font's own glyph of each character, set horizontally. `font` is on this computer. False with
		`why` for more characters than one answer holds. */
	bool GlyphsOf(IPMFont* font, const WideString& text, ScriptData& out, std::string& why);
}

#endif // __KESGlyphRuns_h__

// End, KESGlyphRuns.h.
