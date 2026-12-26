//========================================================================================
//
//  KESXRefState.cpp - crossReferenceSource.kesOutOfDate / kesDestinationState / kesUpdatedContents: see KESXRefState.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IApplication.h"
#include "IDataBase.h"					// SaveRestoreModifiedState - reading leaves a clean document clean
#include "IDocument.h"
#include "IDocumentList.h"
#include "IHyperlink.h"
#include "IHyperlinkDestination.h"
#include "IHyperlinkLinkUtils.h"		// GetIDFile - the file a destination in another document is in, nothing opened
#include "IHyperlinkTable.h"			// GetHyperlinkOfSource - the hyperlink a source belongs to
#include "IHyperlinkUtils.h"			// GetXRefPageString / GetXRefChapterString - the destination's state and numbers
#include "IHyperlinkTextSourceData.h"	// the source's range of text
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ISession.h"
#include "ITextModel.h"
#include "ITextRangeNode.h"
#include "IXRefInfoData.h"				// IsOutOfDate / NeedStatusCheck / CheckXRefStatus / GetXRefSourceContent
#include "FileUtils.h"
#include "PersistUtils.h"				// ::GetUIDRef
#include "ScriptData.h"
#include "TextIterator.h"
#include "Utils.h"
#include "WideString.h"

#include "KESXRefState.h"
#include "KESScriptingDefs.h"

#include <map>

namespace
{
/** IHyperlinkUtils::XRefDestStatus as KesDestinationState's member (its header's order). */
ScriptID StateMember(IHyperlinkUtils::XRefDestStatus status)
{
	switch (status)
	{
		case IHyperlinkUtils::kXRDS_OK:					return en_KESDestinationStateOk;
		case IHyperlinkUtils::kXRDS_HiddenLayer:		return en_KESDestinationStateHiddenLayer;
		case IHyperlinkUtils::kXRDS_MasterPage:			return en_KESDestinationStateMasterPage;
		case IHyperlinkUtils::kXRDS_Pasteboard:			return en_KESDestinationStatePasteboard;
		case IHyperlinkUtils::kXRDS_Overset:			return en_KESDestinationStateOverset;
		case IHyperlinkUtils::kXRDS_HiddenCondition:	return en_KESDestinationStateHiddenCondition;
		case IHyperlinkUtils::kXRDS_Deleted:			return en_KESDestinationStateDeleted;
		case IHyperlinkUtils::kXRDS_Note:				return en_KESDestinationStateNote;
		case IHyperlinkUtils::kXRDS_OtherLocation:		return en_KESDestinationStateOtherLocation;
		case IHyperlinkUtils::kXRDS_Missing:			return en_KESDestinationStateMissing;
		case IHyperlinkUtils::kXRDS_HiddenItem:			return en_KESDestinationStateHiddenItem;
		default:										return en_KESDestinationStateUnknown;
	}
}

/** The database a cross-reference's destination is in: its own document's, or - for one in another document - that document's while
	it is open; nil when it is not.
	THE FILE IS ASKED OF THE HYPERLINK'S LINK, which opens nothing, and its document looked for among the open ones.
	NEVER IHyperlink::GetDestinationUIDRef: it answers the other document's database after that document closed too, and touching
	 it took InDesign down (a pure virtual call in HYPERLINKS.RPLN). */
IDataBase* DestinationDatabase(const IHyperlink* link, const UIDRef& linkRef)
{
	if (!link->IsExternalDestination())
		return linkRef.GetDataBase();
	Utils<IHyperlinkLinkUtils> linkUtils;
	IDFile file;
	if (!linkUtils.Exists() || !linkUtils->HasLink(linkRef) || !linkUtils->GetIDFile(linkRef, file))
		return nil;
	ISession* const session = GetExecutionContextSession();
	InterfacePtr<IApplication> application((session != nil) ? session->QueryApplication() : nil);
	InterfacePtr<IDocumentList> documents((application != nil) ? application->QueryDocumentList() : nil);
	const int32 count = (documents != nil) ? documents->GetDocCount() : 0;
	for (int32 i = 0; i < count; ++i)
	{
		IDocument* const doc = documents->GetNthDoc(i);
		IDataBase* const db = (doc != nil) ? ::GetDataBase(doc) : nil;
		const IDFile* const lives = (db != nil) ? db->GetSysFile() : nil;
		if (lives != nil && FileUtils::IsEqual(*lives, file))
			return db;
	}
	return nil;
}

/** What update() would write: the format's text built from the destination. */
struct Built
{
	bool			fRead;		///< false: the destination is missing, or in a document that is not open
	bool			fWhole;		///< false: the format has a text variable or an anchored object, which this leaves out
	WideString		fContent;	///< as InDesign builds it, a marker character where a number goes
	WideString		fText;		///< with the numbers in their places

