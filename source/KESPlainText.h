//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign: UTF-8 bytes handed to InDesign as words that are not a string key, and ASCII letters
//  made small whatever language the process is set to. Inline functions and nothing else, for both halves.
//
//========================================================================================

#ifndef __KESPlainText_h__
#define __KESPlainText_h__

#include "PMString.h"
#include "ScriptData.h"

#include <string>

namespace KESPlainText
{
	/** The words as they are. (Not the constructor from a literal: that one is taken for a string KEY and looked up in the tables.) */
	inline PMString Of(const std::string& utf8)
	{
		PMString text;
		text.SetUTF8String(utf8);
		text.SetTranslatable(kFalse);
		return text;
	}

	/** The same, as a script gets a string. */
	inline ScriptData Data(const std::string& utf8)
	{
		ScriptData value;
		value.SetPMString(Of(utf8));
		return value;
	}

	/** A-Z made small and every other byte left alone. (Not std::tolower: it follows the C locale, which is the whole process's, and
		another plug-in's choice of one would have it change bytes inside a UTF-8 character.) */
	inline std::string Lower(std::string text)
	{
		for (char& c : text)
			if (c >= 'A' && c <= 'Z')
				c = static_cast<char>(c - 'A' + 'a');
		return text;
	}
}	// namespace KESPlainText

#endif	// __KESPlainText_h__

// End, KESPlainText.h.
