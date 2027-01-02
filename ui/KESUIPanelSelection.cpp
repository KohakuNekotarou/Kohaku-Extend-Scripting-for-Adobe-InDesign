//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting (KESUI)
//
//  KESUIPanelSelection.cpp - the rows selected in six of InDesign's panels: see KESUIPanelSelection.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IActiveContext.h"
#include "IApplication.h"
#include "IColorGroupList.h"
#include "IControlView.h"
#include "IDocument.h"
#include "IListBoxController.h"
#include "IListControlData.h"
#include "IPanelControlData.h"
#include "IPanelMgr.h"
#include "ISession.h"
#include "ISwatchList.h"
#include "ITreeViewController.h"
#include "ITreeViewHierarchyAdapter.h"
#include "ITreeViewMgr.h"

// General includes:
#include "ArticlePanelID.h"			// kArticlePanelWidgetID, kArticlePanelTreeWidgetID
#include "ConditionalTextUIID.h"	// kConditionalTextUIPanelWidgetID, kConditionTagListTreeViewWidgetID
#include "LayerPanelID.h"			// kLayerParentWidgetId - the Layers panel (0x4820), kLayerPanelTreeWidgetID
#include "NodeID.h"
#include "PersistUtils.h"			// ::GetDataBase
#include "SwatchesPanelID.h"		// kSwatchesPanelWidgetID, kSwatchListTreeWidgetID
#include "UIDNodeID.h"				// the Hyperlinks, Bookmarks and Conditional Text panels' rows - the widget library's public class

#include <cstring>
#include <string>
#include <vector>

// Project includes:
#include "KESPanelSelection.h"	// KESPanelSelection::Panel - the numbers the model half asks with
#include "KESUIPanelSelection.h"

namespace
{
	/** One panel, in the order of KESPanelSelection::Panel. */
	struct PanelOf
	{
		uint32		fPanel;		///< the panel's widget ID - what Window > ... shows
		uint32		fTree;		///< its tree's; 0 - no public name: the first tree found in the panel
		const char*	fName;		///< the panel, as a refusal names it
		const char*	fThings;	///< what its rows stand for, as a refusal says it
		const char*	fSays;		///< the words before the UID in a row's own description; nil - only UIDNodeID rows
		bool		fTopOnly;	///< only the root's own children are rows of the kind (a layer's items and an article's members are below)
	};
	const PanelOf kPanels[KESPanelSelection::kPanelCount] =
	{
		{ kSwatchesPanelWidgetID, kSwatchListTreeWidgetID, "Swatches", "swatches", "Swatch UID:", false },
		{ kLayerParentWidgetId, kLayerPanelTreeWidgetID, "Layers", "layers", "Item UID:", true },
		{ 0x13601, 0, "Hyperlinks", "hyperlinks", nil, false },		// kHyperlinkPanelWidgetID (source/open/interfaces/layout/HyperlinkPanelID.h)
		{ 0x17505, 0, "Bookmarks", "bookmarks", nil, false },		// the BookmarkPanel prefix 0x17500 + 5 (AdobePrefix.h; no public header names the panel)
		{ kConditionalTextUIPanelWidgetID, kConditionTagListTreeViewWidgetID, "Conditional Text", "conditions", nil, false },
		{ kArticlePanelWidgetID, kArticlePanelTreeWidgetID, "Articles", "articles", "Item UID:", true },		// (an article's own row says itself there; "Article UID:" is a member's, the article it is in)
	};

	/** The first widget under view (itself too) that is the tree asked for - by its ID, or, treeID 0, any tree. */
	IControlView* FindTree(IControlView* view, uint32 treeID, int32 depth)
	{
		if (view == nil || depth > 24)
			return nil;
		if (treeID != 0)
		{
			if (view->GetWidgetID() == WidgetID(treeID))
				return view;
		}
		else
		{
			InterfacePtr<ITreeViewController> controller(view, UseDefaultIID());
			if (controller != nil)
				return view;
		}
		InterfacePtr<IPanelControlData> children(view, UseDefaultIID());
		for (int32 i = 0; children != nil && i < children->Length(); ++i)
		{
			IControlView* const found = FindTree(children->GetWidget(i), treeID, depth + 1);
			if (found != nil)
				return found;
		}
		return nil;
	}