	Built() : fRead(false), fWhole(false) {}
};

/** The destination's page and chapter numbers as they would read now. */
void NumbersNow(const IHyperlink* link, WideString& page, WideString& chapter)
{
	Utils<IHyperlinkUtils> utils;
	(void)utils->GetXRefPageString(link, &page, kTrue);
	(void)utils->GetXRefChapterString(link, &chapter);
}

Built Build(IXRefInfoData* info, const IHyperlink* link, const UIDRef& linkRef)
{
	Built built;
	IDataBase* const db = DestinationDatabase(link, linkRef);
	const UID uid = link->GetDestinationUID();
	if (db == nil || uid == kInvalidUID || !db->IsValidUID(uid))
		return built;
	const UIDRef destination(db, uid);
	InterfacePtr<IHyperlinkDestination> there(destination, UseDefaultIID());
	if (there == nil)
		return built;
	PMString content;
	K2Vector<CharStyleRange> styles;
	K2Vector<uint32> pageAt, chapterAt;
	std::map<TextIndex, WideString> variables;
	std::map<TextIndex, TextIndex> inlines;
	if (info->GetXRefSourceContent(destination, content, styles, pageAt, chapterAt, &variables, &inlines) == IHyperlinkUtils::kXRDS_Missing)
		return built;
	built.fRead = true;
	built.fWhole = variables.empty() && inlines.empty();
	built.fContent = WideString(content);
	// THE CONTENT HOLDS A MARKER CHARACTER WHERE A NUMBER GOES (U+0018 for a page number - measured): the number replaces it, as
	//  the source shows it. A place past the end, or one with no marker there, takes the number in.
	WideString page, chapter;
	NumbersNow(link, page, chapter);
	std::map<int32, WideString> fill;
	for (size_t i = 0; i < pageAt.size(); ++i)
		fill[static_cast<int32>(pageAt[i])] = page;
	for (size_t i = 0; i < chapterAt.size(); ++i)
		fill[static_cast<int32>(chapterAt[i])] = chapter;
	// THE PLACES COUNT CHARACTERS, NOT UTF-16 UNITS (measured, suite catalogpicks xref-wide-character: a paragraph beginning with
	//  U+2000B - counted in UTF-16 units, the number went one character early and the marker stayed).
	int32 at = 0;
	for (WideString::const_iterator c = built.fContent.begin(); c != built.fContent.end(); ++c, ++at)
	{
		std::map<int32, WideString>::const_iterator f = fill.find(at);
		if (f != fill.end())
		{
			built.fText.Append(f->second);
			if (static_cast<uint32>(*c) < 0x20)
				continue;		// the marker the number stands for
		}
		built.fText.Append(UTF32TextChar(*c));
	}
	std::map<int32, WideString>::const_iterator f = fill.find(at);
	if (f != fill.end())
		built.fText.Append(f->second);
	return built;
}

/** The source's own text, a marker character where a number stands. False when it has none. */
bool Shown(const UIDRef& source, WideString& text)
{
	InterfacePtr<IHyperlinkTextSourceData> data(source, UseDefaultIID());
	InterfacePtr<ITextRangeNode> range((data != nil) ? data->GetHyperlinkRangeReference().Instantiate() : nil);
	InterfacePtr<ITextModel> model(source.GetDataBase(), (data != nil) ? data->GetOwningStoryUID() : kInvalidUID, UseDefaultIID());
	if (range == nil || model == nil)
		return false;
	const TextIndex start = range->GetStartIndex();
	const TextIterator end(model, start + range->GetRangeLength());
	for (TextIterator c(model, start); c != end; ++c)
		text.Append(*c);
	return true;
}

/** Whether the numbers the source shows, kept with it, read otherwise than the destination's now. A format without a page (chapter)
	number keeps none, and is not compared. */
bool NumbersMoved(const IXRefInfoData* info, const IHyperlink* link)
{
	const PMString shownPage(info->GetPageNumString()), shownChapter(info->GetChapterNumString());
	if (shownPage.IsEmpty() && shownChapter.IsEmpty())
		return false;
	WideString page, chapter;
	NumbersNow(link, page, chapter);
	return (!shownPage.IsEmpty() && PMString(page) != shownPage) || (!shownChapter.IsEmpty() && PMString(chapter) != shownChapter);
}

}	// anonymous namespace


