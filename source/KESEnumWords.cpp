//========================================================================================
//
//  KESEnumWords.cpp - see KESEnumWords.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "ScriptData.h"

#include "KESEnumWords.h"


/* MemberOf
*/
ScriptID KESEnumWords::MemberOf(const ScriptData& value, const Table& words)
{
	// GetEnumeration is asked, and not the value's type: a member comes as an enumeration from ExtendScript, UXP and Python, and as
	// its number (s_longint) from VBScript and every other COM client, or where a script writes the number. InDesign has checked the
	// number against the enumeration by then, and GetEnumeration takes both (measured).
	ScriptID member = kInvalidScriptID;
	if (value.GetEnumeration(&member) == kSuccess)
		return member;
	PMString text;
	if (value.GetPMString(text) != kSuccess)
		return kInvalidScriptID;
	std::string word = text.GetUTF8String();
	for (char& c : word)
		if (c >= 'A' && c <= 'Z')
			c = static_cast<char>(c - 'A' + 'a');
	words.TranslateToScriptID(member, word);
	return member;
}

// End, KESEnumWords.cpp.
