//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KESUI)
//
//  KESUIUiReader.cpp - InDesign's own user interface, asked and set for the kes names (IKESUiReader): the front layout view,
//  panels by name with their place, box and close box, the Book, Pages and Links panels, the keyboard shortcuts, the person's recent
//  actions, InDesign's own window. Reading the user interface for the MCP tools is KIDMCPUIInspect.cpp's.
//
//  WHY IT IS HERE (2026-10-24). Every reading below calls the
//  user interface - the panel manager, widgets, the layout view - and the guide puts code that "directly make[s] calls to UI
//  components" outside a model plug-in's content (vol1-06): a reading's place follows what it calls, not whether it links.
//
//  MAIN THREAD ONLY, as all of the UI half is.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IApplication.h"
#include "IControlView.h"			// GetFrame / ViewToGlobal - a widget's own space to the screen
#include "IDialogMgr.h"				// GetFrontmostDialogWindow / IsModalDialogOpen
#include "IPanelMgr.h"				// GetPanelCount / GetNthPanelInfo / IsPanelWithWidgetIDShown
#include "PaletteRef.h"
#include "PaletteRefUtils.h"		// the palette tree: a panel's tab and dock
#include "ISession.h"
#include "IWindow.h"				// the FULL type is needed: IDialogMgr.h only forward-declares
#include "IPanelControlData.h"		// a panel's children
#include "IWidgetParent.h"

// The layout views and what stands in them:
#include "ILayoutUIUtils.h"			// QueryFrontView - which layout window a person is looking at
#include "ILayoutControlData.h"		// that view's document and the spread it is showing
#include "ISpread.h"
#include "IPageList.h"
#include "IGeometry.h"
#include "IDocument.h"
#include "IDataBase.h"
#include "TransformUtils.h"
#include "UIDList.h"
#include "Utils.h"

// General includes:
#include "CAlert.h"					// Get/SetShowAlerts - a Python script's request made as ExtendScript's (ScriptRequestBegins)
#include "PMString.h"
#include "PersistUtils.h"			// ::GetDataBase
#include "ProgressBar.h"			// SuppressProgressBarDisplay - the same

#include <windows.h>

#include <algorithm>
#include <sstream>
#include <vector>

#include "CPMUnknown.h"
#include "IActiveContext.h"			// GetContextView - the active context's view (ActiveViewSpread)
#include "ISelectionManager.h"		// BroadcastQueuedMessages - app.kesSendSelection
#include "IDocumentPresentation.h"	// a layout window
#include "IHierarchy.h"
#include "ILayoutControlViewHelper.h"	// the frontmost item under a point
#include "IPanorama.h"				// the zoom
#include "ISpreadList.h"
#include "IWindowUtils.h"			// QueryWindowUnderPoint
#include "LayoutUIID.h"				// kLayoutWidgetID, kSolidHitTestHandlerBoss

// Project includes:
#include "IKESUiReader.h"
#include "KESUIFrozenViews.h"	// HoldLayoutViews
#include "IStringData.h"			// PanelPlacement - the name a scripting Panel (kPanelScriptBoss) carries
#include "KESUIBookPanel.h"		// FrontBookFile / BookSelection - the Book panel's walk
#include "KESUIShortcuts.h"		// the Keyboard Shortcuts dialog's work (ActionShortcuts ... DeleteShortcutSet forward there)
#include "KESUIMainWindow.h"		// InDesign's own window (AppWindow ... SetAppWindowState forward there)
#include "KESUIRepeat.h"			// the person's recent actions (RecentActions ... WatchActions forward there)
#include "KESUIPanelSelection.h"	// six panels' selected rows (PanelSelection / SelectInPanel forward there)
#include "ILayoutViewUtils.h"		// IsSplitLayoutViewShown / ToggleSplitLayoutView - SplitView
#include "IPresentationList.h"		// a document's windows in the order opened - QueryLayoutWindowInOrder
#include "IScript.h"				// a window's scripting object - QueryLayoutWindowInOrder
#include "IUIDListControlData.h"	// the Pages panel's own list of what is selected in it - PagesPanelSelection
#include "IPathSelectionSuite.h"	// the Direct Selection tool's points - PathPointSelection / SelectPathPoints (2026-11-08)
#include "PathSelectionList.h"
#include "PathTypes.h"				// PointSelector, kAnchorPt
#include "ILinksUIUtils.h"			// GetLinksSelectedInPanel - the Links panel's own answer (LinksPanelSelection)
#include "LinksUIID.h"				// kLinksUIPanelWidgetID - is the Links panel shown
#include "PagesPanelID.h"			// kPagesPanelWidgetID
#include "IMasterSpread.h"			// a parent spread - PagesPanelSelection puts parent pages after the document's
#include "IRefPointUIUtils.h"		// GetReferencePointPosition - the Transform panel's reference point (TransformReferencePosition)
#include "KESUIID.h"				// kKESUIUiReaderImpl
#include "IActionComponent.h"		// UiByPlugIn: an action's component, asked only for its class
#include "IActionManager.h"
#include "IClassInfo.h"				// ... and the class's owner
#include "IDocumentUIUtils.h"		// DocumentHasWindow, FrontWindowsSplit
#include "IObjectModel.h"
#include "DocumentPresFindCriteria.h"	// FindPresCriteria::accept_all
#include "KESUIActionNames.h"	// an action's name as a person reads it
#include "KESUIPanels.h"			// a panel found, placed in words, given a size
#include "KESUIRepeatRules.h"	// IsMinedAction
#include "KESUIViews.h"			// LayoutViewAt
#include "KESPlainText.h"

using KESUIActionNames::DisplayName;
using KESUIActionNames::ShownName;
using KESUIActionNames::WithoutTrailingAccelerator;
using KESUIPanels::ContainerOf;
using KESUIPanels::FloatingDockOf;
using KESUIPanels::PalettePlace;
using KESUIPanels::QueryPanelView;
using KESUIPanels::Resized;
using KESUIPanels::ResizePanel;
using KESUIPanels::TranslatedPanelName;
using KESUIRepeatRules::IsMinedAction;
using KESUIViews::LayoutViewAt;

class KESUIUiReader : public CPMUnknown<IKESUiReader>
{
public:
	KESUIUiReader(IPMUnknown* boss) : CPMUnknown<IKESUiReader>(boss) {}
	virtual ~KESUIUiReader() {}

	virtual bool FrontLayoutView(IDataBase*& db, UID& spread, std::string& docName, std::string& why);
	virtual bool RedrawFrontView();
	virtual bool FrontBookFile(IDFile& outFile);
	virtual bool BookSelection(const IDFile& bookFile, std::vector<UID>& outContents, int32& outTotal);
	virtual bool PanelPlacement(IPMUnknown* panelScript, std::string& outPlace, bool& outIcons, bool& outClosed);
	virtual bool PointOnLayout(int32 x, int32 y, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem);
	virtual void PanelsNamed(const std::string& name, std::vector<uint32>& outWidgetIDs, std::vector<std::string>& outShown);
	virtual bool ViewLocation(IPMUnknown* layoutWindowScript, bool centre, PMPoint& out);
	virtual bool ScrollView(IPMUnknown* layoutWindowScript, bool centre, const PMPoint& to, PMPoint& outEnded);
	virtual bool ItemAt(IPMUnknown* layoutWindowScript, const PMPoint& where, bool locked, IDataBase*& outDb, UID& outItem);
	virtual bool ActionShortcuts(int32 actionID, std::vector<std::string>& outContexts, std::vector<std::string>& outKeys);
	virtual bool ChangeShortcut(int32 actionID, bool add, const std::string& keys, const std::string& context, std::string& outSpelled,
								bool& outSaved, std::string& why);
	virtual bool ActionForShortcut(const std::string& keys, const std::string& context, int32& outActionID, std::string& outSpelled,
								   std::string& why);
	virtual void ShortcutContexts(std::vector<std::string>& outNames, std::vector<std::string>& outShown);
	virtual void AllShortcuts(std::vector<int32>& outActions, std::vector<std::string>& outAreas, std::vector<std::string>& outNames,
							  std::vector<std::string>& outContexts, std::vector<std::string>& outKeys);
	virtual bool ShortcutSets(std::vector<std::string>& outNames, std::vector<int32>& outFlags, std::string& why);
	virtual bool NewShortcutSet(const std::string& name, const std::string& basedOn, std::string& why);
	virtual bool DeleteShortcutSet(const std::string& name, std::string& why);
	virtual bool SplitView(IPMUnknown* layoutWindowScript, int32 set, bool& outSplit);
	virtual IPMUnknown* QueryLayoutWindowInOrder(IDataBase* db, int32 n, int32& outCount);
	virtual bool PagesPanelSelection(IDataBase* db, std::vector<UID>& outPages);
	virtual bool TransformReferencePosition(IDataBase* db, int32& outPosition);
	virtual bool LinksPanelSelection(IDataBase* db, std::vector<UID>& outLinks);
	virtual bool SelectLinksInPanel(IDataBase* db, const std::vector<UID>& links, std::string& why);
	virtual bool SendSelection(std::string& why);
	virtual bool PointOnLayoutCovered(int32 x, int32 y, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem);
	virtual bool PathPointSelection(IDataBase*& outDb, std::vector<UID>& outItems, std::vector<int32>& outPaths, std::vector<int32>& outPoints,
		std::string& why);
	virtual bool SelectPathPoints(IDataBase* db, const std::vector<UID>& items, const std::vector<int32>& paths, const std::vector<int32>& points,
		int32 mode, std::string& why);
	virtual bool SetPanelIconic(IPMUnknown* panelScript, bool iconic, std::string& why);
	virtual bool BringBookToFront(const IDFile& bookFile, std::string& why);
	virtual bool SelectBookContents(const IDFile& bookFile, const std::vector<UID>& contents, std::string& why);
	virtual bool SelectPagesInPanel(IDataBase* db, const std::vector<UID>& pages, std::string& why);
	virtual void* ScriptRequestBegins(bool showAlerts, bool showDialogs);
	virtual void ScriptRequestDone(void* begun);
	virtual int32 HoldLayoutViews(bool hold);
	virtual uint32 PanelWidgetOfScript(IPMUnknown* panelScript);
	virtual bool AppWindow(int32& left, int32& top, int32& right, int32& bottom, int32& state, std::string& why);
	virtual bool SetAppWindowBounds(int32 left, int32 top, int32 right, int32 bottom, std::string& why);
	virtual bool SetAppWindowState(int32 state, std::string& why);
	virtual void RecentActions(std::vector<KESRecentAction>& out);
	virtual bool RepeatRecentAction(int32 number, std::string& why);
	virtual bool WatchActions(bool on, std::string& why);
	virtual void Warn(const std::string& text);