	/** The first widget on screen under view (itself too) with either ID. */
	IControlView* FindShown(IControlView* view, uint32 one, uint32 other, int32 depth)
	{
		if (view == nil || depth > 24 || !view->IsVisible())
			return nil;
		const uint32 id = view->GetWidgetID().Get();
		if (id == one || id == other)
			return view;
		InterfacePtr<IPanelControlData> children(view, UseDefaultIID());
		for (int32 i = 0; children != nil && i < children->Length(); ++i)
		{
			IControlView* const found = FindShown(children->GetWidget(i), one, other, depth + 1);
			if (found != nil)
				return found;
		}
		return nil;
	}

	IControlView* VisiblePanel(const PanelOf& p)
	{
		InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
		InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
		return (panelMgr != nil) ? panelMgr->GetVisiblePanel(WidgetID(p.fPanel)) : nil;
	}

	/** The Swatches panel's thumbnails, small or large, while it shows them in place of a list. */
	IControlView* ShownThumbnails(int32 panel)
	{
		return panel == KESPanelSelection::kSwatches ? FindShown(VisiblePanel(kPanels[panel]), kSwatchGridWidgetID, kLargeSwatchGridWidgetID, 0) : nil;
	}

	/** A document's swatches as the thumbnails stand: the one at a place there is the one at it here. Beside color groups, or with some
		kinds filtered out, they do not stand so - nil, and why. */
	ISwatchList* QueryInThumbnailOrder(IDataBase* db, IControlView* thumbnails, std::string& why)
	{
		InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
		InterfacePtr<ISwatchList> list(doc != nil ? doc->GetDocWorkSpace() : UIDRef(nil, kInvalidUID), UseDefaultIID());
		InterfacePtr<IColorGroupList> groups(list, UseDefaultIID());
		InterfacePtr<IListControlData> shown(thumbnails, UseDefaultIID());
		if (list == nil || groups == nil || shown == nil || groups->CountColorGroups() > 1 || shown->Length() != list->GetNumVisibleSwatches())
		{
			why = "the Swatches panel shows thumbnails, beside color groups or of some kinds of swatch alone, and which swatch one of them is cannot be told - "
				  "its Large List can: app.menuActions.itemByID(16396).invoke()";
			return nil;
		}
		return list.forget();
	}

	/** The panel's tree while the panel is shown; nil when it is not. Of two - the Swatches panel has one for each size of its list - the
		one on screen. */
	IControlView* ShownTree(const PanelOf& p)
	{
		IControlView* const panel = VisiblePanel(p);
		if (panel == nil)
			return nil;
		IControlView* const onScreen = (p.fTree != 0) ? FindShown(panel, p.fTree, p.fTree, 0) : nil;
		if (onScreen != nil)
			return onScreen;
		IControlView* const named = (p.fTree != 0) ? FindTree(panel, p.fTree, 0) : nil;
		return (named != nil) ? named : FindTree(panel, 0, 0);
	}

	/** The database of the document the panels show - the front one's; nil for none. */
	IDataBase* FrontDataBase()
	{
		IActiveContext* const context = GetExecutionContextSession()->GetActiveContext();
		IDocument* const front = (context != nil) ? context->GetContextDocument() : nil;
		return (front != nil) ? ::GetDataBase(front) : nil;
	}

	/** The UID a row stands for: a UIDNodeID's own, or the number after the panel's words in its description. kInvalidUID with
		spoke false when the row says none. */
	UID RowUID(const NodeID& node, const PanelOf& p, bool& spoke)
	{
		spoke = false;
		if (!node.IsValid())
			return kInvalidUID;
		if (node.GetNodeType() == UIDNodeID::kNodeType)
		{
			TreeNodePtr<UIDNodeID> row(node);
			spoke = true;
			return row->GetUID();
		}
		if (p.fSays == nil)
			return kInvalidUID;
		const std::string text = node.GetDescription().GetUTF8String();
		const size_t at = text.find(p.fSays);
		if (at == std::string::npos)
			return kInvalidUID;
		size_t i = at + std::strlen(p.fSays);
		while (i < text.size() && text[i] == ' ')
			++i;
		uint64 n = 0;
		bool digits = false;
		for (; i < text.size() && text[i] >= '0' && text[i] <= '9'; ++i)
		{
			n = n * 10 + static_cast<uint64>(text[i] - '0');
			digits = true;
			if (n > 0x7FFFFFFF)
				return kInvalidUID;
		}
		spoke = digits;
		return digits ? UID(static_cast<uint32>(n)) : kInvalidUID;
	}

