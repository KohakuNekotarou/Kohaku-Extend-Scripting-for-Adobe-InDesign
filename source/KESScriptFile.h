//========================================================================================
//
//  KESScriptFile.h - a file a script hands over to be read, and lines of text handed back (2026-12-23)
//
//  Shared by app.kesCheckFile (KESImportProblems) and app.kesValidateFile (KESValidateFile): the two take the same arguments,
//  refuse the same mistakes in the same words, and answer an array of lines.
//
//========================================================================================

#pragma once
#ifndef __KESScriptFile_h__
#define __KESScriptFile_h__

#include <string>
#include <vector>

#include "ScriptData.h"

class IDFile;
class IScriptRequestData;

namespace KESScriptFile
{
	/** The argument "kes file" - a File, or its full Windows path as a string. False, with why, for none given, a path in
		ExtendScript's own form, a file that is not there and a folder. */
	bool Given(IScriptRequestData* data, IDFile& file, std::string& why);

	/** The same for the value of any argument. */
	bool Given(IScriptRequestData* data, const ScriptData& given, IDFile& file, std::string& why);

	/** The argument "kes include harmless", false when left out. False, with why, for what is neither true nor false. */
	bool HarmlessToo(IScriptRequestData* data, bool& too, std::string& why);

	/** Lines as an array of strings. */
	ScriptData Lines(const std::vector<std::string>& lines);
}

#endif // __KESScriptFile_h__

// End, KESScriptFile.h.