	virtual bool DocumentHasWindow(IDataBase* db);
	virtual bool PanelBox(uint32 widgetID, int32& left, int32& top, int32& right, int32& bottom, std::string& why);
	virtual bool SetPanelBox(uint32 widgetID, int32 left, int32 top, int32 right, int32 bottom, std::string& why);
	virtual bool ClosePanel(uint32 widgetID, bool closed, std::string& why);
	virtual bool UiByPlugIn(std::vector<std::pair<uint32, std::string>>& menus, std::vector<std::pair<uint32, std::string>>& panels);
	virtual void ShortcutWindowsKeys(int32 actionID, std::vector<std::pair<uint32, uint32> >& outKeys, std::vector<std::string>& outSpelled);
	virtual void HeardActions(std::string& out);
	virtual bool MinedAction(int32 actionID, bool forState);
	virtual bool PanelSelection(IDataBase* db, int32 panel, std::vector<UID>& outRows, std::string& why);
	virtual bool SelectInPanel(IDataBase* db, int32 panel, const std::vector<UID>& rows, std::string& why);

private:
	/** PointOnLayout's reading; `covered` - a pretend pointer's - skips the question of whose window is in front. */
	bool PointOnLayoutAsked(int32 x, int32 y, bool covered, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem);
};

CREATE_PMINTERFACE(KESUIUiReader, kKESUIUiReaderImpl)


// ---------------------------------------------------------------------------------------------------------------------
//  THE FRONT LAYOUT VIEW, for the model half's mark tool (2026-10-24 - the lines came from KIDMCPMarkWhere::Resolve and
//  KIDMCPMarkTool, where the model half asked the view itself). Utils<ILayoutUIUtils>'s arrow is not checked, so Exists() comes first.
// ---------------------------------------------------------------------------------------------------------------------

bool KESUIUiReader::FrontLayoutView(IDataBase*& db, UID& spread, std::string& docName, std::string& why)
{
	db = nil;
	spread = kInvalidUID;
	docName.clear();
	why.clear();

	Utils<ILayoutUIUtils> layoutUiUtils;
	InterfacePtr<IControlView> front(layoutUiUtils.Exists() ? layoutUiUtils->QueryFrontView() : nil);
	if (front == nil)
	{
		why = "no layout window is in front, so the mark has no place on the screen to photograph. "
			  "A story editor in front, or no document window at all, both arrive here.";
		return false;
	}

	InterfacePtr<ILayoutControlData> layout(front, IID_ILAYOUTCONTROLDATA);
	if (layout == nil)
	{
		why = "the front view does not answer ILayoutControlData, so it is not showing a spread";
		return false;
	}

	IDocument* const viewDoc = layout->GetDocument();
	if (viewDoc != nil)
	{
		db = ::GetDataBase(viewDoc);
		PMString name;
		viewDoc->GetName(name);
		name.SetTranslatable(kFalse);
		docName = name.GetUTF8String();
	}
	spread = layout->GetSpreadRef().GetUID();
	return true;
}

bool KESUIUiReader::RedrawFrontView()
{
	Utils<ILayoutUIUtils> layoutUiUtils;
	InterfacePtr<IControlView> front(layoutUiUtils.Exists() ? layoutUiUtils->QueryFrontView() : nil);
	if (front == nil)
		return false;
	// DRAWN NOW: ForceRedraw(nil, kTrue) draws the invalid region of the view here and now (IControlView.h:281-286).
	front->ForceRedraw(nil, kTrue);
	return true;
}

/* FrontBookFile / BookSelection (2026-11-02, app.kesFrontBook and book.kesSelectedBookContents) - KESUIBookPanel's. */
bool KESUIUiReader::FrontBookFile(IDFile& outFile)
{
	return KESUIBookPanel::FrontBookFile(outFile);
}

bool KESUIUiReader::BookSelection(const IDFile& bookFile, std::vector<UID>& outContents, int32& outTotal)
{
	return KESUIBookPanel::BookSelection(bookFile, outContents, outTotal);
}


/* PanelPlacement (2026-11-02, panel.kesPlacement / kesIconic / kesClosed)
   The scripting Panel (kPanelScriptBoss) carries the panel's name in IStringData, and the panel manager answers that name with
   the panel (GetPanelFromPanelName - not AddRef'd, as GetPanelFromWidgetID is not). The place is the panels listing's own
   (PalettePlace), so the two never disagree; the column's icon mode and the container's closed mark are asked of the palette
   tree as PalettePlace asks them, each step checked before the next (PaletteRefUtils.h says nothing of an invalid PaletteRef). */
namespace
{
/* A panel's name as a person reads it: a menu's "(&P)" and "&" and a trailing "..." or space left out - and, `folded`, ASCII letters
   in lower case (a name a caller typed: "tools" for "Tools"). PanelPlacement's and PanelsNamed's one comparison. */
std::string PlainPanelName(std::string s, bool folded)
{
	for (size_t at = s.find("(&"); at != std::string::npos && at + 3 < s.size() + 1; at = s.find("(&"))
	{
		const size_t close = s.find(')', at);
		if (close == std::string::npos || close > at + 4)
			break;
		s.erase(at, close - at + 1);
	}
	s.erase(std::remove(s.begin(), s.end(), '&'), s.end());
	while (!s.empty() && (s.back() == '.' || s.back() == ' '))
		s.pop_back();
	return folded ? KESPlainText::Lower(s) : s;
}

/* The caption on the tab of the panel the list's entry stands for - "" when it has no palette. */
std::string TabLabelOf(IPanelMgr* panelMgr, const UID& uid)
{
	IDataBase* const panelDB = ::GetDataBase(panelMgr);
	if (panelDB == nil || uid == kInvalidUID)
		return std::string();
	InterfacePtr<IControlView> view(panelDB, uid, UseDefaultIID());
	const PaletteRef container = (view != nil) ? panelMgr->GetPaletteRefContainingPanel(view) : PaletteRef();
	if (!container.IsValid())
		return std::string();
	PMString label = PaletteRefUtils::GetPaletteLabel(container);
	label.SetTranslatable(kFalse);
	return label.GetUTF8String();
}

/* Every panel of the list the plain `want` names - its key as it is, translated whole, or by its last part - with the name the
   panels listing shows. */
void PanelsMatching(IPanelMgr* panelMgr, const std::string& want, bool folded, std::vector<WidgetID>& outIDs, std::vector<std::string>& outShown)
{
	const uint32 count = panelMgr->GetPanelCount();
	for (uint32 i = 0; i < count; ++i)
	{
		UID uid;
		ActionID action;
		WidgetID widgetID;
		PMString raw;
		if (!panelMgr->GetNthPanelInfo(i, uid, &action, &widgetID, &raw))
			continue;
		bool composite = false;
		const std::string key = raw.GetUTF8String();
		// AN ENTRY WITH NO NAME (2026-12-09, measured with a C++ probe: the 13 HTML extension panels - PDF Comments, Media,
		//  Version History, CC Libraries, Learn, Home ...): the panel list holds "" for them, and their name is on their tab
		//  alone - the name the scripting Panel carries. panel.kesClosed refused them as naming no panel until this.
		const std::string shown = key.empty() ? TabLabelOf(panelMgr, uid) : TranslatedPanelName(raw, composite);
		if (shown.empty())
			continue;
		const size_t gt = shown.rfind(" > ");
		const std::string last = (gt == std::string::npos) ? shown : shown.substr(gt + 3);
		if (want == PlainPanelName(key, folded) || want == PlainPanelName(shown, folded) || want == PlainPanelName(last, folded))
		{
			outIDs.push_back(widgetID);
			outShown.push_back(shown);
		}
	}
	// By the tab's caption when no name of the list is it: the list may call a panel by its menu item, the tab as a person reads it.
	for (uint32 i = 0; outIDs.empty() && i < count; ++i)
	{
		UID uid;
		ActionID action;
		WidgetID widgetID;
		PMString raw;
		if (!panelMgr->GetNthPanelInfo(i, uid, &action, &widgetID, &raw))
			continue;
		const std::string tab = TabLabelOf(panelMgr, uid);
		if (!tab.empty() && want == PlainPanelName(tab, folded))
		{
			outIDs.push_back(widgetID);
			outShown.push_back(tab);
		}
	}
}

/* The names of the list a mistyped `want` (plain, folded) may have meant: one holds the other, or both begin with the same four
   letters. At most five. */
void PanelsNear(IPanelMgr* panelMgr, const std::string& want, std::vector<std::string>& out)
{
	if (want.size() < 3)
		return;
	const uint32 count = panelMgr->GetPanelCount();
	for (uint32 i = 0; i < count && out.size() < 5; ++i)
	{
		UID uid;
		ActionID action;
		WidgetID widgetID;
		PMString raw;
		if (!panelMgr->GetNthPanelInfo(i, uid, &action, &widgetID, &raw))
			continue;
		std::string name = TabLabelOf(panelMgr, uid);
		if (name.empty())
		{
			bool composite = false;
			name = TranslatedPanelName(raw, composite);
			const size_t gt = name.rfind(" > ");
			if (gt != std::string::npos)
				name = name.substr(gt + 3);
		}
		name = PlainPanelName(name, false);
		const std::string plain = PlainPanelName(name, true);
		if (plain.size() < 3)
			continue;
		const bool alike = plain.find(want) != std::string::npos || want.find(plain) != std::string::npos
						  || (want.size() >= 4 && plain.compare(0, 4, want, 0, 4) == 0);
		if (alike && std::find(out.begin(), out.end(), name) == out.end())
			out.push_back(name);
	}
}

/* The panel a scripting Panel (kPanelScriptBoss) stands for - PanelPlacement's and SetPanelIconic's one finding - not AddRef'd, as
   the panel manager's answers are not; nil when it names none. */
IControlView* PanelOfScript(IPMUnknown* panelScript, IPanelMgr* panelMgr)
{
	InterfacePtr<IStringData> name(panelScript, IID_ISTRINGDATA);
	if (name == nil || panelMgr == nil || name->Get().IsEmpty())
		return nil;
	IControlView* panel = panelMgr->GetPanelFromPanelName(name->Get());
	// NOT BY THAT NAME ALONE (measured 2026-11-02: every panel, the shown Tools one too, read "" so): the panel list holds
	//  untranslated keys ("StylesSubmenu:CharStyles_Menu" - TranslatedPanelName) and the scripting Panel a translated name
	//  ("Character Styles"). So the list is walked and each key compared as it is, translated whole, and by its last part - a menu's
	//  "&" and "(&P)" and a trailing "..." left out of both sides (PanelsMatching - the panel tool's name finds them the same way).
	if (panel == nil && ::GetDataBase(panelMgr) != nil)
	{
		std::vector<WidgetID> ids;
		std::vector<std::string> shown;
		PanelsMatching(panelMgr, PlainPanelName(name->Get().GetUTF8String(), false), false, ids, shown);
		if (!ids.empty())
			panel = panelMgr->GetPanelFromWidgetID(ids.front());
	}
	// A book's panel is named for the book's file ("bookA.indb", measured): found by the book it shows.
	if (panel == nil)
		panel = KESUIBookPanel::PanelOfBookNamed(name->Get().GetUTF8String());
	return panel;
}
}	// anonymous namespace