	/** Whether the row is one of the root's own children. */
	bool IsTop(ITreeViewHierarchyAdapter* adapter, const NodeID& node)
	{
		const NodeID parent(adapter->GetParentNode(node));
		const NodeID root(adapter->GetRootNode());
		return parent.IsValid() && root.IsValid() && parent == root;
	}

	/** Every row below node to take(row), in the panel's order, depth first - the root's own children alone when the panel's
		rows of the kind are those. Stops when take answers false or the budget is spent (no panel shows that many rows). */
	template <typename Take>
	bool Walk(ITreeViewHierarchyAdapter* adapter, const NodeID& node, int32 depth, bool topOnly, int32& budget, Take& take)
	{
		const int32 count = adapter->GetNumChildren(node);
		for (int32 i = 0; i < count; ++i)
		{
			if (--budget < 0)
				return false;
			const NodeID row(adapter->GetNthChild(node, i));
			if (!row.IsValid())
				continue;
			if (!take(row))
				return false;
			if (!topOnly && depth < 32 && !Walk(adapter, row, depth + 1, topOnly, budget, take))
				return false;
		}
		return true;
	}

	/** Whether any row of the tree says what it stands for. */
	bool TreeSpeaks(ITreeViewHierarchyAdapter* adapter, const PanelOf& p)
	{
		bool spoke = false;
		int32 budget = 5000;
		auto heard = [&](const NodeID& row) -> bool
		{
			RowUID(row, p, spoke);
			return !spoke;
		};
		const NodeID root(adapter->GetRootNode());
		Walk(adapter, root, 0, p.fTopOnly, budget, heard);
		return spoke;
	}
}	// anonymous namespace


bool KESUIPanelSelection::Read(IDataBase* db, int32 panel, std::vector<UID>& outRows, std::string& why)
{
	outRows.clear();
	why.clear();
	if (panel < 0 || panel >= KESPanelSelection::kPanelCount || db == nil)
		return false;
	const PanelOf& p = kPanels[panel];
	// THE PANEL SHOWN, SHOWING THIS DOCUMENT: what a hidden panel holds selected is nobody's choice (PagesPanelSelection's
	//  lesson), and the panels show the front document's objects.
	if (FrontDataBase() != db)
		return false;
	if (IControlView* const thumbnails = ShownThumbnails(panel))
	{
		InterfacePtr<IListBoxController> box(thumbnails, UseDefaultIID());
		K2Vector<int32> lit;
		if (box != nil)
			box->GetSelected(lit);
		if (lit.size() == 0)
			return box != nil;
		InterfacePtr<ISwatchList> list(QueryInThumbnailOrder(db, thumbnails, why));
		for (int32 i = 0; list != nil && i < lit.size(); ++i)
			outRows.push_back(list->GetNthVisibleSwatch(lit[i]).GetUID());
		return list != nil;
	}
	IControlView* const tree = ShownTree(p);
	InterfacePtr<ITreeViewController> controller(tree, UseDefaultIID());
	InterfacePtr<ITreeViewHierarchyAdapter> adapter(tree, UseDefaultIID());
	if (controller == nil || adapter == nil)
		return false;
	NodeIDList selected;
	controller->GetSelectedItemsDisplayOrder(selected);
	int32 silent = 0;
	std::string heard;
	for (int32 i = 0; i < static_cast<int32>(selected.size()); ++i)
	{
		if (p.fTopOnly && !IsTop(adapter, selected[i]))
			continue;		// a layer's item, an article's member
		bool spoke = false;
		const UID uid = RowUID(selected[i], p, spoke);
		if (spoke)
		{
			if (uid != kInvalidUID)
				outRows.push_back(uid);
		}
		else
		{
			++silent;
			if (heard.empty())
				heard = selected[i].GetDescription().GetUTF8String();
		}
	}
	// A ROW THAT SAYS NOTHING: a swatch group's own row may (a group is no swatch). When no row of the tree says what it stands
	//  for, this version of InDesign words its rows otherwise: said, not answered as none selected.
	if (silent > 0 && outRows.empty() && !TreeSpeaks(adapter, p))
	{
		why = std::string("the ") + p.fName + " panel's rows do not say which " + p.fThings + " they stand for in this version of InDesign (a row says \""
			  + heard.substr(0, 120) + "\")";
		return false;
	}
	return true;
}

