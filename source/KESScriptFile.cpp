//========================================================================================
//
//  KESScriptFile.cpp - a file a script hands over to be read, and lines of text handed back (2026-12-23). See the header.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IScriptRequestData.h"
#include "FileUtils.h"
#include "PMString.h"
#include "ScriptData.h"

#include "KESID.h"
#include "KESScriptingDefs.h"
#include "KESScriptFile.h"

bool KESScriptFile::Given(IScriptRequestData* data, IDFile& file, std::string& why)
{
	ScriptData given;
	data->ExtractRequestData(p_KESPDFFile, given);
	return Given(data, given, file, why);
}

bool KESScriptFile::Given(IScriptRequestData* data, const ScriptData& given, IDFile& file, std::string& why)
{
	PMString text;
	if (given.IsEmpty())
		why = "give the file - a File, or its full Windows path as a string";
	else if (given.GetType() == ScriptData::s_file)
	{
		if (given.GetFile(&file, data->GetRequestContext(), kFalse) != kSuccess)
			why = "the File given could not be read as a path";
	}
	else if (given.GetPMString(text) == kSuccess && !text.IsEmpty())
	{
		const std::string asGiven = text.GetUTF8String();
		if (asGiven[0] == '~' || asGiven[0] == '/')
			why = "a path given as a string is a Windows path - C:\\folder\\name.idml, as File.fsName gives it - and \"" + asGiven
				  + "\" is in ExtendScript's own form: give the File itself, or its fsName";
		else
			file = FileUtils::PMStringToSysFile(text);
	}
	else
		why = "give the file - a File, or its full Windows path as a string";
	if (!why.empty())
		return false;
	if (!FileUtils::DoesFileExist(file))
	{
		why = "there is no file \"" + std::string(FileUtils::SysFileToPMString(file).GetUTF8String()) + "\"";
		return false;
	}
	if (FileUtils::IsDirectory(file))
	{
		why = "\"" + std::string(FileUtils::SysFileToPMString(file).GetUTF8String()) + "\" is a folder - give the file itself";
		return false;
	}
	return true;
}

bool KESScriptFile::HarmlessToo(IScriptRequestData* data, bool& too, std::string& why)
{
	too = false;
	ScriptData asked;
	if (data->ExtractRequestData(p_KESIncludeHarmless, asked) != kSuccess || asked.IsEmpty())
		return true;
	bool16 given = kFalse;
	if (asked.GetBoolean(&given) != kSuccess)
	{
		why = "give true as the second argument to have the harmless lines too, marked - or false, or nothing";
		return false;
	}
	too = (given == kTrue);
	return true;
}

ScriptData KESScriptFile::Lines(const std::vector<std::string>& lines)
{
	ScriptListData list;
	for (size_t i = 0; i < lines.size(); ++i)
	{
		PMString one;
		one.SetUTF8String(lines[i]);
		one.SetTranslatable(kFalse);
		ScriptData item;
		item.SetPMString(one);
		list.push_back(item);
	}
	ScriptData out;
	out.SetList(list);
	return out;
}

// End, KESScriptFile.cpp.
