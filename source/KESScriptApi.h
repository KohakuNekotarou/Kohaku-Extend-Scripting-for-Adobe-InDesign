//========================================================================================
//
//  KESScriptApi.h
//
//  What the ExtendScript runtime offers, so that the dom tool can answer for it too.
//
//  ***** WHY A HAND-WRITTEN TABLE, IN A PLUG-IN THAT REFUSES TO GUESS *****
//
//  The dom tool reads IScriptInfoManager, which holds InDesign's SCRIPTING DOM and nothing else.
//  The LANGUAGE around that DOM - File, Folder, $, ScriptUI, UnitValue, XML - is a different world
//  that the manager has never heard of, so no amount of asking it will surface any of this. Nor
//  will it say that JSON is absent, which is the kind of thing a caller finds out by crashing.
//
//  ***** WHY IT SURVIVED THE MOVE BACK FROM UXP, WITH ITS CONTENTS INVERTED *****
//
//  Until 2026-08-29 this table described the UXP runtime, and its stated purpose was to catch a
//  caller who "knows ExtendScript" reaching for File or alert and finding them undefined. The
//  engine went back, so that purpose is gone - and the same shape now serves the opposite one:
//
//    - a caller who has been writing UXP reaches for require, fetch, await or JSON, and needs to
//      be told which world those belong to rather than left with a ReferenceError;
//    - a caller writing modern JavaScript reaches for map, forEach, Object.keys or trim. THIS IS
//      THE ONE THAT ACTUALLY BITES. This engine is ES3: measured 2026-08-29, Array.prototype.map,
//      forEach, filter, indexOf, Object.keys, String.prototype.trim, Array.isArray and
//      Function.prototype.bind are ALL undefined. The model writing this file failed on .map in
//      its own probe script, twice, while measuring the very thing.
//
//  "YOU ALREADY KNOW ExtendScript" IS TRUE AND NOT ENOUGH. What is known is the DOM and the
//  idioms; what is missed is the vintage of the language underneath them.
//
//  ***** HOW IT IS KEPT HONEST *****
//
//  Every line was measured on this machine on 2026-08-29 (InDesign 21.0.2.2, ExtendScript 4.5.6,
//  locale ja_JP), through this plug-in's own run_extendscript tool, not read from documentation.
//  Each entry says what it is rather than how to use it: a name and one line, because the point is
//  to get the caller to the right name, after which run_extendscript can inspect the real object.
//
//  A TABLE GOES STALE AND THIS ONE WILL. It is dated in the output for that reason, and the
//  advice printed with a hit is always "confirm it with run_extendscript", never "trust this".
//
//========================================================================================

#ifndef __KESScriptApi_h__
#define __KESScriptApi_h__

#include <string>

/** The language side of what a script can reach, as a searchable table. */
namespace KESScriptApi
{
	/** Appends one formatted row per entry whose name or note contains `query`.

		@param query IN the fragment to look for; matched case-insensitively against the name
		       first and the note second, so find="encoding" and find="File" both land.
		@param rows OUT rows are appended in the dom tool's own shape: two spaces, a padded kind,
		       then the text. Nothing is written when nothing matches.
		@return how many entries matched.
	*/
	int Find(const std::string& query, std::string& rows);

	/** How many entries the table holds, for the line that says where an answer came from. */
	int Count();

	/** The day every entry in it was measured, for the same line. */
	const char* MeasuredOn();
}

#endif // __KESScriptApi_h__