bool KESUIUiReader::PanelPlacement(IPMUnknown* panelScript, std::string& outPlace, bool& outIcons, bool& outClosed)
{
	outPlace.clear();
	outIcons = false;
	outClosed = false;
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	IControlView* const panel = PanelOfScript(panelScript, panelMgr);
	if (panel == nil)
		return false;

	outPlace = PalettePlace(panel);

	const PaletteRef container = panelMgr->GetPaletteRefContainingPanel(panel);
	if (container.IsValid())
	{
		outClosed = PaletteRefUtils::GetIsClosed(container) ? true : false;
		const PaletteRef group = PaletteRefUtils::GetParentOfPalette(container);
		const PaletteRef column = group.IsValid() ? PaletteRefUtils::GetParentOfPalette(group) : PaletteRef();
		if (column.IsValid() && PaletteRefUtils::IsTabPane(column))
			outIcons = (PaletteRefUtils::GetTabPaneMode(column) == PaletteRefUtils::kIcon_TabPaneMode);
	}
	// THE WORDS AND THE FLAG AGREE (2026-11-02, the first run): PalettePlace says "toolbar" / "controlbar" and no more, and the
	//  Control panel, closed, read "controlbar" beside kesClosed true.
	if (outClosed && outPlace.find(" closed") == std::string::npos)
		outPlace += " closed";
	return true;
}


/* SetPanelIconic (2026-11-10, panel.kesIconic set)
   See IKESUiReader::SetPanelIconic. The column is asked as PanelPlacement asks it; the mode set as the panel tool's fold and
   show set it (KIDMCPUIWindows ShowPanel - SetTabPaneMode, then the layout run, then read back). A closed panel's column is left
   alone: its tab group may stand there with the panels of others (the closed mark is the
   group's). */
bool KESUIUiReader::SetPanelIconic(IPMUnknown* panelScript, bool iconic, std::string& why)
{
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	IControlView* const panel = PanelOfScript(panelScript, panelMgr);
	if (panel == nil)
	{
		why = "it names no panel InDesign has";
		return false;
	}
	const PaletteRef container = panelMgr->GetPaletteRefContainingPanel(panel);
	const PaletteRef group = container.IsValid() ? PaletteRefUtils::GetParentOfPalette(container) : PaletteRef();
	const PaletteRef column = group.IsValid() ? PaletteRefUtils::GetParentOfPalette(group) : PaletteRef();
	if (container.IsValid() && (PaletteRefUtils::GetIsClosed(container) || (group.IsValid() && PaletteRefUtils::GetIsClosed(group))))
	{
		why = "the panel is closed - open it first (panel.visible = true)";
		return false;
	}
	if (!column.IsValid() || !PaletteRefUtils::IsTabPane(column))
	{
		why = "the panel stands in no column that folds into icons (the Tools and Control panels have none)";
		return false;
	}
	const PaletteRefUtils::TabPaneMode want = iconic ? PaletteRefUtils::kIcon_TabPaneMode : PaletteRefUtils::kExpanded_TabPaneMode;
	if (PaletteRefUtils::GetTabPaneMode(column) != want)
	{
		PaletteRefUtils::SetTabPaneMode(column, want);
		PaletteRefUtils::ForcePaletteSystemToPerformLayout();
	}
	if (PaletteRefUtils::GetTabPaneMode(column) != want)
	{
		why = std::string("InDesign did not ") + (iconic ? "fold its column into icons" : "unfold its column");
		return false;
	}
	return true;
}

/* BringBookToFront / SelectBookContents (2026-11-10, app.kesFrontBook and book.kesSelectedBookContents set) -
   KESUIBookPanel's. */
bool KESUIUiReader::BringBookToFront(const IDFile& bookFile, std::string& why)
{
	return KESUIBookPanel::BringToFront(bookFile, why);
}

bool KESUIUiReader::SelectBookContents(const IDFile& bookFile, const std::vector<UID>& contents, std::string& why)
{
	return KESUIBookPanel::Select(bookFile, contents, why);
}


/* PointOnLayout
   See IKESUiReader::PointOnLayout. The layout view is found as WhatIsAt finds it when nothing covers the point (the
   window under it, its primary view converting the point, FindWidget answering which pane); the page and the item as
   LayoutAt reads them.
*/
bool KESUIUiReader::PointOnLayout(int32 x, int32 y, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem)
{
	return PointOnLayoutAsked(x, y, false, outDb, outPage, outX, outY, outItem);
}

/* PointOnLayoutCovered - see IKESUiReader::PointOnLayoutCovered (2026-11-07 late night).
*/
bool KESUIUiReader::PointOnLayoutCovered(int32 x, int32 y, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem)
{
	return PointOnLayoutAsked(x, y, true, outDb, outPage, outX, outY, outItem);
}

