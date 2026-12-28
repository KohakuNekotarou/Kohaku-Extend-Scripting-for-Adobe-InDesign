//========================================================================================
//
//  KESImportStyles.cpp - document.kesImportStyles(format, from, names[, globalStrategy]): see KESImportStyles.h for why
//  and what was measured.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "CmdUtils.h"
#include "ErrorUtils.h"
#include "FileUtils.h"
#include "IApplication.h"
#include "IBoolData.h"
#include "ICommand.h"
#include "IDocFileHandler.h"
#include "IDocument.h"
#include "IDocumentCommands.h"
#include "IDocumentList.h"
#include "IDocumentUtils.h"
#include "IIntData.h"
#include "IObjectStylesFacade.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ISelectivelyLoadstyleCmdData.h"
#include "IStyleGroupHierarchy.h"
#include "IStyleInfo.h"
#include "IStyleGroupManager.h"
#include "ISysFileData.h"
#include "IWorkspace.h"
#include "GenericID.h"				// IID_IOBJECTSTYLEGROUPMANAGER
#include "ScriptData.h"
#include "ScriptingDefs.h"			// en_ParagraphStyles ... (ImportFormat), en_LoadAllWithOverwrite ... (GlobalClashResolutionStrategy)
#include "StyleClashResolutionTypes.h"
#include "TextID.h"					// kLoadStyleCmdBoss, IID_IPARASTYLEGROUPMANAGER, IID_ICHARSTYLEGROUPMANAGER
#include "UIDList.h"
#include "Utils.h"

#include "KESDocWatch.h"			// Quiet - the source opened and closed here is this call's own, not the caller's
#include "KESImportStyles.h"
#include "KESScriptingDefs.h"
#include "KESStyleName.h"		// the names are the XPath tree's

#include <map>
#include <set>
#include <vector>

namespace
{
	enum Kind { kParagraph = 0, kCharacter, kObject };

	/** Names given at most, and the longest one: a name is a style's path, and a script that hands a million is a mistake. */
	const size_t kMostNames = 5000;
	const size_t kLongestName = 1024;

	PMIID ManagerOf(Kind kind)
	{
		return (kind == kParagraph) ? IID_IPARASTYLEGROUPMANAGER : (kind == kCharacter) ? IID_ICHARSTYLEGROUPMANAGER : IID_IOBJECTSTYLEGROUPMANAGER;
	}

	const char* WordOf(Kind kind)
	{
		return (kind == kParagraph) ? "paragraph" : (kind == kCharacter) ? "character" : "object";
	}

	/** One of the source's styles. */
	struct Style
	{
		Kind		fKind = kParagraph;
		PMString	fKey;		///< its untranslated path as the source holds it - the maps' key, never built here
		std::string	fTree;		///< the name a script gives: the group path joined by ":", [Basic Paragraph]
		std::string	fLeaf;		///< its own name, the last part of fTree
		UID			fStyle;		///< itself, in the source
		UID			fBasedOn;	///< the style it is based on
		UID			fNext;		///< the style of the paragraph after it (a paragraph style's)
	};

	struct Args
	{
		bool		fKinds[3] = { false, false, false };
		IDFile		fFrom;
		std::vector<std::string>	fNames;
		StyleClashResolutionTypes::GlobalClashResolutionStrategy	fStrategy = StyleClashResolutionTypes::kLoadAllWithOverwrite;
	};

	std::string Utf8(const PMString& s)
	{
		return s.GetUTF8String();
	}

	PMString Words(const std::string& utf8)
	{
		PMString p;
		p.SetUTF8String(utf8);
		p.SetTranslatable(kFalse);
		return p;
	}

	std::string NameOf(const IDFile& file)
	{
		return Utf8(FileUtils::SysFileToPMString(file));
	}

	/** The file argument: a File, or its full Windows path as a string (KESRecentFiles' OneFile, the same words). */
	bool GivenFile(IScriptRequestData* data, IDFile& file, std::string& why)
	{
		ScriptData given;
		if (data->ExtractRequestData(p_KESTaskFrom, given) != kSuccess)
		{
			why = "give from - the InDesign document or template to load the styles from: a File, or its full path as a string";
			return false;
		}
		PMString text;
		if (given.GetType() == ScriptData::s_file)
		{
			if (given.GetFile(&file, data->GetRequestContext(), kFalse) == kSuccess)
				return true;
			why = "the File given as from could not be read as a path";
			return false;
		}
		if (given.GetType() == ScriptData::s_string && given.GetPMString(text) == kSuccess && !text.IsEmpty())
		{
			const std::string asGiven = Utf8(text);
			if (asGiven[0] == '~' || asGiven[0] == '/')
			{
				why = "from as a string is a Windows path - C:\\folder\\name.indd, as File.fsName gives it - and \"" + asGiven
					  + "\" is in ExtendScript's own form (File.fullName, absoluteURI): give the File itself, or its fsName";
				return false;
			}
			file = FileUtils::PMStringToSysFile(text);
			return true;
		}
		why = "from is a File, or its full path as a string";
		return false;
	}

