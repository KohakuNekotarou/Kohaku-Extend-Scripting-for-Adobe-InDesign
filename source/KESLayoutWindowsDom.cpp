//========================================================================================
//
//  KESLayoutWindowsDom.cpp - layoutWindow.kesSplit, document.kesLayoutWindow(n) / kesSelectedPages / kesSelectedLinks: see
//  KESLayoutWindowsDom.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IDataBase.h"				// GetClass - a page is a kPageBoss
#include "IDocument.h"
#include "ILink.h"					// a link of this document - what kesSelectedLinks takes
#include "SpreadID.h"				// kPageBoss - a page of this document, what kesSelectedPages takes
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ISession.h"
#include "PersistUtils.h"			// ::GetDataBase
#include "ScriptData.h"
#include "ScriptingID.h"			// kInvalidParameterError

#include "IKESUiReader.h"		// SplitView / QueryLayoutWindowInOrder / PagesPanelSelection / LinksPanelSelection - the UI half's
#include "KESScriptingDefs.h"
#include "KESLayoutWindowsDom.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
IKESUiReader* QueryUi(std::string& why)
{
	InterfacePtr<IKESUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
	if (ui == nil)
	{
		why = "a window is InDesign's user interface's, and the user-interface half of Kohaku Extend Scripting for Adobe InDesign (KohakuExtendScriptingUI) is not here";
		return nil;
	}
	return ui.forget();
}

/* Pages as the scripting Page objects, in the order given. */
ScriptData PagesOut(IDataBase* db, const std::vector<UID>& pages)
{
	ScriptListData list;
	for (size_t i = 0; db != nil && i < pages.size(); ++i)
	{
		InterfacePtr<IScript> page(UIDRef(db, pages[i]), UseDefaultIID());
		if (page != nil)
			list.push_back(ScriptData(page));
	}
	return ScriptData(list);
}
}	// anonymous namespace


ErrorCode KESLayoutWindowsDom::SelectedPages(IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<IDocument> doc(script, UseDefaultIID());
	if (doc == nil)
	{
		why = "kesSelectedPages is a document's";
		return kFailure;
	}
	if (data->IsPropertyPut())
	{
		// Written (2026-11-10): these pages selected in the Pages panel, as clicks select them. Each must be a page of this
		// document - its own or a parent spread's (both kinds stand in the panel).
		ScriptData value;
		ScriptListData given;
		if (data->ExtractRequestData(p_KESSelectedPages, value) != kSuccess || value.GetList(given) != kSuccess)
		{
			why = "give an array of this document's pages (document.pages, or a parent spread's pages) - [] selects none";
			return kInvalidParameterError;
		}
		IDataBase* const db = ::GetDataBase(doc);
		std::vector<UID> uids;
		for (size_t i = 0; i < given.size(); ++i)
		{
			InterfacePtr<IScript> one(given[i].GetType() == ScriptData::s_object ? given[i].QueryObject() : nil);
			const UIDRef ref = (one != nil) ? ::GetUIDRef(one) : UIDRef(nil, kInvalidUID);
			if (db == nil || ref.GetDataBase() != db || ref.GetUID() == kInvalidUID || !db->IsValidUID(ref.GetUID())
				|| db->GetClass(ref.GetUID()) != kPageBoss)
			{
				why = "each one a page of this document (document.pages, or a parent spread's pages) - the one at " + std::to_string(i) + " (from 0) is not";
				return kInvalidParameterError;
			}
			if (std::find(uids.begin(), uids.end(), ref.GetUID()) == uids.end())
				uids.push_back(ref.GetUID());
		}
		InterfacePtr<IKESUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
		if (ui == nil)
		{
			why = "the UI half (KohakuExtendScriptingUI) is not loaded - there is no panel to select in";
			return kFailure;
		}
		return ui->SelectPagesInPanel(db, uids, why) ? kSuccess : kFailure;
	}
	// NO UI HALF, NO PANEL: an empty answer, not an error - nothing is selected in a Pages panel nobody can see (the same as the
	//  panel hidden or showing another document).
	InterfacePtr<IKESUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
	std::vector<UID> pages;
	if (ui == nil || !ui->PagesPanelSelection(::GetDataBase(doc), pages))
		pages.clear();
	data->AppendReturnData(script, ScriptID(p_KESSelectedPages), PagesOut(::GetDataBase(doc), pages));
	return kSuccess;
}