bool KESUIUiReader::PointOnLayoutAsked(int32 x, int32 y, bool covered, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY,
										  UID& outItem)
{
	outDb = nil;
	outPage = kInvalidUID;
	outItem = kInvalidUID;
	outX = 0;
	outY = 0;

	// ANOTHER APPLICATION'S WINDOW IN FRONT THERE: the pointer is over that, not over InDesign's layout. (Not asked for a pretend
	//  pointer, which stands for a person's over InDesign - PointOnLayoutCovered.)
	if (!covered)
	{
		POINT point;
		point.x = x;
		point.y = y;
		const HWND front = ::WindowFromPoint(point);
		DWORD frontPid = 0;
		if (front != nil)
			::GetWindowThreadProcessId(front, &frontPid);
		if (front == nil || frontPid != ::GetCurrentProcessId())
			return false;
	}

	Utils<IWindowUtils> windowUtils;
	if (!windowUtils.Exists())
		return false;
	GSysPoint global;
	global.x = x;
	global.y = y;
	InterfacePtr<IWindow> window(windowUtils->QueryWindowUnderPoint(global, kFalse));
	InterfacePtr<IDocumentPresentation> presentation(window, UseDefaultIID());
	InterfacePtr<IPanelControlData> windowPanel(presentation, UseDefaultIID());
	IControlView* const primary = (windowPanel != nil) ? windowPanel->FindWidget(kLayoutWidgetID) : nil;
	IControlView* view = nil;
	if (primary != nil)
	{
		const PMPoint inWindow = primary->GlobalToWindow(PMPoint((PMReal)x, (PMReal)y));
		SysPoint windowPoint;
		windowPoint.x = ::ToInt32(inWindow.X());
		windowPoint.y = ::ToInt32(inWindow.Y());
		IControlView* const under = windowPanel->FindWidget(windowPoint);
		view = (under != nil) ? LayoutViewAt(under) : nil;
	}
	// A PRETEND POINTER (covered) WHERE NO WINDOW OF INDESIGN'S IS FOUND UNDER THE POINT (2026-11-07 late night) - another
	//  application's in front there may hide it from QueryWindowUnderPoint: the front layout view, the one run_extendscript
	//  pointer= turned its point from. Not over a ruler or a scroll bar of a window that was found: that is no layout either way.
	Utils<ILayoutUIUtils> layoutUiUtils;
	InterfacePtr<IControlView> frontHeld((view == nil && primary == nil && covered && layoutUiUtils.Exists()) ? layoutUiUtils->QueryFrontView() : nil);
	if (view == nil)
		view = frontHeld.get();
	if (view == nil)
		return false;		// a ruler, a scroll bar: not the layout

	InterfacePtr<ILayoutControlData> layout(view, IID_ILAYOUTCONTROLDATA);
	IDocument* const doc = (layout != nil) ? layout->GetDocument() : nil;
	IDataBase* const db = (doc != nil) ? ::GetDataBase(doc) : nil;
	if (db == nil)
		return false;
	PMPoint where((PMReal)x, (PMReal)y);
	where = view->GlobalToWindow(where);
	view->WindowToContentTransform(&where);

	// The page under the point; over the pasteboard, the nearest page of the spread the point is beside.
	InterfacePtr<ISpreadList> spreads(doc, UseDefaultIID());
	const int32 spreadCount = (spreads != nil) ? spreads->GetSpreadCount() : 0;
	PMReal bestDistance = -1;
	PMRect bestBox;
	for (int32 s = 0; s < spreadCount; ++s)
	{
		InterfacePtr<ISpread> spread(spreads->QueryNthSpread(s), UseDefaultIID());
		const int32 pageCount = (spread != nil) ? spread->GetNumPages() : 0;
		for (int32 p = 0; p < pageCount; ++p)
		{
			const UID pageUid = spread->GetNthPageUID(p);
			InterfacePtr<IGeometry> pageGeo(db, pageUid, UseDefaultIID());
			if (pageGeo == nil)
				continue;
			PMRect box = pageGeo->GetStrokeBoundingBox();
			::TransformInnerRectToPasteboard(pageGeo, &box);
			const PMReal dx = (where.X() < box.Left()) ? box.Left() - where.X() : (where.X() > box.Right() ? where.X() - box.Right() : PMReal(0));
			const PMReal dy = (where.Y() < box.Top()) ? box.Top() - where.Y() : (where.Y() > box.Bottom() ? where.Y() - box.Bottom() : PMReal(0));
			const PMReal distance = dx * dx + dy * dy;
			if (bestDistance < 0 || distance < bestDistance)
			{
				bestDistance = distance;
				bestBox = box;
				outPage = pageUid;
			}
		}
	}
	if (outPage == kInvalidUID)
		return false;
	outDb = db;
	outX = where.X() - bestBox.Left();
	outY = where.Y() - bestBox.Top();

	// The frontmost item there, as a press with the selection tool's solid rule finds it (LayoutAt) - the innermost.
	InterfacePtr<ILayoutControlViewHelper> helper(view, UseDefaultIID());
	InterfacePtr<IGeometry> hit(helper != nil ? static_cast<IGeometry*>(helper->QueryHitTestPageItemOnVisibleSpreadsNew(where, kSolidHitTestHandlerBoss, IGeometry::kDefaultIID)) : nil);
	if (hit != nil)
		outItem = ::GetUID(hit);
	return true;
}


/* PanelsNamed (2026-11-03, the panel tool's target and with by name) - PanelPlacement's comparison (PanelsMatching), with case
   folded for a typed name, and a book's panel by its book's file name. */
void KESUIUiReader::PanelsNamed(const std::string& name, std::vector<uint32>& outWidgetIDs, std::vector<std::string>& outShown)
{
	outWidgetIDs.clear();
	outShown.clear();
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	if (panelMgr == nil || name.empty())
		return;
	std::vector<WidgetID> ids;
	std::vector<std::string> shown;
	PanelsMatching(panelMgr, PlainPanelName(name, true), true, ids, shown);
	for (size_t i = 0; i < ids.size(); ++i)
		if (std::find(outWidgetIDs.begin(), outWidgetIDs.end(), ids[i].Get()) == outWidgetIDs.end())	// one panel, listed once
		{
			outWidgetIDs.push_back(ids[i].Get());
			outShown.push_back(shown[i]);
		}
	if (outWidgetIDs.empty())
	{
		IControlView* book = KESUIBookPanel::PanelOfBookNamed(name);
		if (book != nil)
		{
			outWidgetIDs.push_back(book->GetWidgetID().Get());
			outShown.push_back(name);
		}
	}
	if (outWidgetIDs.empty())
		PanelsNear(panelMgr, PlainPanelName(name, true), outShown);
}


namespace
{
/* The panorama of a scripting LayoutWindow's first layout view, addref'd, or nil (2026-11-03, layoutWindow.kesViewCenter /
   kesViewOrigin). The window's IPanelControlData finds the view (kLayoutWidgetID - KESLVL's KESLVLScriptProvider.cpp, and
   PointOnLayout here, find it the same way); a split pane holds no panorama of its own and its parent does (KIDMCPUIWindows'
   QueryPanoramaOf, another plug-in's code). */
IPanorama* QueryWindowPanorama(IPMUnknown* layoutWindowScript)
{
	InterfacePtr<IPanelControlData> window(layoutWindowScript, UseDefaultIID());
	IControlView* const view = (window != nil) ? window->FindWidget(kLayoutWidgetID) : nil;
	if (view == nil)
		return nil;
	InterfacePtr<IPanorama> direct(view, UseDefaultIID());
	if (direct != nil)
	{
		direct->AddRef();
		return direct.get();
	}
	InterfacePtr<IWidgetParent> parent(view, UseDefaultIID());
	return (parent != nil) ? static_cast<IPanorama*>(parent->QueryParentFor(IID_IPANORAMA)) : nil;
}
}	// anonymous namespace

/* ViewLocation
   See IKESUiReader::ViewLocation. GetContentLocationAtFrameOrigin, not GetScrollOffset_neg: the header keeps the older one for
   old code only, with its sign error (KIDMCPUIWindows' DescribeView says the same). */
bool KESUIUiReader::ViewLocation(IPMUnknown* layoutWindowScript, bool centre, PMPoint& out)
{
	InterfacePtr<IPanorama> pano(QueryWindowPanorama(layoutWindowScript));
	if (pano == nil)
		return false;
	out = centre ? pano->GetContentLocationAtFrameCenter() : pano->GetContentLocationAtFrameOrigin();
	return true;
}

/* ScrollView
   See IKESUiReader::ScrollView. ONE MOVE FOR BOTH COORDINATES - KESLVL sets X and Y as two properties, so a script that copies
   a view moves it twice. The view is drawn again (invalidate kTrue), as layout_windows goto's PlaceInView asks. */
bool KESUIUiReader::ScrollView(IPMUnknown* layoutWindowScript, bool centre, const PMPoint& to, PMPoint& outEnded)
{
	InterfacePtr<IPanorama> pano(QueryWindowPanorama(layoutWindowScript));
	if (pano == nil)
		return false;
	const PBPMPoint target(to.X(), to.Y());
	if (centre)
		pano->ScrollContentLocationToFrameCenter(target, kTrue);
	else
		pano->ScrollContentLocationToFrameOrigin(target, kTrue);
	outEnded = centre ? pano->GetContentLocationAtFrameCenter() : pano->GetContentLocationAtFrameOrigin();
	return true;
}

/* ItemAt
   See IKESUiReader::ItemAt. The window's first layout view as QueryWindowPanorama finds it; the hit as PointOnLayout asks it
   (the handler chosen by locked - measured with a probe: kSolid... and kSolidLL... both
   answer the innermost item, a group's member, and the front one of two; only LL answers a locked item). */
bool KESUIUiReader::ItemAt(IPMUnknown* layoutWindowScript, const PMPoint& where, bool locked, IDataBase*& outDb, UID& outItem)
{
	outDb = nil;
	outItem = kInvalidUID;
	InterfacePtr<IPanelControlData> window(layoutWindowScript, UseDefaultIID());
	IControlView* const view = (window != nil) ? window->FindWidget(kLayoutWidgetID) : nil;
	InterfacePtr<ILayoutControlViewHelper> helper(view, UseDefaultIID());
	InterfacePtr<ILayoutControlData> layout(view, IID_ILAYOUTCONTROLDATA);
	IDocument* const doc = (layout != nil) ? layout->GetDocument() : nil;
	if (helper == nil || doc == nil)
		return false;
	outDb = ::GetDataBase(doc);
	InterfacePtr<IGeometry> hit(static_cast<IGeometry*>(helper->QueryHitTestPageItemOnVisibleSpreadsNew(PBPMPoint(where.X(), where.Y()),
		locked ? kSolidLLHitTestHandlerBoss : kSolidHitTestHandlerBoss, IGeometry::kDefaultIID)));
	if (hit != nil)
		outItem = ::GetUID(hit);
	return true;
}