	bool ReadArgs(IScriptRequestData* data, Args& a, std::string& why)
	{
		ScriptData given;
		ScriptID format;
		if (data->ExtractRequestData(p_KESImportFormat, given) != kSuccess || given.GetEnumeration(&format) != kSuccess)
		{
			why = "give format - ImportFormat.PARAGRAPH_STYLES_FORMAT, CHARACTER_STYLES_FORMAT, TEXT_STYLES_FORMAT (both) or OBJECT_STYLES_FORMAT";
			return false;
		}
		switch (format.Get())
		{
			case en_ParagraphStyles:				a.fKinds[kParagraph] = true; break;
			case en_CharacterStyles:				a.fKinds[kCharacter] = true; break;
			case en_CharacterAndParagraphStyles:	a.fKinds[kParagraph] = a.fKinds[kCharacter] = true; break;
			case en_ObjectStyles:					a.fKinds[kObject] = true; break;
			default:
				why = "not this format yet - kesImportStyles takes PARAGRAPH_STYLES_FORMAT, CHARACTER_STYLES_FORMAT, TEXT_STYLES_FORMAT and "
					  "OBJECT_STYLES_FORMAT; the other kinds load whole with the DOM's importStyles";
				return false;
		}

		if (!GivenFile(data, a.fFrom, why))
			return false;

		if (data->ExtractRequestData(p_KESCommandNames, given) != kSuccess)
		{
			why = "give names - the styles to load, an array of their names: a style in a group by its path, \"Heads:Head 1\"; [Basic Paragraph] in every language";
			return false;
		}
		ScriptListData list;
		if (given.GetType() != ScriptData::s_list || given.GetList(list) != kSuccess)
		{
			list.clear();
			list.push_back(given);		// one name
		}
		if (list.size() > kMostNames)
		{
			why = "names holds " + std::to_string(list.size()) + " names; " + std::to_string(kMostNames) + " at most - to load every style, use the DOM's importStyles";
			return false;
		}
		for (size_t i = 0; i < list.size(); ++i)
		{
			PMString name;
			if (list[i].GetType() != ScriptData::s_string || list[i].GetPMString(name) != kSuccess || name.IsEmpty())
			{
				why = "each of names is a style's name, a string that is not empty - names[" + std::to_string(i) + "] is not";
				return false;
			}
			const std::string one = Utf8(name);
			if (one.size() > kLongestName)
			{
				why = "names[" + std::to_string(i) + "] is " + std::to_string(one.size()) + " bytes long; a style's path is " + std::to_string(kLongestName) + " at most";
				return false;
			}
			a.fNames.push_back(one);
		}
		if (a.fNames.empty())
		{
			why = "names is empty - name at least one style (to load every style, use the DOM's importStyles)";
			return false;
		}

		if (data->ExtractRequestData(p_KESImportGlobalStrategy, given) == kSuccess)
		{
			ScriptID strategy;
			if (given.GetEnumeration(&strategy) != kSuccess)
			{
				why = "globalStrategy is a GlobalClashResolutionStrategy - LOAD_ALL_WITH_OVERWRITE (the default), LOAD_ALL_WITH_RENAME or DO_NOT_LOAD_THE_STYLE";
				return false;
			}
			switch (strategy.Get())
			{
				case en_LoadAllWithOverwrite:	a.fStrategy = StyleClashResolutionTypes::kLoadAllWithOverwrite; break;
				case en_LoadAllWithRename:		a.fStrategy = StyleClashResolutionTypes::kLoadAllWithRename; break;
				case en_Decline:				a.fStrategy = StyleClashResolutionTypes::kDecline; break;
				default:
					why = "globalStrategy is LOAD_ALL_WITH_OVERWRITE (the default), LOAD_ALL_WITH_RENAME or DO_NOT_LOAD_THE_STYLE";
					return false;
			}
		}
		return true;
	}