bool KESUIPanelSelection::Select(IDataBase* db, int32 panel, const std::vector<UID>& rows, std::string& why)
{
	why.clear();
	if (panel < 0 || panel >= KESPanelSelection::kPanelCount)
	{
		why = "no such panel";
		return false;
	}
	const PanelOf& p = kPanels[panel];
	// THE FRONT DOCUMENT'S ONLY: the panels show the front document's objects (the Links panel's, measured 2026-11-06).
	if (db == nil || FrontDataBase() != db)
	{
		why = std::string("the ") + p.fName + " panel shows the front document's " + p.fThings + " - bring this document to the front first";
		return false;
	}
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	if (panelMgr == nil)
	{
		why = "InDesign's panels could not be had";
		return false;
	}
	// Shown first, as Window > ... shows it. The keyboard is left where it is.
	if (!panelMgr->IsPanelWithWidgetIDShown(WidgetID(p.fPanel)))
		panelMgr->ShowPanelByWidgetID(WidgetID(p.fPanel), kFalse);
	if (IControlView* const thumbnails = ShownThumbnails(panel))
	{
		InterfacePtr<IListBoxController> box(thumbnails, UseDefaultIID());
		InterfacePtr<ISwatchList> list(QueryInThumbnailOrder(db, thumbnails, why));
		if (box == nil || list == nil)
			return false;
		std::vector<int32> places;
		for (size_t i = 0; i < rows.size(); ++i)
		{
			places.push_back(list->VisibleSwatchLocation(rows[i]));
			if (places[i] < 0)
			{
				why = "the one at " + std::to_string(i) + " (from 0) is not in the Swatches panel";
				return false;
			}
		}
		// (not told, as the rows below are not)
		box->DeselectAll(kTrue, kFalse);
		for (size_t i = 0; i < places.size(); ++i)
			box->Select(places[i], kTrue, kFalse);
		if (!places.empty())
			box->ScrollItemIntoView(places[0]);
		return true;
	}
	IControlView* const tree = ShownTree(p);
	InterfacePtr<ITreeViewController> controller(tree, UseDefaultIID());
	InterfacePtr<ITreeViewHierarchyAdapter> adapter(tree, UseDefaultIID());
	InterfacePtr<ITreeViewMgr> treeMgr(tree, UseDefaultIID());
	if (controller == nil || adapter == nil || treeMgr == nil)
	{
		why = std::string("the ") + p.fName + " panel's list could not be had";
		return false;
	}

	// Every row asked for found before anything changes: a UID no row stands for refuses the whole, nothing selected.
	std::vector<NodeID> found(rows.size());
	std::vector<bool> have(rows.size(), false);
	size_t left = rows.size();
	auto take = [&](const NodeID& row) -> bool
	{
		bool spoke = false;
		const UID uid = RowUID(row, p, spoke);
		for (size_t i = 0; uid != kInvalidUID && i < rows.size(); ++i)
			if (!have[i] && rows[i] == uid)
			{
				found[i] = row;
				have[i] = true;
				--left;
			}
		return left > 0;
	};
	const NodeID root(adapter->GetRootNode());
	int32 budget = 200000;
	if (left > 0 && root.IsValid())
		Walk(adapter, root, 0, p.fTopOnly, budget, take);
	for (size_t i = 0; i < rows.size(); ++i)
		if (!have[i])
		{
			why = "the one at " + std::to_string(i) + " (from 0) has no row in the " + p.fName + " panel";
			return false;
		}

	// A closed parent - a swatch group, a bookmark holding others - opened from the top down, as a person opens it to click.
	for (size_t i = 0; i < found.size(); ++i)
	{
		std::vector<NodeID> up;
		NodeID at(adapter->GetParentNode(found[i]));
		while (at.IsValid() && !(at == root) && up.size() < 32)
		{
			up.push_back(at);
			at = NodeID(adapter->GetParentNode(at));
		}
		for (size_t u = up.size(); u > 0; --u)
			if (!treeMgr->IsNodeExpanded(up[u - 1]))
				treeMgr->ExpandNode(up[u - 1]);
	}
	// NOT TOLD (notifyOfChange kFalse): a click in the Swatches panel applies the swatch to what is selected on the layout, and
	//  one in the Conditional Text panel the condition to the selected text - the panels act on their tree's selection change.
	//  Selecting rows here changes no document: the rows are lit (changeHilite), and the controller holds them for whoever
	//  reads it - the panels' own menus, this file's Read.
	controller->DeselectAll(kFalse, kTrue);
	for (size_t i = 0; i < found.size(); ++i)
		controller->Select(found[i], kFalse, kTrue);
	if (!found.empty())
		treeMgr->ScrollToNode(found[0], ITreeViewMgr::eScrollIntoView);
	return true;
}

// End, KESUIPanelSelection.cpp.