ErrorCode KESXRefState::Get(IScriptRequestData* data, IScript* script, const ScriptID& propID, std::string& why)
{
	const UIDRef source = ::GetUIDRef(script);
	IDataBase* const db = source.GetDataBase();
	InterfacePtr<IXRefInfoData> info(source, UseDefaultIID());
	if (db == nil || info == nil || !info->IsXRef())
	{
		why = "this is not a cross-reference source (document.crossReferenceSources[n])";
		return kInvalidParameterError;
	}
	InterfacePtr<IHyperlinkTable> table(db, db->GetRootUID(), UseDefaultIID());
	InterfacePtr<IHyperlink> link(db, (table != nil) ? table->GetHyperlinkOfSource(source) : kInvalidUID, UseDefaultIID());
	if (link == nil)
	{
		why = "this cross-reference source has no hyperlink yet - document.hyperlinks.add(source, destination) links it";
		return kFailure;
	}
	Utils<IHyperlinkUtils> utils;
	if (!utils)
	{
		why = "InDesign's hyperlink utilities could not be had";
		return kFailure;
	}

	ScriptData out;
	const UIDRef linkRef(db, table->GetHyperlinkOfSource(source));
	if (propID.Get() == p_KESOutOfDate)
	{
		// CHECKED FIRST WHEN IT NEEDS A CHECK, as InDesign's Hyperlinks panel does when idle: right after the destination changed,
		//  IsOutOfDate() still says false (measured). CheckXRefStatus adds no undo step, and marks the document modified when what it finds
		//  is new (measured: a reference into another document, its heading changed) - a read leaves a saved document saved.
		if (info->NeedStatusCheck())
		{
			IDataBase::SaveRestoreModifiedState keepClean(db);
			bool16 linkChanged = kFalse;
			(void)info->CheckXRefStatus(linkChanged);
		}
		bool outOfDate = info->IsOutOfDate() ? true : false;
		// (A destination in a document that is not open: InDesign's own verdict alone.)
		if (DestinationDatabase(link, linkRef) != nil)
		{
			if (!outOfDate)
				// A PAGE OR CHAPTER NUMBER THAT WOULD READ OTHERWISE IS NOT SEEN BY THAT CHECK (measured, suite catalogpicks: the
				//  destination's frame moved to page 1, its story's text untouched): InDesign notices it only when idle.
				outOfDate = NumbersMoved(info, link);
			else if (link->IsExternalDestination() && !info->DoNotUpdate())
			{
				// A MARK InDesign KEEPS ON A REFERENCE THAT READS RIGHT (measured on a book of five chapters: nine references into
				//  other chapters stayed marked after update(), after a save and after the book's own Update All Cross-References).
				//  What update() would write is what it shows: it is not out of date.
				const Built built = Build(info, link, linkRef);
				WideString shown;
				if (built.fRead && built.fWhole && Shown(source, shown) && shown == built.fContent && !NumbersMoved(info, link))
					outOfDate = false;
			}
		}
		out.SetBoolean(outOfDate ? kTrue : kFalse);
	}
	else if (propID.Get() == p_KESDestinationState)
		// The state alone, no string asked - of a destination in another document too, that document closed (the suite
		//  catalogpicks' xref-external-closed reads it there).
		out.SetEnumeration(StateMember(utils->GetXRefPageString(link, nil, kTrue)));
	else
		// (Text variables and anchored objects of a format are left out.)
		out.SetPMString(PMString(Build(info, link, linkRef).fText));
	data->AppendReturnData(script, propID, out);
	return kSuccess;
}

// End, KESXRefState.cpp.