	/** The open document whose file is file (a document's identity by its file); nil for none. */
	IDocument* OpenDocumentOf(const IDFile& file)
	{
		ISession* const session = GetExecutionContextSession();
		InterfacePtr<IApplication> application((session != nil) ? session->QueryApplication() : nil);
		InterfacePtr<IDocumentList> documents((application != nil) ? application->QueryDocumentList() : nil);
		const int32 count = (documents != nil) ? documents->GetDocCount() : 0;
		for (int32 i = 0; i < count; ++i)
		{
			IDocument* const doc = documents->GetNthDoc(i);
			IDataBase* const db = (doc != nil) ? ::GetDataBase(doc) : nil;
			const IDFile* const its = (db != nil) ? db->GetSysFile() : nil;
			if (its != nil && FileUtils::IsEqual(*its, file))
				return doc;
		}
		return nil;
	}

	/** The source opened for this call alone: no window, no lock file, nothing told to the caller's document watch. */
	UIDRef OpenQuietly(const IDFile& file)
	{
		KESDocWatch::Quiet quiet;
		Utils<IDocumentCommands> commands;
		UIDRef opened = UIDRef::gNull;
		if (!commands.Exists())
			return UIDRef::gNull;
		if (commands->Open(&opened, file, K2::kSuppressUI, IOpenFileCmdData::kOpenOriginal, IOpenFileCmdData::kNotUseLockFile, kFalse /*showInWindow*/) != kSuccess)
		{
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			return UIDRef::gNull;
		}
		return opened;
	}

	/** The source this call opened, closed without saving. Called where no InterfacePtr into it is held;
		kProcess, so it is closed when this call returns (KESPdfShot's CloseSheet). */
	void CloseOpened(const UIDRef& doc)
	{
		if (doc == UIDRef::gNull)
			return;
		KESDocWatch::Quiet quiet;
		Utils<IDocumentUtils> documentUtils;
		InterfacePtr<IDocFileHandler> handler(documentUtils.Exists() ? documentUtils->QueryDocFileHandler(doc) : nil);
		if (handler != nil && handler->CanClose(doc))
			handler->Close(doc, K2::kSuppressUI, kFalse /*allowCancel*/, IDocFileHandler::kProcess);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	}

	/** Every style of kind under node (groups walked into; the root style - [No Paragraph Style], [None] - left out: nothing loads it). */
	void Walk(IStyleGroupHierarchy* node, Kind kind, UID rootStyle, std::vector<Style>& out)
	{
		const int32 count = (node != nil) ? node->GetChildCount() : 0;
		for (int32 i = 0; i < count; ++i)
		{
			InterfacePtr<IStyleGroupHierarchy> child(node->QueryChild(i));
			if (child == nil)
				continue;
			const IStyleGroupHierarchy::HierarchyTypeEnum type = child->GetHierarchyType();
			if (type == IStyleGroupHierarchy::kHierarchyTypeStyleGroup)
				Walk(child, kind, rootStyle, out);
			else if (type == IStyleGroupHierarchy::kHierarchyTypeStyle && ::GetUID(child) != rootStyle)
			{
				Style style;
				style.fKind = kind;
				style.fKey = child->GetFullPath(kFalse);
				style.fTree = KESStyleName::OfPath(style.fKey);
				const size_t colon = style.fTree.rfind(':');
				style.fLeaf = (colon == std::string::npos) ? style.fTree : style.fTree.substr(colon + 1);
				style.fStyle = ::GetUID(child);
				InterfacePtr<IStyleInfo> info(child, UseDefaultIID());
				style.fBasedOn = (info != nil) ? info->GetBasedOn() : kInvalidUID;
				style.fNext = (info != nil && kind == kParagraph) ? info->GetNextStyle() : kInvalidUID;
				out.push_back(style);
			}
		}
	}

	void Collect(IWorkspace* ws, Kind kind, std::vector<Style>& out)
	{
		InterfacePtr<IStyleGroupManager> manager(ws, ManagerOf(kind));
		if (manager != nil)
			Walk(manager->GetRootHierarchy(), kind, manager->GetRootStyleUID(), out);
	}