namespace
{
/* Whether a UID is a parent (master) spread's page: its spread is a kMasterPagesBoss (IMasterSpread) - the document's pages are
   in IPageList, a parent page is not. */
bool OnParentSpread(IDataBase* db, UID page)
{
	InterfacePtr<IHierarchy> hier(db, page, UseDefaultIID());
	const UID spread = (hier != nil) ? hier->GetSpreadUID() : kInvalidUID;
	InterfacePtr<IMasterSpread> master(db, spread, UseDefaultIID());
	return master != nil;
}
}	// anonymous namespace

/* PagesPanelSelection
   See IKESUiReader::PagesPanelSelection. READ ONLY: the list's ___ methods are read here and none that changes it is called -
   Sort___ sorts the panel's own list (the product's code does, a reader must not). */
bool KESUIUiReader::LinksPanelSelection(IDataBase* db, std::vector<UID>& outLinks)
{
	outLinks.clear();
	// THE PANEL SHOWN FIRST: what a hidden panel "has selected" is nobody's choice (PagesPanelSelection's lesson - the Pages panel's
	//  utility answered the current page there, and its contract did not say so). Then the panel's own answer, the SDK's way
	//  (customdatalinkui's panel menu: Utils<ILinksUIUtils>()->GetLinksSelectedInPanel()), in the order the panel shows them.
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	IControlView* const panel = (panelMgr != nil) ? panelMgr->GetVisiblePanel(kLinksUIPanelWidgetID) : nil;
	Utils<ILinksUIUtils> links;
	if (panel == nil || db == nil || !links.Exists())
		return false;
	const UIDList selected = links->GetLinksSelectedInPanel(kTrue);
	if (selected.Length() > 0 && selected.GetDataBase() != db)
		return false;		// the panel shows another document's links
	for (int32 i = 0; i < selected.Length(); ++i)
		if (db->IsValidUID(selected[i]))
			outLinks.push_back(selected[i]);
	return true;
}

bool KESUIUiReader::SendSelection(std::string& why)
{
	// THE ACTIVE CONTEXT'S SELECTION - the front window's, which is what the panels show. Its queued messages go out now,
	//  as InDesign sends them at idle (ISelectionManager.h files this under "internal selection utilities"; no SDK sample calls
	//  it). nil for the timer: no time limit - measured 2026-11-06, it returns at once with the panel following.
	IActiveContext* const context = GetExecutionContextSession()->GetActiveContext();
	ISelectionManager* const selection = (context != nil) ? context->GetContextSelection() : nil;
	if (selection == nil)
	{
		why = "there is no selection to send - no document window is in front";
		return false;
	}
	selection->BroadcastQueuedMessages(nil);
	return true;
}

bool KESUIUiReader::SelectLinksInPanel(IDataBase* db, const std::vector<UID>& links, std::string& why)
{
	// THE FRONT DOCUMENT'S ONLY: the Links panel shows the front document's links (measured 2026-11-06: another document in
	//  front, and the panel showed that one's), so another document's links cannot be selected in it.
	IActiveContext* const context = GetExecutionContextSession()->GetActiveContext();
	IDocument* const front = (context != nil) ? context->GetContextDocument() : nil;
	if (db == nil || front == nil || ::GetDataBase(front) != db)
	{
		why = "the Links panel shows the front document's links - bring this document to the front first";
		return false;
	}
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	Utils<ILinksUIUtils> linksUtils;
	if (panelMgr == nil || !linksUtils.Exists())
	{
		why = "the Links panel could not be had";
		return false;
	}
	// Shown first, as Window > Links shows it: what a hidden panel holds selected is nobody's to see, and it answered none
	// (2026-11-06). The keyboard is left where it is.
	if (!panelMgr->IsPanelWithWidgetIDShown(kLinksUIPanelWidgetID))
		panelMgr->ShowPanelByWidgetID(kLinksUIPanelWidgetID, kFalse);
	UIDList list(db);		// UIDList(db): appended to a default-made one, a Release build keeps nothing
	for (size_t i = 0; i < links.size(); ++i)
		list.Append(links[i]);
	linksUtils->SelectLinksInPanel(list);
	return true;
}

bool KESUIUiReader::PagesPanelSelection(IDataBase* db, std::vector<UID>& outPages)
{
	outPages.clear();
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	IControlView* const panel = (panelMgr != nil) ? panelMgr->GetVisiblePanel(kPagesPanelWidgetID) : nil;
	if (panel == nil || db == nil)
		return false;
	InterfacePtr<IUIDListControlData> list(static_cast<IPMUnknown*>(panel), IID_IUIDLISTCONTROLDATA);
	if (list == nil || list->GetDataBase___() != db)
		return false;		// the panel shows another document's pages, or none
	std::vector<std::pair<int32, UID> > pages;		// (index in the document, page)
	std::vector<UID> parents;
	InterfacePtr<IPageList> pageList(db, db->GetRootUID(), UseDefaultIID());
	const auto take = [&](UID page)
	{
		for (size_t i = 0; i < pages.size(); ++i)
			if (pages[i].second == page)
				return;
		if (std::find(parents.begin(), parents.end(), page) != parents.end())
			return;
		if (OnParentSpread(db, page))
			parents.push_back(page);
		else
			pages.push_back(std::make_pair(pageList != nil ? pageList->GetPageIndex(page) : 0, page));
	};
	const int32 n = list->Length___();
	for (int32 i = 0; i < n; ++i)
	{
		const UID uid = list->GetUID___(i);
		if (uid == kInvalidUID || !db->IsValidUID(uid))
			continue;		// the [None] row
		InterfacePtr<ISpread> spread(db, uid, UseDefaultIID());
		if (spread != nil)
		{
			for (int32 p = 0; p < spread->GetNumPages(); ++p)
				take(spread->GetNthPageUID(p));
		}
		else
			take(uid);
	}
	std::stable_sort(pages.begin(), pages.end(), [](const std::pair<int32, UID>& a, const std::pair<int32, UID>& b) { return a.first < b.first; });
	for (size_t i = 0; i < pages.size(); ++i)
		outPages.push_back(pages[i].second);
	outPages.insert(outPages.end(), parents.begin(), parents.end());
	return true;
}

/* SelectPagesInPanel (2026-11-10, document.kesSelectedPages set)
   See IKESUiReader::SelectPagesInPanel. The panel's own list is the one place its selection is held;
   no SDK code writes it, so what writing it does was measured first
   (the panel photographed after each):
     - a page of a one-page spread is held as its spread (AddUID___ of page 257 left 252 in the list) - PagesPanelSelection reads
       either back as the page;
     - EVERY ADD AND THE CLEAR REDRAWN (kDoInval___): with only the last add redrawn, the first page added stayed white, and with a
       clear not redrawn, a page taken out stayed blue - while the list and the panel's buttons (its trash can greyed with every
       page selected) had the new selection;
     - told once, on the last add: the panel's buttons followed;
     - a parent page and a document page together: the panel kept the kind added last, as a click does - so refused here.
   Read back as kesSelectedPages reads it. */
bool KESUIUiReader::SelectPagesInPanel(IDataBase* db, const std::vector<UID>& pages, std::string& why)
{
	IActiveContext* const context = GetExecutionContextSession()->GetActiveContext();
	IDocument* const front = (context != nil) ? context->GetContextDocument() : nil;
	if (db == nil || front == nil || ::GetDataBase(front) != db)
	{
		why = "the Pages panel shows the front document's pages - bring this document to the front first";
		return false;
	}
	bool parent = false, own = false;
	for (size_t i = 0; i < pages.size(); ++i)
		(OnParentSpread(db, pages[i]) ? parent : own) = true;
	if (parent && own)
	{
		why = "give the document's pages or parent pages, not both - the Pages panel holds one kind at a time, as clicks there do";
		return false;
	}
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	if (panelMgr == nil)
	{
		why = "the panel manager could not be reached";
		return false;
	}
	// Shown first, as Window > Pages shows it: what a hidden panel holds selected is nobody's to see (SelectLinksInPanel's way).
	if (!panelMgr->IsPanelWithWidgetIDShown(kPagesPanelWidgetID))
	{
		panelMgr->ShowPanelByWidgetID(kPagesPanelWidgetID, kFalse);
		PaletteRefUtils::ForcePaletteSystemToPerformLayout();
	}
	IControlView* const panel = panelMgr->GetVisiblePanel(kPagesPanelWidgetID);
	InterfacePtr<IUIDListControlData> list(static_cast<IPMUnknown*>(panel), IID_IUIDLISTCONTROLDATA);
	if (panel == nil || list == nil || list->GetDataBase___() != db)
	{
		why = "the Pages panel could not be had on screen showing this document (a column folded into icons hides it - panel.kesIconic = false)";
		return false;
	}
	if (pages.empty())
		list->Clear___(IUIDListControlData::kDoInval___, kTrue);
	else
	{
		list->Clear___(IUIDListControlData::kDoInval___, kFalse);
		for (size_t i = 0; i < pages.size(); ++i)
			list->AddUID___(pages[i], IUIDListControlData::kDoInval___, (i + 1 == pages.size()) ? kTrue : kFalse);
	}
	std::vector<UID> now;
	if (!PagesPanelSelection(db, now))
	{
		why = "the Pages panel's selection could not be read back";
		return false;
	}
	std::vector<UID> asked(pages);
	std::sort(asked.begin(), asked.end());
	std::sort(now.begin(), now.end());
	if (asked != now)
	{
		why = "the Pages panel holds " + std::to_string(now.size()) + " page(s) selected after, not the " + std::to_string(asked.size()) + " given";
		return false;
	}
	return true;
}

