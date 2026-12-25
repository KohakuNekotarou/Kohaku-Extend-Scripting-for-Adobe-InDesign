//========================================================================================
//
//  KESEpubPrefs.cpp - see KESEpubPrefs.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "ICommand.h"
#include "IDocument.h"
#include "IEPubExportPrefs.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "CmdUtils.h"
#include "EBookExportID.h"
#include "ErrorUtils.h"
#include "HTMLEPubExportTypes.h"
#include "ScriptData.h"
#include "ScriptIDEnumMap.h"
#include "ScriptingDefs.h"			// en_Nothing - the source while it is not set
#include "UIDList.h"

#include "KESEnumWords.h"		// MemberOf - the source's member, or its word
#include "KESEpubPrefs.h"
#include "KESScriptingDefs.h"

#include <string>

namespace
{

// The source's types, each with its member to a script; NothingEnum.NOTHING while it is not set.
typedef ScriptIDMap<HTMLExport::EPageBreakSourceType> SourceMap;
const SourceMap::Entry kSourceEntries[] = {
	{ HTMLExport::kPageBreakSourceNone, en_KESEpubPageBreakSourceNone },
	{ HTMLExport::kPageBreakSourceISBN, en_KESEpubPageBreakSourceIsbn },
	{ HTMLExport::kPageBreakSourceOther, en_KESEpubPageBreakSourceOther },
	{ HTMLExport::kPageBreakSourceInvalid, en_Nothing },
};
const SourceMap kSources(kSourceEntries, sizeof(kSourceEntries));

const KESEnumWords::Word kSourceWords[] = {
	{ "none", en_KESEpubPageBreakSourceNone },
	{ "isbn", en_KESEpubPageBreakSourceIsbn },
	{ "other", en_KESEpubPageBreakSourceOther },
	{ "", en_Nothing },
};

ScriptData Words(const PMString& given)
{
	PMString text(given);
	text.SetTranslatable(kFalse);
	ScriptData value;
	value.SetPMString(text);
	return value;
}

}	// namespace


/* Access
*/
ErrorCode KESEpubPrefs::Access(const ScriptID& propID, IScriptRequestData* data, IScript* document, std::string& why)
{
	InterfacePtr<IDocument> doc(document, UseDefaultIID());
	const UIDRef workspace = (doc != nil) ? doc->GetDocWorkSpace() : UIDRef(nil, kInvalidUID);
	InterfacePtr<IEPubExportPrefs> prefs(workspace, UseDefaultIID());
	if (prefs == nil)
	{
		why = "this document's EPUB export settings could not be reached";
		return kFailure;
	}

	if (!data->IsPropertyPut())
	{
		ScriptData out;
		if (propID.Get() == p_KESEpubCoverAltText)
			out = Words(prefs->GetCoverAltText());
		else if (propID.Get() == p_KESEpubPageBreakSourceText)
			out = Words(prefs->GetPageBreakSourceText());
		else
		{
			ScriptID member = en_Nothing;
			kSources.TranslateToScriptID(member, prefs->GetPageBreakSourceType());
			out.SetEnumeration(member);
		}
		data->AppendReturnData(document, propID, out);
		return kSuccess;
	}

	const bool source = (propID.Get() == p_KESEpubPageBreakSource);
	ScriptData given;
	PMString text;
	const bool had = (data->ExtractRequestData(propID, given) == kSuccess);
	HTMLExport::EPageBreakSourceType type = HTMLExport::kPageBreakSourceInvalid;
	if (source)
	{
		if (!had || !kSources.TranslateFromScriptID(type, KESEnumWords::MemberOf(given, kSourceWords)))
		{
			why = "kesEpubPageBreakSource is KesEpubPageBreakSource.NONE, ISBN or OTHER - or \"none\", \"isbn\" or \"other\"; NothingEnum.NOTHING or \"\" leaves it not set";
			return kInvalidParameterError;
		}
	}
	else if (!had || given.GetType() != ScriptData::s_string || given.GetPMString(text) != kSuccess)
	{
		why = "give a string";
		return kInvalidParameterError;
	}
	text.SetTranslatable(kFalse);

	// Nothing is begun under a set global error - a command processed under one ends in a protective shutdown (CmdUtils.h).
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this, so no command is run";
		return kFailure;
	}
	// The command's own settings: the workspace's, with the one value changed. IID_IEPUBEXPORTPREFS ALONE - its _2, _3 and _4
	// are of types nobody outside InDesign knows, and are left as the command makes them (KESEpubPrefs.h: measured harmless).
	InterfacePtr<ICommand> cmd(CmdUtils::CreateCommand(kSetEBookExportPrefsCmdBoss));
	InterfacePtr<IEPubExportPrefs> changed(cmd, UseDefaultIID());
	if (cmd == nil || changed == nil)
	{
		why = "InDesign's command for the EPUB export settings could not be made";
		return kFailure;
	}
	changed->Copy(prefs);
	if (propID.Get() == p_KESEpubCoverAltText)
		changed->SetCoverAltText(text);
	else if (propID.Get() == p_KESEpubPageBreakSourceText)
		changed->SetPageBreakSourceText(text);
	else
		changed->SetPageBreakSourceType(type);
	cmd->SetItemList(UIDList(workspace));
	const ErrorCode result = CmdUtils::ProcessCommand(cmd);
	if (result != kSuccess)
		why = "InDesign did not take the setting (its error " + std::to_string(static_cast<int>(result)) + ": " + ErrorUtils::PMGetErrorString(result).GetUTF8String() + ")";
	return result;
}

// End, KESEpubPrefs.cpp.