	/** Which of the source's styles the names choose. Each name is a path in the tree first; a name without ":" that is no
		path is a style's own name in any group - one of each kind, or it is refused with the paths it could be. A name in
		both kinds (TEXT_STYLES_FORMAT) chooses both. Any name that chooses nothing refuses the whole call. */
	bool Choose(const std::vector<Style>& styles, const std::vector<std::string>& names, const std::string& fromName, std::set<size_t>& chosen, std::string& why)
	{
		std::vector<std::string> missing;
		for (const std::string& name : names)
		{
			std::vector<size_t> exact, leaf;
			for (size_t i = 0; i < styles.size(); ++i)
			{
				if (styles[i].fTree == name)
					exact.push_back(i);
				else if (name.find(':') == std::string::npos && styles[i].fLeaf == name)
					leaf.push_back(i);
			}
			const std::vector<size_t>& found = exact.empty() ? leaf : exact;
			if (found.empty())
			{
				missing.push_back(name);
				continue;
			}
			int perKind[3] = { 0, 0, 0 };
			for (size_t i : found)
				++perKind[styles[i].fKind];
			for (int k = 0; k < 3; ++k)
			{
				if (perKind[k] < 2)
					continue;
				why = "\"" + name + "\" names " + std::to_string(perKind[k]) + " " + WordOf(static_cast<Kind>(k)) + " styles in " + fromName + ":";
				for (size_t i : found)
					if (styles[i].fKind == k)
						why += " \"" + styles[i].fTree + "\"";
				why += " - give the one meant by its path (its groups joined by \":\"); nothing was loaded";
				return false;
			}
			chosen.insert(found.begin(), found.end());
		}
		if (!missing.empty())
		{
			why = std::string(missing.size() == 1 ? "no style named " : "no styles named ");
			for (size_t i = 0; i < missing.size() && i < 10; ++i)
				why += (i ? ", \"" : "\"") + missing[i] + "\"";
			if (missing.size() > 10)
				why += " (and " + std::to_string(missing.size() - 10) + " more)";
			why += " in " + fromName + "; nothing was loaded. A style in a group is named by its path - \"Heads:Head 1\"; [Basic Paragraph] in every language";
			if (!styles.empty())
			{
				why += ". It has, among others:";
				for (size_t i = 0; i < styles.size() && i < 12; ++i)
					why += " \"" + styles[i].fTree + "\"";
			}
			return false;
		}
		return true;
	}

	/** What the chosen ones stand on, chosen too: the style one is based on and the one it names as its next, when the target has
		none of that path. Left out, InDesign writes the based-on style's formatting into the loaded one and makes its next itself. */
	void ChooseTheirs(IWorkspace* targetWs, StyleClashResolutionTypes::GlobalClashResolutionStrategy strategy, const std::vector<Style>& styles,
					  std::set<size_t>& chosen)
	{
		std::vector<size_t> left(chosen.begin(), chosen.end());
		while (!left.empty())
		{
			const Style& one = styles[left.back()];
			left.pop_back();
			InterfacePtr<IStyleGroupManager> targetStyles(targetWs, ManagerOf(one.fKind));
			if (targetStyles == nil || (strategy == StyleClashResolutionTypes::kDecline && targetStyles->FindByName(one.fKey) != kInvalidUID))
				continue;		// not loaded itself: the target's own stays
			for (size_t i = 0; i < styles.size(); ++i)
				if (styles[i].fKind == one.fKind && (styles[i].fStyle == one.fBasedOn || styles[i].fStyle == one.fNext)
					&& chosen.count(i) == 0 && targetStyles->FindByName(styles[i].fKey) == kInvalidUID)
				{
					chosen.insert(i);
					left.push_back(i);
				}
		}
	}

	/** The three maps of one kind, as the Load Styles dialog fills them: every source style of the kind, the chosen ones marked. */
	void Maps(IWorkspace* targetWs, Kind kind, const std::vector<Style>& styles, const std::set<size_t>& chosen,
			  StyleClashResolutionTypes::GlobalClashResolutionStrategy strategy,
			  std::map<PMString, bool32>& importing, std::map<PMString, bool32>& clashing,
			  std::map<PMString, StyleClashResolutionTypes::StyleClashResolutionStrategy>& resolve, int32& marked)
	{
		InterfacePtr<IStyleGroupManager> targetStyles(targetWs, ManagerOf(kind));
		for (size_t i = 0; i < styles.size(); ++i)
		{
			if (styles[i].fKind != kind)
				continue;
			const PMString& key = styles[i].fKey;
			const bool clash = targetStyles != nil && targetStyles->FindByName(key) != kInvalidUID;
			const bool load = chosen.count(i) != 0 && !(clash && strategy == StyleClashResolutionTypes::kDecline);
			importing[key] = load ? kTrue : kFalse;
			clashing[key] = clash ? kTrue : kFalse;
			resolve[key] = (strategy == StyleClashResolutionTypes::kLoadAllWithRename) ? StyleClashResolutionTypes::kAutoRename
																					   : StyleClashResolutionTypes::kUseIncomingStyleDefinition;
			if (load)
				++marked;
		}
	}