namespace
{
	/** What ScriptRequestBegins found and changed, for ScriptRequestDone - ActiveScriptState's own members. */
	struct ScriptRequestState
	{
		bool16 showAlertsWas = kTrue;
		bool hadDialogMgr = false;
		bool16 suppressDialogsWas = kFalse;
		SuppressProgressBarDisplay* bars = nil;
	};

	IDialogMgr* QueryDialogMgr()
	{
		ISession* const session = GetExecutionContextSession();
		InterfacePtr<IApplication> app(session != nil ? session->QueryApplication() : nil);
		return (app != nil) ? static_cast<IDialogMgr*>(app->QueryInterface(IDialogMgr::kDefaultIID)) : nil;
	}
}

/* ScriptRequestBegins (2026-11-16)
   See IKESUiReader::ScriptRequestBegins. ActiveScriptState.h line for line, its count of active scripts left out (the
   request's engine is ExtendScript's, which runs nothing here - the Python runner counts its own) and its sign-in left out
   (IAMSPManager's door is INTERNAL USE ONLY). "We don't want to clobber the current ShowAlerts or SupressDialogs setting if
   someone else is trying to supress the UI" - what holds alerts off or dialogs suppressed already is left as it is. */
void* KESUIUiReader::ScriptRequestBegins(bool showAlerts, bool showDialogs)
{
	ScriptRequestState* const state = new ScriptRequestState;
	state->showAlertsWas = CAlert::GetShowAlerts();
	InterfacePtr<IDialogMgr> dialogMgr(QueryDialogMgr());
	if (dialogMgr != nil)
	{
		state->hadDialogMgr = true;
		state->suppressDialogsWas = dialogMgr->GetSuppressDialogs();
	}
	if (state->showAlertsWas)
		CAlert::SetShowAlerts(showAlerts ? kTrue : kFalse);
	if (dialogMgr != nil && !state->suppressDialogsWas)
		dialogMgr->SetSuppressDialogs(showDialogs ? kFalse : kTrue);
	if (!showDialogs)
		state->bars = new SuppressProgressBarDisplay();
	return state;
}

/* ScriptRequestDone - ActiveScriptState's end: the dialogs' and the alerts' settings put back as they were found, then the
   progress bars' suppression let go. */
void KESUIUiReader::ScriptRequestDone(void* begun)
{
	ScriptRequestState* const state = static_cast<ScriptRequestState*>(begun);
	if (state == nil)
		return;
	InterfacePtr<IDialogMgr> dialogMgr(state->hadDialogMgr ? QueryDialogMgr() : nil);
	if (dialogMgr != nil)
		dialogMgr->SetSuppressDialogs(state->suppressDialogsWas);
	CAlert::SetShowAlerts(state->showAlertsWas);
	delete state->bars;
	delete state;
}

/* TransformReferencePosition
   See IKESUiReader::TransformReferencePosition. The front view when it is of this document - the one a person sees the panel
   for - else the document's first layout view. */
bool KESUIUiReader::TransformReferencePosition(IDataBase* db, int32& outPosition)
{
	outPosition = IReferencePointData::kTopLeftReferencePoint;
	Utils<ILayoutViewUtils> views;
	Utils<IRefPointUIUtils> refPoints;
	if (db == nil || !views.Exists() || !refPoints.Exists())
		return false;
	IControlView* chosen = nil;
	ISession* const session = GetExecutionContextSession();
	IActiveContext* const active = (session != nil) ? session->GetActiveContext() : nil;
	IControlView* const front = (active != nil) ? active->GetContextView() : nil;
	InterfacePtr<ILayoutControlData> frontLayout(front, IID_ILAYOUTCONTROLDATA);
	if (frontLayout != nil && frontLayout->GetDocument() != nil && ::GetDataBase(frontLayout->GetDocument()) == db)
		chosen = front;
	if (chosen == nil)
	{
		K2Vector<IControlView*> all;
		views->GetAllLayoutViews(all, nil, db);
		if (!all.empty())
			chosen = all[0];
	}
	InterfacePtr<ILayoutControlData> layout(chosen, IID_ILAYOUTCONTROLDATA);
	if (layout == nil)
		return false;
	outPosition = static_cast<int32>(refPoints->GetReferencePointPosition(layout));
	return true;
}

/* The Keyboard Shortcuts dialog's work (2026-11-03) - KESUIShortcuts.cpp; the contracts are IKESUiReader.h's. */
bool KESUIUiReader::ActionShortcuts(int32 actionID, std::vector<std::string>& outContexts, std::vector<std::string>& outKeys)
{
	return KESUIShortcuts::ActionShortcuts(actionID, outContexts, outKeys);
}

bool KESUIUiReader::ChangeShortcut(int32 actionID, bool add, const std::string& keys, const std::string& context,
									  std::string& outSpelled, bool& outSaved, std::string& why)
{
	return KESUIShortcuts::ChangeShortcut(actionID, add, keys, context, outSpelled, outSaved, why);
}

bool KESUIUiReader::ActionForShortcut(const std::string& keys, const std::string& context, int32& outActionID,
										 std::string& outSpelled, std::string& why)
{
	return KESUIShortcuts::ActionForShortcut(keys, context, outActionID, outSpelled, why);
}

void KESUIUiReader::ShortcutContexts(std::vector<std::string>& outNames, std::vector<std::string>& outShown)
{
	KESUIShortcuts::Contexts(outNames, outShown);
}

void KESUIUiReader::AllShortcuts(std::vector<int32>& outActions, std::vector<std::string>& outAreas, std::vector<std::string>& outNames,
									std::vector<std::string>& outContexts, std::vector<std::string>& outKeys)
{
	KESUIShortcuts::All(outActions, outAreas, outNames, outContexts, outKeys);
}

bool KESUIUiReader::ShortcutSets(std::vector<std::string>& outNames, std::vector<int32>& outFlags, std::string& why)
{
	return KESUIShortcuts::Sets(outNames, outFlags, why);
}

bool KESUIUiReader::NewShortcutSet(const std::string& name, const std::string& basedOn, std::string& why)
{
	return KESUIShortcuts::NewSet(name, basedOn, why);
}

bool KESUIUiReader::DeleteShortcutSet(const std::string& name, std::string& why)
{
	return KESUIShortcuts::DeleteSet(name, why);
}

/* SplitView
   See IKESUiReader::SplitView. The scripting LayoutWindow is the presentation (kesViewCenter's QueryWindowPanorama reads its
   IPanelControlData the same way); a window with no layout view - a story editor - is not one. ILayoutViewUtils takes the
   presentation, so any window is split, not only the one in front (the menu's Split Window acts on the front one). */
bool KESUIUiReader::SplitView(IPMUnknown* layoutWindowScript, int32 set, bool& outSplit)
{
	outSplit = false;
	InterfacePtr<IDocumentPresentation> presentation(layoutWindowScript, UseDefaultIID());
	InterfacePtr<IPanelControlData> window(layoutWindowScript, UseDefaultIID());
	Utils<ILayoutViewUtils> views;
	if (presentation == nil || window == nil || window->FindWidget(kLayoutWidgetID) == nil || !views)
		return false;
	bool split = views->IsSplitLayoutViewShown(presentation) != kFalse;
	if (set >= 0 && (set != 0) != split)
	{
		views->ToggleSplitLayoutView(presentation);
		split = views->IsSplitLayoutViewShown(presentation) != kFalse;
	}
	outSplit = split;
	return true;
}

/* QueryLayoutWindowInOrder
   See IKESUiReader::QueryLayoutWindowInOrder. IPresentationList's own order - the header calls it unordered; measured, it is the
   order opened and does not move as windows come to the front (a probe, 2026-11-03). A
   presentation holding no layout view (a story editor) is not counted. */
IPMUnknown* KESUIUiReader::QueryLayoutWindowInOrder(IDataBase* db, int32 n, int32& outCount)
{
	outCount = 0;
	if (db == nil)
		return nil;
	InterfacePtr<IPresentationList> presentations(db, db->GetRootUID(), UseDefaultIID());
	if (presentations == nil)
		return nil;
	IPMUnknown* found = nil;
	for (int32 i = 0; i < presentations->Length(); ++i)
	{
		IDocumentPresentation* const presentation = presentations->At(i);
		InterfacePtr<IPanelControlData> window(presentation, UseDefaultIID());
		if (window == nil || window->FindWidget(kLayoutWidgetID) == nil)
			continue;
		if (outCount == n && found == nil)
		{
			InterfacePtr<IScript> script(presentation, UseDefaultIID());
			if (script != nil)
			{
				script->AddRef();
				found = script.get();
			}
		}
		++outCount;
	}
	return found;
}

// The front selection's path selection suite (the Direct Selection tool's points), or nil with why.
static IPathSelectionSuite* QueryFrontPathSelection(IDataBase** outFrontDb, std::string& why)
{
	IActiveContext* const context = GetExecutionContextSession()->GetActiveContext();
	ISelectionManager* const selection = (context != nil) ? context->GetContextSelection() : nil;
	IDocument* const front = (context != nil) ? context->GetContextDocument() : nil;
	if (outFrontDb != nil)
		*outFrontDb = (front != nil) ? ::GetDataBase(front) : nil;
	if (selection == nil || front == nil)
	{
		why = "there is no layout selection - no document window is in front";
		return nil;
	}
	// THE SUITE LIVES ON THE SELECTION MANAGER (IPathSelectionSuite.h) - the abstract layout selection's, which forwards to the
	//  concrete layout selection. A text, table or story editor selection in front has no layout points.
	IPathSelectionSuite* const suite = static_cast<IPathSelectionSuite*>(selection->QueryInterface(IID_IPATHSELECTION_SUITE));
	if (suite == nil)
		why = "the selection in front is not a layout's - select with the Direct Selection tool in a layout window";
	return suite;
}