ErrorCode KESLayoutWindowsDom::SelectedLinks(IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<IDocument> doc(script, UseDefaultIID());
	if (doc == nil)
	{
		why = "kesSelectedLinks is read of a document";
		return kFailure;
	}
	if (data->IsPropertyPut())
	{
		// Written: these links selected in the Links panel (the 2024 thread's ask). Each must be a link of this document.
		ScriptData value;
		ScriptListData given;
		if (data->ExtractRequestData(p_KESSelectedLinks, value) != kSuccess || value.GetList(given) != kSuccess)
		{
			why = "give an array of this document's links (document.links) - [] selects none";
			return kInvalidParameterError;
		}
		IDataBase* const db = ::GetDataBase(doc);
		std::vector<UID> uids;
		for (size_t i = 0; i < given.size(); ++i)
		{
			InterfacePtr<IScript> one(given[i].GetType() == ScriptData::s_object ? given[i].QueryObject() : nil);
			const UIDRef ref = (one != nil) ? ::GetUIDRef(one) : UIDRef(nil, kInvalidUID);
			InterfacePtr<ILink> link(ref.GetDataBase() == db ? ref : UIDRef(nil, kInvalidUID), UseDefaultIID());
			if (link == nil)
			{
				why = "each one a link of this document (document.links) - the one at " + std::to_string(i) + " (from 0) is not";
				return kInvalidParameterError;
			}
			if (std::find(uids.begin(), uids.end(), ref.GetUID()) == uids.end())		// given twice: one row
				uids.push_back(ref.GetUID());
		}
		InterfacePtr<IKESUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
		if (ui == nil)
		{
			why = "the UI half (KohakuExtendScriptingUI) is not loaded - there is no panel to select in";
			return kFailure;
		}
		return ui->SelectLinksInPanel(db, uids, why) ? kSuccess : kFailure;
	}
	// No UI half, no panel: an empty answer, not an error - as kesSelectedPages gives (PagesOut makes any UID's scripting object).
	InterfacePtr<IKESUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
	std::vector<UID> links;
	if (ui == nil || !ui->LinksPanelSelection(::GetDataBase(doc), links))
		links.clear();
	data->AppendReturnData(script, ScriptID(p_KESSelectedLinks), PagesOut(::GetDataBase(doc), links));
	return kSuccess;
}


ErrorCode KESLayoutWindowsDom::AccessSplit(IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<IKESUiReader> ui(QueryUi(why));
	if (ui == nil)
		return kFailure;
	int32 set = -1;
	if (data->IsPropertyPut())
	{
		ScriptData value;
		bool16 split = kFalse;
		if (data->ExtractRequestData(p_KESSplit, value) != kSuccess || value.GetBoolean(&split) != kSuccess)
		{
			why = "give true to split the window, false to join it";
			return kInvalidParameterError;
		}
		set = split ? 1 : 0;
	}
	else if (!data->IsPropertyGet())
		return kFailure;
	bool shown = false;
	if (!ui->SplitView(script, set, shown))
	{
		why = "this window holds no layout view (a story editor)";
		return kFailure;
	}
	if (set < 0)
	{
		ScriptData out;
		out.SetBoolean(shown ? kTrue : kFalse);
		data->AppendReturnData(script, ScriptID(p_KESSplit), out);
	}
	else if ((set != 0) != shown)
	{
		why = std::string("InDesign did not ") + (set != 0 ? "split" : "join") + " the window";
		return kFailure;
	}
	return kSuccess;
}


ErrorCode KESLayoutWindowsDom::LayoutWindowInOrder(IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<IKESUiReader> ui(QueryUi(why));
	InterfacePtr<IDocument> doc(script, UseDefaultIID());
	if (ui == nil || doc == nil)
	{
		if (why.empty())
			why = "this is no document";
		return kFailure;
	}
	ScriptData value;
	int32 n = 0;
	if (data->ExtractRequestData(p_KESOpenOrderIndex, value) != kSuccess || value.GetInt32(&n) != kSuccess)
	{
		why = "give the window's number in the order opened, from 0";
		return kInvalidParameterError;
	}
	int32 count = 0;
	InterfacePtr<IPMUnknown> found(ui->QueryLayoutWindowInOrder(::GetDataBase(doc), n, count));
	InterfacePtr<IScript> window(found, UseDefaultIID());
	if (window == nil)
	{
		why = count == 0 ? std::string("the document has no layout window (opened without one)")
						 : "the document has " + std::to_string(count) + " layout window(s): give 0 to " + std::to_string(count - 1);
		return kInvalidParameterError;
	}
	ScriptData out;
	out.SetObject(window);
	data->AppendReturnData(script, ScriptID(e_KESLayoutWindow), out);
	return kSuccess;
}

// End, KESLayoutWindowsDom.cpp.
