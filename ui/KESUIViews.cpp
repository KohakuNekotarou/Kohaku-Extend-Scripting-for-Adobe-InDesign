//========================================================================================
//
//  KESUIViews.cpp - see KESUIViews.h. No state in this file: both plug-ins may compile it.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "ICommand.h"
#include "IControlView.h"
#include "IDataBase.h"
#include "IDocument.h"
#include "IHierarchy.h"					// GetSpreadUID - which spread a page is on
#include "ILayoutCmdData.h"				// what kSetPageCmdBoss is given
#include "ILayoutControlData.h"
#include "IPanelControlData.h"			// FindWidget - the view inside a split window's second pane
#include "IPanorama.h"
#include "ISpread.h"					// the spread that holds a page - kSetPageCmdBoss wants it in the item list
#include "IUIDData.h"					// and the page itself, which is what makes it a PAGE command
#include "IWidgetParent.h"				// a split pane's panorama lives on its parent

// General includes:
#include "CmdUtils.h"
#include "ErrorUtils.h"					// GlobalErrorStatePreserver - a failed move must not take later commands down
#include "LayoutUIID.h"					// kLayoutWidgetID / kLayoutSecondaryPanelWidgetID
#include "PersistUtils.h"
#include "SpreadID.h"					// kSetPageCmdBoss
#include "UIDList.h"
#include "widgetid.h"					// IID_IPANORAMA

// Project includes:
#include "KESUIViews.h"


/** The panorama of a layout view - the object that knows where it is looking - addref'd, or nil. */
IPanorama* KESUIViews::QueryPanoramaOf(IControlView* view)
{
	if (view == nil)
		return nil;

	InterfacePtr<IPanorama> direct(view, UseDefaultIID());
	if (direct != nil)
	{
		direct->AddRef();
		return direct.get();
	}

	// A SPLIT LAYOUT PANE HOLDS NO PANORAMA OF ITS OWN and its parent does. Another plug-in walks the same
	//  step for the same reason.
	InterfacePtr<IWidgetParent> parent(view, UseDefaultIID());
	if (parent == nil)
		return nil;
	return static_cast<IPanorama*>(parent->QueryParentFor(IID_IPANORAMA));
}


/** Puts a PAGE into one view - the spread that holds it, and which page of that spread is current.
	(This description stood above ResolveTarget until 2026-10-12.)

	kSetPageCmdBoss, NOT kSetSpreadCmdBoss, AND THE DIFFERENCE IS VISIBLE ON SCREEN. The spread
	 command moves the view and says nothing about pages; this one also tells the view WHICH PAGE
	 is the current one - which is what the page field at the bottom of the layout window reads,
	 and what "current page" means to every other part of InDesign. On a facing-pages document the
	 spread command alone leaves that field naming whichever page it liked.
	 THE FIRST VERSION OF THIS FILE USED kSetSpreadCmdBoss, and it showed at once: with
	  kSetPageCmdBoss the layout view's page field names the right page as well.

	THERE IS NO EXAMPLE OF THIS COMMAND ANYWHERE IN THE SDK. Measured 2026-09-01: zero hits
	 for kSetPageCmdBoss in the whole of source/, declaration aside (SpreadID.h:111). The shape
	 below comes from an earlier Kohaku plug-in - KESLayout.cpp in
	 InDesignSDK_KohakuExtendScript_Plug-In - which is the only worked example that exists.
	IT WANTS BOTH HALVES: the SPREAD in the item list, and the PAGE in an IUIDData. Giving it only
	 the spread is the same as the older command.

	@return true when the command ran. */
bool KESUIViews::EnsureViewShowsPage(IControlView* view, IDataBase* db, UID pageUID)
{
	if (view == nil || db == nil || pageUID == kInvalidUID)
		return false;

	InterfacePtr<IHierarchy> pageHier(db, pageUID, UseDefaultIID());
	if (pageHier == nil)
		return false;
	const UID spreadUID = pageHier->GetSpreadUID();
	if (spreadUID == kInvalidUID)
		return false;

	InterfacePtr<ILayoutControlData> layout(view, UseDefaultIID());
	if (layout == nil)
		return false;

	// THE COMMAND NAMES A VIEW, so what it is given is THAT VIEW'S OWN document.
	IDocument* const viewDoc = layout->GetDocument();
	if (viewDoc == nil || ::GetDataBase(viewDoc) != db)
		return false;		// a UID means nothing outside the database it came from

	// A FAILED MOVE MUST NOT ESCAPE. An error left standing rolls back work that had nothing to
	//  do with it, and clearing it unconditionally
	//  would also clear one that was already set on the way in - which is what this class is for.
	GlobalErrorStatePreserver keepErrorState;

	InterfacePtr<ICommand> setPageCmd(CmdUtils::CreateCommand(kSetPageCmdBoss));
	if (setPageCmd == nil)
		return false;

	InterfacePtr<ISpread> spread(db, spreadUID, UseDefaultIID());
	if (spread == nil)
		return false;
	setPageCmd->SetItemList(UIDList(spread));

	InterfacePtr<ILayoutCmdData> cmdData(setPageCmd, UseDefaultIID());
	if (cmdData == nil)
		return false;
	cmdData->Set(::GetUIDRef(viewDoc), layout);

	InterfacePtr<IUIDData> uidData(setPageCmd, UseDefaultIID());
	if (uidData == nil)
		return false;
	uidData->Set(UIDRef(db, pageUID));

	if (CmdUtils::ProcessCommand(setPageCmd) != kSuccess)
	{
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		return false;
	}
	return true;
}


/** The layout view a widget found under a point belongs to (2026-12-11): the view itself, the one inside a split window's second
	pane, or the view a widget lies inside - the type tool puts a text editor of its own (kTextEditorBoss) over the words being
	edited, so the point there named that widget, and the layout's readers (PointOnLayout - a double or middle click there was told
	nowhere - and WhatIsAt) took it for no layout. Nil for a ruler, a scroll bar, anything beside the view. */
IControlView* KESUIViews::LayoutViewAt(IControlView* under)
{
	IControlView* at = under;
	for (int32 up = 0; at != nil && up < 8; ++up)
	{
		if (at->GetWidgetID() == kLayoutWidgetID)
			return at;
		if (at->GetWidgetID() == kLayoutSecondaryPanelWidgetID)
		{
			InterfacePtr<IPanelControlData> second(at, UseDefaultIID());
			return (second != nil) ? second->FindWidget(kLayoutWidgetID) : nil;
		}
		InterfacePtr<IWidgetParent> parentOf(at, UseDefaultIID());
		IPMUnknown* const parent = (parentOf != nil) ? parentOf->GetParent() : nil;		// not counted (IWidgetParent.h)
		InterfacePtr<IControlView> parentView(parent, UseDefaultIID());
		at = parentView.get();		// a widget of the window's, alive while the window is, as FindWidget's answers are
	}
	return nil;
}

// End, KESUIViews.cpp.
