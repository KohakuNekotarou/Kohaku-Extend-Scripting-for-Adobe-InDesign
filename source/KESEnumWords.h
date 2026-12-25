//========================================================================================
//
//  KESEnumWords.h - an argument that is an enumeration's member, or a word for it.
//
//  A value out of a fixed set is an enumeration to a script: InDesign's own where one fits (EndJoin, LocationOptions, the export
//  colour spaces), this plug-in's where none does (en_KES... in KESScriptingDefs.h, the Enum blocks at the end of KES.fr's first
//  resource). The code works with the members' codes, as the SDK's samples do (framelabel, snapshot): a property gives its member
//  out of the value it read. Some arguments take a word as well ("miter" for EndJoin.MITER_END_JOIN).
//
//  Such an argument's words stand where it is read, beside the switch that takes the members and the sentence that refuses the
//  rest: an array of KESEnumWords::Word.
//
//========================================================================================

#pragma once
#ifndef __KESEnumWords_h__
#define __KESEnumWords_h__

#include "ScriptIDEnumMap.h"

#include <string>

namespace KESEnumWords
{
	/** Words and their members: the SDK's map. */
	typedef ScriptIDMap<std::string> Table;

	/** One word, in small letters, and its member. */
	typedef Table::Entry Word;

	/** The member `value` holds - as an enumeration's or as its number - or the one whose word it is, in capitals or not;
		kInvalidScriptID when it is none of these. A member is handed on whether `words` has it or not: what the caller's switch
		does not take, it refuses. */
	ScriptID MemberOf(const ScriptData& value, const Table& words);

	/** The same, with the words as they are written. (The SDK's map is told its size in bytes: it is taken from the array here.) */
	template <size_t count>
	ScriptID MemberOf(const ScriptData& value, const Word (&words)[count])
	{
		return MemberOf(value, Table(words, sizeof(words)));
	}
}

#endif // __KESEnumWords_h__

// End, KESEnumWords.h.