bool KESUIUiReader::PathPointSelection(IDataBase*& outDb, std::vector<UID>& outItems, std::vector<int32>& outPaths,
										  std::vector<int32>& outPoints, std::string& why)
{
	outDb = nil;
	outItems.clear();
	outPaths.clear();
	outPoints.clear();
	IDataBase* frontDb = nil;
	InterfacePtr<IPathSelectionSuite> suite(QueryFrontPathSelection(&frontDb, why));
	if (suite == nil)
		return false;
	outDb = frontDb;
	if (!suite->IsPathSelectionActive() || suite->IsPathSelectionEmpty())
		return true;		// the selection is not point by point (the Selection tool's) - no point selected
	const PathSelectionList selected = suite->GetPathSelection();
	IDataBase* const db = (selected.GetDataBase() != nil) ? selected.GetDataBase() : frontDb;
	outDb = db;
	const UIDList items = selected.GetItemList();
	for (int32 i = 0; i < items.Length(); ++i)
	{
		PointSelectorList points;
		selected.GetComponentList(items.GetRef(i), points);
		for (size_t p = 0; p < points.size(); ++p)
		{
			if (points[p].Selector() != kAnchorPt)
				continue;		// a segment (or a direction handle) selected - no point of its own
			outItems.push_back(items[i]);
			outPaths.push_back(points[p].PathIndex());
			outPoints.push_back(points[p].PointIndex());
		}
	}
	return true;
}

bool KESUIUiReader::SelectPathPoints(IDataBase* db, const std::vector<UID>& items, const std::vector<int32>& paths,
										const std::vector<int32>& points, int32 mode, std::string& why)
{
	IDataBase* frontDb = nil;
	InterfacePtr<IPathSelectionSuite> suite(QueryFrontPathSelection(&frontDb, why));
	if (suite == nil)
		return false;
	if (db == nil || db != frontDb)
	{
		why = "points are selected in the front document's layout - bring this document to the front first";
		return false;
	}
	PathSelectionList list(db);
	for (size_t i = 0; i < items.size() && i < paths.size() && i < points.size(); ++i)
		list.Add(UIDRef(db, items[i]), PointSelector(paths[i], points[i], kAnchorPt));
	ErrorCode result = kSuccess;
	if (mode == 2)
	{
		if (!suite->IsPathSelectionActive())
			return true;		// none are selected point by point - nothing to take away
		result = suite->DeselectPathPoints(list, kTrue);
	}
	else if (mode == 0 && list.IsEmpty())
		result = suite->IsPathSelectionActive() ? suite->DeselectAllPaths(kTrue) : kSuccess;
	else
	{
		// POINT BY POINT FIRST: the Selection tool's selection is not a path selection, and points are selected in one.
		if (!suite->IsPathSelectionActive())
			suite->ActivatePathSelection(kTrue);
		result = (mode == 0) ? suite->ReplacePathSelection(list, kTrue) : suite->SelectPathPoints(list, kTrue);
	}
	if (result != kSuccess)
	{
		why = "InDesign did not select the points (error " + std::to_string(result) + ")";
		return false;
	}
	return true;
}

int32 KESUIUiReader::HoldLayoutViews(bool hold)
{
	return hold ? KESUIFrozenViews::Freeze() : KESUIFrozenViews::Thaw();
}

/* PanelWidgetOfScript (2026-12-08) - see IKESUiReader::PanelWidgetOfScript. The id is the panel manager's for that view (a
   book's panel is one of several of one kind: its view's own widget id would not tell them apart).
*/
uint32 KESUIUiReader::PanelWidgetOfScript(IPMUnknown* panelScript)
{
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	IControlView* const panel = PanelOfScript(panelScript, panelMgr);
	if (panel == nil)
	{
		// A PANEL NOT SHOWN (2026-12-09): the panel manager need not hand out a view of it (GetPanelFromWidgetID - "not safe to
		//  hand out pointers to panels that are not shown", IPanelMgr.h:118). A write needs its widget id alone (the window query
		//  finds its view by its UID in the panel database), so the id is taken from the panel list by its name.
		if (panelMgr == nil || ::GetDataBase(panelMgr) == nil)
			return 0;
		InterfacePtr<IStringData> name(panelScript, IID_ISTRINGDATA);
		if (name != nil && !name->Get().IsEmpty())
		{
			std::vector<WidgetID> ids;
			std::vector<std::string> shown;
			PanelsMatching(panelMgr, PlainPanelName(name->Get().GetUTF8String(), false), false, ids, shown);
			if (!ids.empty())
				return ids.front().Get();
		}
		return 0;
	}
	const UID wanted = ::GetUID(panel);
	const uint32 count = panelMgr->GetPanelCount();
	for (uint32 i = 0; i < count; ++i)
	{
		UID uid;
		WidgetID widgetID;
		if (panelMgr->GetNthPanelInfo(i, uid, nil, &widgetID) && uid == wanted && wanted != kInvalidUID)
			return widgetID.Get();
	}
	return panel->GetWidgetID().Get();
}

/* InDesign's own window (2026-12-11) - KESUIMainWindow.cpp does the work. */
bool KESUIUiReader::AppWindow(int32& left, int32& top, int32& right, int32& bottom, int32& state, std::string& why)
{
	return KESUIMainWindow::Read(left, top, right, bottom, state, why);
}

bool KESUIUiReader::SetAppWindowBounds(int32 left, int32 top, int32 right, int32 bottom, std::string& why)
{
	return KESUIMainWindow::SetBounds(left, top, right, bottom, why);
}

bool KESUIUiReader::SetAppWindowState(int32 state, std::string& why)
{
	return KESUIMainWindow::SetState(state, why);
}

void KESUIUiReader::RecentActions(std::vector<KESRecentAction>& out)
{
	KESUIRepeat::Recent(out);
}

bool KESUIUiReader::RepeatRecentAction(int32 number, std::string& why)
{
	return KESUIRepeat::RepeatNumber(number, why);
}

bool KESUIUiReader::WatchActions(bool on, std::string& why)
{
	return KESUIRepeat::Turn(on, why);
}

/* A warning the model half has for the person (KESImportProblems, KESXsltExport) - asked for once InDesign is at the top of its event
   loop. */
void KESUIUiReader::Warn(const std::string& text)
{
	PMString said;
	said.SetUTF8String(text);
	said.SetTranslatable(kFalse);
	CAlert::WarningAlert(said);
}

/* DocumentHasWindow
   See IKESUiReader::DocumentHasWindow - any presentation at all, the SDK's accept_all.
*/
bool KESUIUiReader::DocumentHasWindow(IDataBase* db)
{
	if (db == nil)
		return false;
	// GUARDED, as CollectLayoutWindows guards it - Utils<>'s arrow is not checked.
	Utils<IDocumentUIUtils> docUI;
	if (!docUI.Exists())
		return false;
	FindPresentation_PreferCriteria noPreference;
	return docUI->FindPresentationForDocument(db, &FindPresCriteria::accept_all, noPreference) != nil;
}

/* PanelBox / SetPanelBox / ClosePanel (2026-12-08, panel.kesScreenBounds and panel.kesClosed written)
   See IKESUiReader. The box is the panel's own view, placed on the screen as KESUIUiReader's ScreenRectOf places a
   widget (the size from its frame, the place from ViewToGlobal of a rectangle at its own origin).
*/
bool KESUIUiReader::PanelBox(uint32 widgetIDRaw, int32& left, int32& top, int32& right, int32& bottom, std::string& why)
{
	left = top = right = bottom = 0;
	why.clear();
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	const WidgetID widgetID(widgetIDRaw);
	InterfacePtr<IControlView> view(panelMgr != nil ? QueryPanelView(panelMgr, widgetID) : nil);
	if (view == nil)
	{
		why = "it names no panel InDesign has";
		return false;
	}
	if (!panelMgr->GetPaletteRefContainingPanel(view).IsValid() || !panelMgr->IsPanelWithWidgetIDShown(widgetID))
	{
		why = "the panel is not on screen (closed, hidden, a tab behind another, or its column folded into icons) - it has no box "
			  "until it is shown (panel.visible = true)";
		return false;
	}
	const PMRect frame = view->GetFrame();
	const PMRect global = view->ViewToGlobal(PMRect(0, 0, frame.Width(), frame.Height()));
	left = ::ToInt32(::Round(global.Left()));
	top = ::ToInt32(::Round(global.Top()));
	right = ::ToInt32(::Round(global.Right()));
	bottom = ::ToInt32(::Round(global.Bottom()));
	return true;
}