	/** Paragraph and character styles: one Load Style command, made as the DOM's importStyles makes it, loading selectively. */
	ErrorCode LoadText(IDocument* target, IDocument* source, const IDFile& from, const Args& a, const std::vector<Style>& styles,
					   const std::set<size_t>& chosen, std::string& why)
	{
		InterfacePtr<IWorkspace> ws(target->GetDocWorkSpace(), UseDefaultIID());
		InterfacePtr<ICommand> cmd(CmdUtils::CreateCommand(kLoadStyleCmdBoss));
		InterfacePtr<ISysFileData> fileData(cmd, IID_ISYSFILEDATA);
		InterfacePtr<IIntData> choice(cmd, IID_IINTDATA);
		InterfacePtr<IBoolData> b1(cmd, IID_IBOOLDATA);
		InterfacePtr<IBoolData> b2(cmd, IID_IBOOLDATA2);
		InterfacePtr<ISelectivelyLoadStyleCmdData> select(cmd, UseDefaultIID());
		if (ws == nil || cmd == nil || fileData == nil || choice == nil || b1 == nil || b2 == nil || select == nil)
		{
			why = "InDesign's Load Style command could not be made";
			return kFailure;
		}
		fileData->Set(from);
		choice->Set((a.fKinds[kParagraph] && a.fKinds[kCharacter]) ? ISelectivelyLoadStyleCmdData::kLoadParaCharStyles
					: a.fKinds[kParagraph] ? ISelectivelyLoadStyleCmdData::kLoadParagraphStyles : ISelectivelyLoadStyleCmdData::kLoadCharacterStyles);
		b1->Set(kTrue);
		b2->Set(kTrue);
		select->SetSourceIDDoc(source);
		select->SetStyleMatchingStrategy(StyleClashResolutionTypes::kMatchStyleFullPath);
		select->SetGlobalClashResolutionStrategy(StyleClashResolutionTypes::kLoadSelectively);
		int32 marked = 0;
		K2Vector<PMIID> types;
		InterfacePtr<IWorkspace> sourceWs(source->GetDocWorkSpace(), UseDefaultIID());
		for (int k = kParagraph; k <= kCharacter; ++k)
		{
			const Kind kind = static_cast<Kind>(k);
			std::map<PMString, bool32> importing, clashing;
			std::map<PMString, StyleClashResolutionTypes::StyleClashResolutionStrategy> resolve;
			if (a.fKinds[k])
			{
				types.push_back(ManagerOf(kind));
				Maps(ws, kind, styles, chosen, a.fStrategy, importing, clashing, resolve, marked);
			}
			else
			{
				// THE KIND NOT ASKED FOR IS TOLD SO, STYLE BY STYLE: character styles alone, with no map of the paragraph
				//  styles, loaded every paragraph style of the source, renamed where one was here.
				std::vector<Style> others;
				if (sourceWs != nil)
					Collect(sourceWs, kind, others);
				Maps(ws, kind, others, std::set<size_t>(), a.fStrategy, importing, clashing, resolve, marked);
			}
			select->SetLoadStyleCmdInfo(importing, clashing, resolve, ManagerOf(kind));
		}
		select->SetLoadStyleTypes(types);
		if (marked == 0)
			return kSuccess;		// DO_NOT_LOAD_THE_STYLE, and every one chosen is there already: nothing to do, no undo step
		cmd->SetItemList(UIDList(::GetDataBase(ws), ::GetUID(ws)));
		const ErrorCode result = CmdUtils::ProcessCommand(cmd);
		if (result != kSuccess || select->GetUserCancelled())
		{
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			why = "InDesign did not load the styles (error " + std::to_string(result) + ")";
			return (result != kSuccess) ? result : kFailure;
		}
		return kSuccess;
	}

