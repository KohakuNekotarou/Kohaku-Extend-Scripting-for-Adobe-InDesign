//========================================================================================
//
//  KESPanelSelection.cpp - document.kesSelectedSwatches and its five siblings: see KESPanelSelection.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IDataBase.h"
#include "IDocument.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ISession.h"
#include "ArticleID.h"				// kArticleBoss - an article of the Articles panel
#include "ConditionalTextID.h"		// IID_ICONDITIONTAG - a condition of the Conditional Text panel
#include "HyperlinkID.h"			// IID_IHYPERLINK, kBookmarkBoss
#include "LayerID.h"				// IID_IDOCUMENTLAYER - a layer, not a layer's item
#include "PersistUtils.h"			// ::GetDataBase
#include "ScriptData.h"
#include "ScriptingID.h"			// kInvalidParameterError
#include "ShuksanID.h"				// IID_IRENDERINGOBJECT - what every kind of swatch is

#include "IKESUiReader.h"		// PanelSelection / SelectInPanel - the UI half's
#include "KESPanelSelection.h"
#include "KESScriptingDefs.h"

#include <algorithm>
#include <vector>

namespace
{
	/** One panel's words, in the order of KESPanelSelection::Panel. */
	struct Kind
	{
		int32		fProperty;		///< its four-character ScriptID
		const char*	fName;			///< the property, as a refusal names it
		const char*	fWhat;			///< what it holds, as a refusal asks for it
	};
	const Kind kKinds[KESPanelSelection::kPanelCount] =
	{
		{ p_KESSelectedSwatches, "kesSelectedSwatches", "swatches (document.swatches)" },
		{ p_KESSelectedLayers, "kesSelectedLayers", "layers (document.layers)" },
		{ p_KESSelectedHyperlinks, "kesSelectedHyperlinks", "hyperlinks (document.hyperlinks - a cross-reference is in the Cross-References panel, not this one)" },
		{ p_KESSelectedBookmarks, "kesSelectedBookmarks", "bookmarks (document.bookmarks, or a bookmark's own bookmarks)" },
		{ p_KESSelectedConditions, "kesSelectedConditions", "conditions (document.conditions)" },
		{ p_KESSelectedArticles, "kesSelectedArticles", "articles (document.articles)" },
	};

	/** Whether uid is an object of the panel's kind in db: a layer and not a layer's item, a swatch and not a swatch group. */
	bool OfKind(IDataBase* db, UID uid, int32 panel)
	{
		if (db == nil || uid == kInvalidUID || !db->IsValidUID(uid))
			return false;
		const UIDRef ref(db, uid);
		switch (panel)
		{
			case KESPanelSelection::kSwatches:	{ InterfacePtr<IPMUnknown> one(ref, IID_IRENDERINGOBJECT); return one != nil; }
			case KESPanelSelection::kLayers:		{ InterfacePtr<IPMUnknown> one(ref, IID_IDOCUMENTLAYER); return one != nil; }
			case KESPanelSelection::kHyperlinks:	{ InterfacePtr<IPMUnknown> one(ref, IID_IHYPERLINK); return one != nil; }
			case KESPanelSelection::kBookmarks:	return db->GetClass(uid) == kBookmarkBoss;
			case KESPanelSelection::kConditions:	{ InterfacePtr<IPMUnknown> one(ref, IID_ICONDITIONTAG); return one != nil; }
			case KESPanelSelection::kArticles:	return db->GetClass(uid) == kArticleBoss;
			default:								return false;
		}
	}

	/** The objects as the scripting objects, in the order given. */
	ScriptData ObjectsOut(IDataBase* db, const std::vector<UID>& uids)
	{
		ScriptListData list;
		for (size_t i = 0; db != nil && i < uids.size(); ++i)
		{
			InterfacePtr<IScript> one(UIDRef(db, uids[i]), UseDefaultIID());
			if (one != nil)
				list.push_back(ScriptData(one));
		}
		return ScriptData(list);
	}
}	// anonymous namespace


ErrorCode KESPanelSelection::Access(IScriptRequestData* data, IScript* script, int32 panel, std::string& why)
{
	why.clear();
	if (panel < 0 || panel >= kPanelCount)
	{
		why = "no such panel";
		return kFailure;
	}
	const Kind& kind = kKinds[panel];
	InterfacePtr<IDocument> doc(script, UseDefaultIID());
	IDataBase* const db = (doc != nil) ? ::GetDataBase(doc) : nil;
	if (data == nil || db == nil)
	{
		why = std::string(kind.fName) + " is a document's";
		return kFailure;
	}
	InterfacePtr<IKESUiReader> ui(GetExecutionContextSession(), UseDefaultIID());

	if (data->IsPropertyPut())
	{
		// Written: these selected in the panel, as clicks select them. Each must be of the panel's kind, of this document.
		ScriptData value;
		ScriptListData given;
		if (data->ExtractRequestData(ScriptID(kind.fProperty), value) != kSuccess || value.GetList(given) != kSuccess)
		{
			why = std::string("give an array of this document's ") + kind.fWhat + " - [] selects none";
			return kInvalidParameterError;
		}
		std::vector<UID> uids;
		for (size_t i = 0; i < given.size(); ++i)
		{
			InterfacePtr<IScript> one(given[i].GetType() == ScriptData::s_object ? given[i].QueryObject() : nil);
			const UIDRef ref = (one != nil) ? ::GetUIDRef(one) : UIDRef(nil, kInvalidUID);
			if (ref.GetDataBase() != db || !OfKind(db, ref.GetUID(), panel))
			{
				why = std::string("each one of this document's ") + kind.fWhat + " - the one at " + std::to_string(i) + " (from 0) is not";
				return kInvalidParameterError;
			}
			if (std::find(uids.begin(), uids.end(), ref.GetUID()) == uids.end())		// given twice: one row
				uids.push_back(ref.GetUID());
		}
		if (ui == nil)
		{
			why = "the UI half (KohakuExtendScriptingUI) is not loaded - there is no panel to select in";
			return kFailure;
		}
		return ui->SelectInPanel(db, panel, uids, why) ? kSuccess : kFailure;
	}

	// Read. No UI half, the panel hidden or showing another document: an empty answer, as kesSelectedLinks gives. Rows that
	// do not say what they stand for in this version of InDesign: said, not answered empty (the UI half's why).
	std::vector<UID> rows;
	if (ui != nil && !ui->PanelSelection(db, panel, rows, why))
	{
		if (!why.empty())
			return kFailure;
		rows.clear();
	}
	std::vector<UID> out;
	for (size_t i = 0; i < rows.size(); ++i)
		if (OfKind(db, rows[i], panel) && std::find(out.begin(), out.end(), rows[i]) == out.end())
			out.push_back(rows[i]);
	data->AppendReturnData(script, ScriptID(kind.fProperty), ObjectsOut(db, out));
	return kSuccess;
}

// End, KESPanelSelection.cpp.