bool KESUIUiReader::SetPanelBox(uint32 widgetIDRaw, int32 left, int32 top, int32 right, int32 bottom, std::string& why)
{
	int32 l0 = 0, t0 = 0, r0 = 0, b0 = 0;
	if (!PanelBox(widgetIDRaw, l0, t0, r0, b0, why))
		return false;
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	const WidgetID widgetID(widgetIDRaw);
	const bool moves = (left != l0 || top != t0);
	if (moves && !FloatingDockOf(ContainerOf(panelMgr, widgetID)).IsValid())
	{
		std::ostringstream o;
		o << "the panel is docked, and only a floating panel has a place of its own: give the box its present top-left (top " << t0
		  << ", left " << l0 << ") to size it where it is - nothing was changed";
		why = o.str();
		return false;
	}
	if (right - left != r0 - l0 || bottom - top != b0 - t0)
	{
		Resized done;		// nobody's here - the box read after is the answer
		ResizePanel(app, panelMgr, widgetID, right - left, bottom - top, done);
	}
	if (moves)
	{
		// The window by as much as the panel stands from where it was asked - both asked afresh: a floating panel that grew
		//  past the foot of the screen was moved up by ResizePanel, and the layout may have rebuilt the palette tree.
		int32 l1 = 0, t1 = 0, r1 = 0, b1 = 0;
		const PaletteRef dock = FloatingDockOf(ContainerOf(panelMgr, widgetID));
		if (!dock.IsValid() || !PanelBox(widgetIDRaw, l1, t1, r1, b1, why))
		{
			why = "the panel was sized, and could not be found again to be moved";
			return false;
		}
		if (left != l1 || top != t1)
		{
			const SysRect window = PaletteRefUtils::GetPaletteBounds(dock);
			PaletteRefUtils::SetPalettePosition(dock, SysRectLeft(window) + (left - l1), SysRectTop(window) + (top - t1));
			PaletteRefUtils::ForcePaletteSystemToPerformLayout();
		}
	}
	return true;
}

bool KESUIUiReader::ClosePanel(uint32 widgetIDRaw, bool closed, std::string& why)
{
	why.clear();
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	const WidgetID widgetID(widgetIDRaw);
	InterfacePtr<IControlView> view(panelMgr != nil ? QueryPanelView(panelMgr, widgetID) : nil);
	if (view == nil)
	{
		why = "it names no panel InDesign has";
		return false;
	}
	const PaletteRef container = panelMgr->GetPaletteRefContainingPanel(view);
	view.reset();		// not held across the change (QueryPanelView says why)
	// A PANEL WITH NO PALETTE (2026-12-09 re-check - a guard: every one of the 71 panels had one when measured, the never-shown
	//  ones too): there is nothing to mark, and PaletteRefUtils is not given an invalid ref - opening it is showing it; closing
	//  it is refused, said so.
	if (!container.IsValid())
	{
		if (closed)
		{
			why = "the panel has no place on screen to close - it is not on screen already";
			return false;
		}
		panelMgr->ShowPanelByWidgetID(widgetID, kFalse);
		PaletteRefUtils::ForcePaletteSystemToPerformLayout();
		const PaletteRef shown = ContainerOf(panelMgr, widgetID);
		if (!shown.IsValid() || PaletteRefUtils::GetIsClosed(shown) != kFalse)
		{
			why = "InDesign did not open the panel";
			return false;
		}
		return true;
	}
	const bool was = PaletteRefUtils::GetIsClosed(container) != kFalse;
	// OPENING ASKS FOR THE PANEL ON SCREEN (2026-12-09): one that is not closed and not shown - an HTML extension panel before
	//  its first showing, a tab behind another - is shown, not left as it was with a success.
	if (was == closed && (closed || panelMgr->IsPanelWithWidgetIDShown(widgetID)))
		return true;
	if (closed)
	{
		if (!PaletteRefUtils::CanClose(container))
		{
			why = "InDesign does not let this panel be closed (PaletteRefUtils::CanClose)";
			return false;
		}
		PaletteRefUtils::ChangeIsClosed(container, kTrue);
	}
	else
	{
		if (was)
			PaletteRefUtils::ChangeIsClosed(container, kFalse);
		panelMgr->ShowPanelByWidgetID(widgetID, kFalse);		// without the keyboard: a person may be typing elsewhere
	}
	PaletteRefUtils::ForcePaletteSystemToPerformLayout();

	// Asked afresh: the layout may have rebuilt the palette tree under the old ref.
	const PaletteRef after = ContainerOf(panelMgr, widgetID);
	const bool now = after.IsValid() && PaletteRefUtils::GetIsClosed(after) != kFalse;
	if (now != closed)
	{
		why = std::string("InDesign did not ") + (closed ? "close" : "open") + " the panel";
		return false;
	}
	return true;
}

namespace
{
/** The application's action manager, or nil. */
IActionManager* QueryActionManager()
{
	InterfacePtr<const IApplication> app(GetExecutionContextSession()->QueryApplication());
	if (app == nil)
		return nil;
	return app->QueryActionManager();
}
}

/* UiByPlugIn
	(2026-11-25, app.kesPlugInDetails) Every action and panel by the plug-in that owns it. THE COMPONENT IS MADE, NOT RUN: the action
	manager makes the same object whenever a menu item or key is used; here it is asked for its class alone - no state is read,
	nothing performed (measured 2026-11-25 with a probe: 2,985 actions, every one with a component, 7 ms). The seven mined ids
	are skipped as everywhere in this file. A panel's view is the one the panel manager holds (GetPanelFromWidgetID). */
bool KESUIUiReader::UiByPlugIn(std::vector<std::pair<uint32, std::string>>& menus, std::vector<std::pair<uint32, std::string>>& panels)
{
	menus.clear();
	panels.clear();
	InterfacePtr<IActionManager> mgr(QueryActionManager());
	IObjectModel* const model = ::GetObjectModelInstance();
	if (mgr == nil || model == nil)
		return false;
	auto OwnerOf = [model](const IPMUnknown* object) -> uint32 {
		if (object == nil)
			return kInvalidPlugin.Get();
		InterfacePtr<IClassInfo> info(model->QueryClassInfo(::GetClass(object)));
		return info != nil ? info->GetOwnerComponent().Get() : kInvalidPlugin.Get();
	};

	const int32 total = mgr->GetNumActions();
	for (int32 i = 0; i < total; ++i)
	{
		const ActionID id = mgr->GetNthAction(i);
		if (IsMinedAction(id.Get()))
			continue;
		InterfacePtr<IActionComponent> component(mgr->QueryActionComponent(id));
		const uint32 owner = OwnerOf(component);
		if (owner == kInvalidPlugin.Get())
			continue;
		std::string area = DisplayName(mgr->GetActionArea(id));
		menus.push_back(std::make_pair(owner, (area.empty() ? std::string() : area + " > ") + WithoutTrailingAccelerator(ShownName(mgr->GetActionName(id)))));
	}

	InterfacePtr<IApplication> app(GetExecutionContextSession() != nil ? GetExecutionContextSession()->QueryApplication() : nil);
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	if (panelMgr != nil)
	{
		const uint32 count = panelMgr->GetPanelCount();
		for (uint32 i = 0; i < count; ++i)
		{
			UID uid;
			ActionID action;
			WidgetID widget;
			PMString name;
			if (!panelMgr->GetNthPanelInfo(i, uid, &action, &widget, &name))
				continue;
			const uint32 owner = OwnerOf(panelMgr->GetPanelFromWidgetID(widget));
			if (owner == kInvalidPlugin.Get())
				continue;
			// The name on the Window menu: GetNthPanelInfo's own came back as a third party's untranslated key
			// ("KohakuNekotarou:0x1EA500kOtherPanelTitleKey" - seen 2026-11-25), the menu's is the words a person reads.
			// NAMED AS ITS ACTION IS (the Window menu item that shows it): the panel manager's names came back, for a third party's
			//  panel, as "<company>:<string key>" untranslated (KohakuNekotarou:0x1EA500kOtherPanelTitleKey - GetNthPanelInfo's and
			//  GetPanelMenuName's alike, and translating the key alone did not help - measured 2026-11-25), while the action manager's
			//  names of the same plug-in's actions read as words. The panel manager's name only when the panel has no action.
			std::string shown = mgr->IsValidAction(action) ? DisplayName(mgr->GetActionName(action)) : std::string();
			if (shown.empty())
				shown = DisplayName(panelMgr->GetPanelMenuName(action));
			if (shown.empty())
				shown = DisplayName(name);
			panels.push_back(std::make_pair(owner, WithoutTrailingAccelerator(shown)));
		}
	}
	return true;
}

/* ShortcutWindowsKeys, HeardActions, MinedAction (2026-12-22, the KES split) - KESUIShortcuts' and KESUIRepeat's, handed to the
   MCP side's UI half. */
void KESUIUiReader::ShortcutWindowsKeys(int32 actionID, std::vector<std::pair<uint32, uint32> >& outKeys, std::vector<std::string>& outSpelled)
{
	KESUIShortcuts::WindowsKeys(actionID, outKeys, outSpelled);
}

void KESUIUiReader::HeardActions(std::string& out)
{
	KESUIRepeat::Heard(out);
}

bool KESUIUiReader::MinedAction(int32 actionID, bool forState)
{
	if (!forState)
		return KESUIRepeatRules::IsMinedAction(actionID);
	InterfacePtr<IActionManager> mgr(QueryActionManager());
	return KESUIRepeat::IsMinedForState(mgr, actionID);
}

bool KESUIUiReader::PanelSelection(IDataBase* db, int32 panel, std::vector<UID>& outRows, std::string& why)
{
	return KESUIPanelSelection::Read(db, panel, outRows, why);
}

bool KESUIUiReader::SelectInPanel(IDataBase* db, int32 panel, const std::vector<UID>& rows, std::string& why)
{
	return KESUIPanelSelection::Select(db, panel, rows, why);
}

// End, KESUIUiReader.cpp.