	/** Object styles: the facade the Load Object Styles dialog's way goes through, with the same three maps. */
	ErrorCode LoadObjects(IDocument* target, const IDFile& from, const Args& a, const std::vector<Style>& styles,
						  const std::set<size_t>& chosen, std::string& why)
	{
		InterfacePtr<IWorkspace> ws(target->GetDocWorkSpace(), UseDefaultIID());
		Utils<Facade::IObjectStylesFacade> facade;
		if (ws == nil || !facade.Exists())
		{
			why = "InDesign's object styles facade could not be had";
			return kFailure;
		}
		std::map<PMString, bool32> importing, clashing;
		std::map<PMString, StyleClashResolutionTypes::StyleClashResolutionStrategy> resolve;
		int32 marked = 0;
		Maps(ws, kObject, styles, chosen, a.fStrategy, importing, clashing, resolve, marked);
		if (marked == 0)
			return kSuccess;
		const bool16 overrideLocal = (a.fStrategy == StyleClashResolutionTypes::kLoadAllWithOverwrite) ? kTrue : kFalse;
		const ErrorCode result = facade->LoadObjectStyles(ws, overrideLocal, from, importing, clashing, resolve, StyleClashResolutionTypes::kLoadSelectively);
		if (result != kSuccess)
		{
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
			why = "InDesign did not load the object styles (error " + std::to_string(result) + ")";
		}
		return result;
	}

	/** The work, with the source open (whoever opened it): its styles read, the names chosen, the styles loaded. */
	ErrorCode Work(IDocument* target, IDocument* source, const Args& a, std::string& why)
	{
		InterfacePtr<IWorkspace> sourceWs(source->GetDocWorkSpace(), UseDefaultIID());
		if (sourceWs == nil)
		{
			why = NameOf(a.fFrom) + " has no styles to read";
			return kFailure;
		}
		std::vector<Style> styles;
		for (int k = kParagraph; k <= kObject; ++k)
			if (a.fKinds[k])
				Collect(sourceWs, static_cast<Kind>(k), styles);
		std::set<size_t> chosen;
		if (!Choose(styles, a.fNames, NameOf(a.fFrom), chosen, why))
			return kFailure;
		InterfacePtr<IWorkspace> targetWs(target->GetDocWorkSpace(), UseDefaultIID());
		if (targetWs != nil)
			ChooseTheirs(targetWs, a.fStrategy, styles, chosen);
		return a.fKinds[kObject] ? LoadObjects(target, a.fFrom, a, styles, chosen, why)
								 : LoadText(target, source, a.fFrom, a, styles, chosen, why);
	}
}

ErrorCode KESImportStyles::ImportStyles(IScriptRequestData* data, IScript* script, std::string& why)
{
	why.clear();
	InterfacePtr<IDocument> target(script, UseDefaultIID());
	if (data == nil || target == nil)
	{
		why = "kesImportStyles is a document's method";
		return kFailure;
	}
	Args a;
	if (!ReadArgs(data, a, why))
		return kFailure;

	IDataBase* const targetDb = ::GetDataBase(target);
	const IDFile* const targetFile = (targetDb != nil) ? targetDb->GetSysFile() : nil;
	if (targetFile != nil && FileUtils::IsEqual(*targetFile, a.fFrom))
	{
		why = "from is this document's own file - its styles are here already";
		return kFailure;
	}

	// The source: the document open in InDesign whose file it is (its styles as they stand, saved or not), or the file opened
	// here, without a window, and closed again when the work is done.
	IDocument* const open = OpenDocumentOf(a.fFrom);
	UIDRef openedHere = UIDRef::gNull;
	if (open == nil)
	{
		if (!FileUtils::DoesFileExist(a.fFrom))
		{
			why = "there is no file " + NameOf(a.fFrom);
			return kFailure;
		}
		openedHere = OpenQuietly(a.fFrom);
		if (openedHere == UIDRef::gNull)
		{
			why = "InDesign could not open " + NameOf(a.fFrom) + " - it may not be an InDesign document or template";
			return kFailure;
		}
	}

	ErrorCode result = kFailure;
	{
		InterfacePtr<IDocument> opened;
		if (open == nil && openedHere.GetDataBase() != nil)
			opened.reset(static_cast<IDocument*>(openedHere.GetDataBase()->Instantiate(openedHere.GetUID(), IID_IDOCUMENT)));
		IDocument* const source = (open != nil) ? open : opened.get();
		if (source == nil)
			why = "the document " + NameOf(a.fFrom) + " was opened but could not be read";
		else
			result = Work(target, source, a, why);
	}
	CloseOpened(openedHere);	// no InterfacePtr into it is held here any more
	return result;
}

// End, KESImportStyles.cpp.
