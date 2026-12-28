//========================================================================================
//
//  IKESUiReader - InDesign's own user interface, asked and set for the kes names of the scripting side: the front layout
//  view, panels by name, their place, box and close box, the Book, Pages and Links panels, the keyboard shortcuts, the person's recent actions, InDesign's
//  own window, a document's windows. Reading the user interface for the MCP tools - panels listed, widget trees, dialogs - is
//  IKIDMCPUiInspect's (KMCPID).
//
//  ***** WHY IT IS THE UI HALF'S. ***** (2026-10-24) Each of these calls InDesign's user interface - the panel
//  manager, the dialog manager, widgets, the keyboard, the layout view. The guide's model content is code "that do[es]
//  not directly make calls to UI components" (vol1-06), and a model plug-in that reuses UI implementations meets
//  "crashes or corrupt documents" - as this plug-in did on 2026-08-29 with menu actions (IKIDMCPActionQuery.h). The
//  readings lived in the model half from 2026-08-26 on the reasoning that IPanelMgr and IControlView are pure virtual
//  and need only a Query: true of linking, and not the question. The recheck
//  that moved them.
//
//  The UI half adds the implementation to kSessionBoss through the AddIn directive of its own resource (vol1-07, Object-Model
//   Rules), and the model half queries for it and accepts nil.
//  nil IS AN ANSWER: the UI plug-in is absent, or this is not the main thread - where there is no user interface.
//  MAIN THREAD ONLY.
//  APPEND ONLY: a method put in the middle moves every later one's slot, and a half built before it calls the wrong
//   one. Both halves are rebuilt together.
//
//========================================================================================

#pragma once
#ifndef __IKESUiReader__
#define __IKESUiReader__

#include "IDFile.h"			// FrontBookFile / BookSelection - a book named by its file
#include "IPMUnknown.h"
#include "KESDoorID.h"		// IID_IKESUIREADER
#include "PMPoint.h"		// ViewLocation / ScrollView - a pasteboard point
#include "PMRect.h"
#include "UIDRef.h"			// UID

#include <string>
#include <utility>
#include <vector>

class IDataBase;

/** One of the person's recent actions as a script reads it (app.kesRecentActions - 2026-12-13). */
struct KESRecentAction
{
	std::string	fName;				///< as the menu says it (no & or trailing ...), or the style's name with its group, UTF-8
	std::string	fKind;				///< "action", "paragraphStyle", "characterStyle", "objectStyle", "tableStyle", "cellStyle", "condition"
	bool		fEnabled = false;	///< whether RepeatRecentAction would do it now
	std::string	fShortcut;			///< the action's own shortcut as the menu shows it; "" for none, and for a style
	int32		fNumber = 0;		///< the row's, from 1 - kept while it is in the list
};

/** InDesign's user interface for the scripting side. Queried from kSessionBoss; nil when the UI plug-in is absent or off the
	main thread. */
class IKESUiReader : public IPMUnknown
{
public:
	enum { kDefaultIID = IID_IKESUIREADER };

	/** THE FRONT LAYOUT VIEW, for the mark tool's picture (KIDMCPMarkWhere::Resolve): the document it shows and the
		spread on it. ILayoutUIUtils::QueryFrontView - the layout window a person is looking at, which is not always the
		active context's (a story editor in front is neither).
		@param db OUT the shown document's database; nil when the view shows no document.
		@param spread OUT the spread the view shows.
		@param docName OUT the shown document's name, for the caller's "a different document".
		@param why OUT when false: no layout window in front, or a front view that shows no spread - in the mark
		       tool's words, the one caller.
		@return true when a layout view is in front. */
	virtual bool FrontLayoutView(IDataBase*& db, UID& spread, std::string& docName, std::string& why) = 0;


	/** Draws the front layout view NOW (IControlView::ForceRedraw(nil, kTrue)) - a change only invalidates, and no
		paint runs inside a call, so a picture taken next would show the screen as it was.
		@return false when no layout view is in front. */
	virtual bool RedrawFrontView() = 0;


	// SLOTS FROM HERE ON WERE APPENDED AFTER THE FIRST BUILD (2026-10-25) - the model half calls by vtable position, so a
	//  new one goes at the end and both halves are built again.

	/** (2026-11-02, app.kesFrontBook) The file of the book whose tab is IN FRONT in the Book panel: what a
		person sees. IBookManager's active book is another thing - a tab switched does not change it, only a chapter touched does
		- and the DOM's activeBook answers that one. Another plug-in's code,
		the same walk. APPENDED LAST, the vtable rule.
		@return false when no book panel is in front: folded into icons, closed, no book open. */
	virtual bool FrontBookFile(IDFile& outFile) = 0;

	/** (2026-11-02, book.kesSelectedBookContents) The chapters selected in the Book panel that shows this book, in front or not:
		their BookContent UIDs (the book's database) and the panel's row count - another plug-in's GetPanelBookSelection, the product's own
		read (IBookUIUtils::GetSelectedBookContents, AcquireCurrentBook). APPENDED LAST.
		@return false when no book panel shows the book. */
	virtual bool BookSelection(const IDFile& bookFile, std::vector<UID>& outContents, int32& outTotal) = 0;

	/** (2026-11-02, panel.kesPlacement / kesIconic / kesClosed) Where the panel a scripting Panel stands for is: the panels
		listing's place column (KESUIPanels::PalettePlace - dock or float@, column, group, tab), whether its column is
		folded into icons, whether its close box marked it closed (PaletteRefUtils::GetIsClosed) - which the DOM's visible cannot
		tell from a panel folded into icons or hidden with Tab. The panel is found by the name the Panel carries (kPanelScriptBoss's
		IStringData, IPanelMgr::GetPanelFromPanelName). APPENDED LAST.
		@param panelScript IN the scripting Panel, handed over unread: the boss is the UI's.
		@return false when it names no panel. */
	virtual bool PanelPlacement(IPMUnknown* panelScript, std::string& outPlace, bool& outIcons, bool& outClosed) = 0;

	/** (2026-11-03, app.kesPointer) A screen point read on InDesign's layout: the document's database, the page under the
		point - or, over the pasteboard, the page of that spread nearest to it - the point in points from that page's top-left
		(outside its box when the point is), and the frontmost page item there, the innermost (kInvalidUID for none) - WhatIsAt's
		LayoutAt, answered as values. Composes nothing. APPENDED LAST.
		@return false when the point is over no layout view of InDesign's - another application's window in front there, a
		panel, a dialog, a ruler. */
	virtual bool PointOnLayout(int32 x, int32 y, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem) = 0;

	/** (2026-11-03, the panel tool's target and with by name) The panels a name a caller typed
		names: compared as a person reads it - a menu's "(&T)" and "&" and a trailing "..." left out, ASCII letters in either case -
		with each panel's key, its translated name and that name's last part (the name the panels listing shows), as PanelPlacement
		finds one; a book's panel by its book's file name; and with the caption on its tab when none of those is it. Each match's widgetID
		and the name the listing shows. With no match outWidgetIDs is empty and outShown holds the names that may have been meant (at
		most five). APPENDED LAST. */
	virtual void PanelsNamed(const std::string& name, std::vector<uint32>& outWidgetIDs, std::vector<std::string>& outShown) = 0;

	/** (2026-11-03, layoutWindow.kesViewCenter / kesViewOrigin - KohakuExtendScriptLayoutViewLocation) Where a layout
		window's view is looking, in pasteboard points: the point at its centre (IPanorama::GetContentLocationAtFrameCenter) or at
		its top-left (GetContentLocationAtFrameOrigin). The window's first layout view (kLayoutWidgetID - a split window's other
		view is not this one); its panorama, or its parent's for a split pane (KIDMCPUIWindows' QueryPanoramaOf). APPENDED LAST.
		@param layoutWindowScript IN the scripting LayoutWindow, handed over unread: the boss is the UI's.
		@return false when it holds no layout view. */
	virtual bool ViewLocation(IPMUnknown* layoutWindowScript, bool centre, PMPoint& out) = 0;

	/** (2026-11-03, the same properties, written) Scrolls that view so `to` is at its centre (ScrollContentLocationToFrameCenter)
		or its top-left (ScrollContentLocationToFrameOrigin), in one move, and reads where it ended up: neither call answers, and a
		view does not scroll past the pasteboard's edge (measured for layout_windows goto, 2026-09-01). Moves no model data.
		APPENDED LAST. @return false when it holds no layout view. */
	virtual bool ScrollView(IPMUnknown* layoutWindowScript, bool centre, const PMPoint& to, PMPoint& outEnded) = 0;

	/** (2026-11-03, layoutWindow.kesItemAt - KohakuExtendScriptQueryHitTestPageItemOnVisibleSpreads) The page item at
		a pasteboard point of this window's first layout view, as the selection tool's solid rule finds it - the frontmost, the
		innermost (ILayoutControlViewHelper::QueryHitTestPageItemOnVisibleSpreadsNew): kSolidHitTestHandlerBoss, PointOnLayout's;
		with locked, kSolidLLHitTestHandlerBoss, which takes a locked item too (measured: a locked rectangle answered by LL only).
		Spreads the view shows only. APPENDED LAST.
		@return false when the window holds no layout view; true with outItem kInvalidUID when nothing is there. */
	virtual bool ItemAt(IPMUnknown* layoutWindowScript, const PMPoint& where, bool locked, IDataBase*& outDb, UID& outItem) = 0;

	// ---- THE KEYBOARD SHORTCUTS DIALOG'S WORK (2026-11-03, KESShortcut and the dialog read with KIDMCP: the DOM has
	//  applyShortcutSet and nothing else). IShortcutManager is the actions plug-in's and IKBSCSetsManager the shortcut editor
	//  dialog's - both the user interface's. The keys are spelled as the dialog spells them, IShortcutUtils
	//  translated (Shift+Ctrl+Alt+F11 - untranslated a function key reads #Keyboard_F11, measured); a context is named as the
	//  shortcut manager names it (DefaultContext), and taken by that name or by the dialog's (translated) one.
	//  Measured first with a probe.
	//  APPENDED LAST, all of them.

	/** (menuAction.kesShortcuts - the dialog's Current Shortcuts) An action's shortcuts in the set in use: each one's context and
		keys (IShortcutManager::GetNthShortcutForAction). @return false when there is no shortcut manager. */
	virtual bool ActionShortcuts(int32 actionID, std::vector<std::string>& outContexts, std::vector<std::string>& outKeys) = 0;

	/** (menuAction.kesAddShortcut / kesRemoveShortcut - the dialog's Assign and Remove) add: `keys` in `context` (empty:
		DefaultContext) given to the action - refused while another action holds them there; remove: taken from the action in
		`context`, or (empty) in every context where the action has them - refused when it has them nowhere. SAVED AT ONCE in a set
		of the person's own (IShortcutManager::SaveCurrentShortcutSetFile - AddShortcut alone writes no file and marks nothing dirty,
		measured; a failed save undoes the change); a set InDesign ships is not written (the dialog will not edit one either) - the
		change lasts until InDesign quits (measured 2026-11-04: a key given to [Default] was gone after a restart, no file written).
		@param outSpelled the keys as the dialog spells them. @param outSaved whether the set's file was written.
		@return false with why when it cannot. */
	virtual bool ChangeShortcut(int32 actionID, bool add, const std::string& keys, const std::string& context, std::string& outSpelled,
								bool& outSaved, std::string& why) = 0;

	/** (app.kesActionIDForShortcut - the dialog's Currently Assigned to) The action keys run: in `context`, or (empty) as they would
		run now - the current context, then the ones it falls back to (IShortcutManager::GetActionIDInContextChain from
		IShortcutUtils::QueryCurrentContext). 0 for none. @return false with why when the keys are no shortcut or no context has that
		name. */
	virtual bool ActionForShortcut(const std::string& keys, const std::string& context, int32& outActionID, std::string& outSpelled,
								   std::string& why) = 0;

	/** (app.kesShortcutContexts - the dialog's Context list) Each context as the shortcut manager names it and as the dialog shows
		it. */
	virtual void ShortcutContexts(std::vector<std::string>& outNames, std::vector<std::string>& outShown) = 0;

	/** (app.kesAllShortcuts - the dialog's Show Set) Every shortcut of the set in use, action by action in the action manager's
		order: the ActionID, the action's area and name as the dialog shows them, the context, the keys. */
	virtual void AllShortcuts(std::vector<int32>& outActions, std::vector<std::string>& outAreas, std::vector<std::string>& outNames,
							  std::vector<std::string>& outContexts, std::vector<std::string>& outKeys) = 0;

	/** (app.kesShortcutSets - the dialog's Set list) The sets, InDesign's own first, each with its flags: kKESSetEditable (a
		person's own; InDesign's cannot be changed) and kKESSetInUse (IShortcutManager's set). IKBSCSetsManager - deprecated in the
		SDK with nothing to replace it for this; its list is empty until ReadSetFiles (measured). @return false with why when this
		InDesign has none. */
	virtual bool ShortcutSets(std::vector<std::string>& outNames, std::vector<int32>& outFlags, std::string& why) = 0;

	/** (app.kesNewShortcutSet - the dialog's New Set) A set of the person's own named `name`, a copy of `basedOn` (empty: the set
		in use) - IKBSCSetsManager::DuplicateSet, which writes the copy's file (measured). Not made the set in use: that is the DOM's
		app.applyShortcutSet (the dialog's own command, kKBSCSetCurrentSetCmdBoss, has no header for its data).
		@return false with why. */
	virtual bool NewShortcutSet(const std::string& name, const std::string& basedOn, std::string& why) = 0;

	/** (app.kesDeleteShortcutSet - the dialog's Delete Set) A set of the person's own, its file gone (IKBSCSetsManager::DeleteSet).
		Refused for InDesign's own sets and for the set in use (apply another first). @return false with why. */
	virtual bool DeleteShortcutSet(const std::string& name, std::string& why) = 0;

	/** (2026-11-03, layoutWindow.kesSplit - KES isSplitLayoutViewShown / toggleSplitLayout) Whether a layout window is
		split (ILayoutViewUtils::IsSplitLayoutViewShown), with set 0 or 1 made so first (ToggleSplitLayoutView when it is the other
		way). APPENDED LAST. @return false when it is no layout window (a story editor, a galley). */
	virtual bool SplitView(IPMUnknown* layoutWindowScript, int32 set, bool& outSplit) = 0;

	/** (2026-11-03, document.kesLayoutWindow(n) - KES queryNthLayout) The document's n-th layout window in the order
		they were opened (IPresentationList, a story editor's or a galley's left out), as its scripting object, addref'd - nil when
		there is no n-th. The DOM's layoutWindows reorders as another window or document comes to the front (measured).
		outCount the number of its layout windows. APPENDED LAST. */
	virtual IPMUnknown* QueryLayoutWindowInOrder(IDataBase* db, int32 n, int32& outCount) = 0;

	// ---- THE FEATURE REQUESTS A SCRIPT CANNOT DO (2026-11-05). APPENDED LAST.

	/** (document.kesSelectedPages) The
		pages selected in the Pages panel while it shows this document: the panel's own list (IUIDListControlData of
		kPagesPanelWidgetBoss: ILayoutUIUtils::GetSelectedPages answers the current page
		when no page is selected or the panel is hidden, and its contract does not say so), the [None] row (kInvalidUID) left out, a
		spread taken as its pages, each page once, the document's pages in their order and then parent pages in the panel's.
		@return false when the panel is not shown or shows another document - no pages are selected in it then. */
	virtual bool PagesPanelSelection(IDataBase* db, std::vector<UID>& outPages) = 0;

	/** (2026-11-05, pageItem.kesX / kesY - the Transform panel's X and Y) The Transform panel's reference point (the nine-square
		proxy) of a layout window of this document - the front view when it is of this document, else its first
		(ILayoutViewUtils::GetAllLayoutViews): IRefPointUIUtils::GetReferencePointPosition, 0 top-left .. 8 bottom-right
		(IReferencePointData::ReferencePointPosition). APPENDED LAST.
		@return false when the document has no layout window - the caller takes the top-left then. */
	virtual bool TransformReferencePosition(IDataBase* db, int32& outPosition) = 0;

	// ---- THE LINKS PANEL'S SELECTION (2026-11-06 - "is it possible to know what link is selected in the Links palette?" was answered
	//  no in 2009 and again in 2024: "there's no method in the scripting API"). APPENDED LAST.

	/** (document.kesSelectedLinks) The links selected in the Links panel while it shows this document, in the panel's order: the
		panel's own answer, ILinksUIUtils::GetLinksSelectedInPanel(kTrue) - what the SDK's customdatalinkui asks for its panel menu.
		@return false when the panel is not shown or shows another document's links - none are selected in it then. */
	virtual bool LinksPanelSelection(IDataBase* db, std::vector<UID>& outLinks) = 0;

	/** (document.kesSelectedLinks = [...] - the 2024 thread asked to SELECT links in the panel by script) Selects these links in the
		Links panel, ILinksUIUtils::SelectLinksInPanel, the panel shown first when it is hidden (ShowPanelByWidgetID - what Window >
		Links does - the keyboard left where it is). The panel shows the FRONT document's links, so db must be the front document's.
		Measured 2026-11-06 (a probe): the panel took L1 and L3; the layout's selection stayed on its frame.
		APPENDED LAST.
		@return false (and why) when db is not the front document's, or the panel cannot be had. */
	virtual bool SelectLinksInPanel(IDataBase* db, const std::vector<UID>& links, std::string& why) = 0;

	/** (app.kesSendSelection(), 2026-11-06) Sends the front selection's queued messages now - ISelectionManager::
		BroadcastQueuedMessages, what InDesign does at idle - so what follows the selection (the Links panel's rows, the
		Transform panel) follows a change made in the same script call. Measured 2026-11-06 (a probe):
		the Links panel held nothing right after the selection changed, and the frame's link after this.
		APPENDED LAST.
		@return false (and why) when there is no selection to send - no document window in front. */
	virtual bool SendSelection(std::string& why) = 0;

	/** (2026-11-07 late night, run_extendscript pointer= - proposal 0o) PointOnLayout for a PRETEND pointer: the same reading,
		without asking which application's window is in front at the point - a pretend pointer stands for a person's pointer over
		InDesign, and on a machine with one screen the conversation's own window covers InDesign (measured 2026-11-07: 0 of 136
		points). APPENDED LAST. */
	virtual bool PointOnLayoutCovered(int32 x, int32 y, IDataBase*& outDb, UID& outPage, PMReal& outX, PMReal& outY, UID& outItem) = 0;

	// ---- THE DIRECT SELECTION TOOL'S POINTS (2026-11-08 - app.kesSelectedPathPoints / pathPoint.kesSelected, KESPathPoints:
	//  app.selection names the polygon, never its points). IPathSelectionSuite on the front selection - its IID is the layout UI's.
	//  APPENDED LAST.

	/** The anchor points selected in the front layout's path selection, in the suite's order: one (item, path, point) each - what
		the Direct Selection tool selects. A segment selected by itself names no point and is left out.
		@return false (and why) when there is no layout selection in front; true with none when no point is selected. */
	virtual bool PathPointSelection(IDataBase*& outDb, std::vector<UID>& outItems, std::vector<int32>& outPaths, std::vector<int32>& outPoints,
		std::string& why) = 0;

	/** Selects anchor points as the Direct Selection tool does. mode 0: they become the path selection (none given: no point stays
		selected); 1: added to it; 2: taken from it. db must be the front document's.
		@return false (and why) otherwise, or when InDesign refused. */
	virtual bool SelectPathPoints(IDataBase* db, const std::vector<UID>& items, const std::vector<int32>& paths, const std::vector<int32>& points,
		int32 mode, std::string& why) = 0;


	// ---- THE PANELS' STATE WRITTEN (2026-11-10 - kesIconic, kesFrontBook, kesSelectedBookContents and kesSelectedPages set).
	//  Each the way a person's click does it, nothing else moved. APPENDED LAST.

	/** (panel.kesIconic = true / false) The column the panel stands in folded into icons, or unfolded - the WHOLE column, as its
		double arrow does (PaletteRefUtils::SetTabPaneMode, the panel tool's fold and show): nothing is closed or opened. The panel
		found as PanelPlacement finds it.
		@return false (and why) when the panel stands in no column - the Tools or Control panel, a closed one - or names none. */
	virtual bool SetPanelIconic(IPMUnknown* panelScript, bool iconic, std::string& why) = 0;

	/** (app.kesFrontBook = book) That book's tab brought to the front of its palette - IPanelMgr::ShowPanelByWidgetID, what its
		item in the Window menu does - so FrontBookFile answers it. The active book is left as it is: a tab clicked does not change
		it.
		@return false (and why) when no panel shows the book, or its column is folded into icons (FrontBookFile reads no front tab
		there - unfold it first). */
	virtual bool BringBookToFront(const IDFile& bookFile, std::string& why) = 0;

	/** (book.kesSelectedBookContents = [...]) Those chapters selected in the Book panel that shows the book, its tab in front - a
		tab behind another has no chapter list built (measured 2026-11-10) - by the list's own controller (IListBoxController::
		SetSelected, the change told as a click's is), each chapter's row its place in the book (IBookContentMgr::GetContentIndex);
		none given, none selected. Read back with BookSelection's read.
		@param contents IN BookContent UIDs of the book's database.
		@return false (and why) when no panel shows the book, its tab is not in front, its list cannot be had, or it holds other
		chapters after. */
	virtual bool SelectBookContents(const IDFile& bookFile, const std::vector<UID>& contents, std::string& why) = 0;

	/** (document.kesSelectedPages = [...]) Those pages selected in the Pages panel - its own list (IUIDListControlData, the one
		PagesPanelSelection reads and the panel's commands go by - ILayoutUIUtils::GetSelectedPages), the panel shown first as
		Window > Pages shows it. The panel shows the FRONT document's pages, so db must be the front document's.
		@param pages IN pages of db - its own or a parent spread's; none given, none selected.
		@return false (and why) when db is not the front document's, the panel cannot be had, or it holds other pages after. */
	virtual bool SelectPagesInPanel(IDataBase* db, const std::vector<UID>& pages, std::string& why) = 0;

	// ---- A REQUEST A SCRIPT IN PYTHON MAKES OF THE DOM, MADE AS EXTENDSCRIPT'S ARE (2026-11-16). APPENDED LAST.

	/** (measured 2026-11-15: with app.scriptPreferences.userInteractionLevel = INTERACT_WITH_ALERTS set from
		Python, the New Page Reference dialog of app.menuActions.itemByID(78082).invoke() stood, where ExtendScript's closed it
		with its default button) What InDesign's
		ActiveScriptState does around each request a script in ExtendScript makes, its user interface's part, for one a script
		in Python makes (KESPythonLang's AskDom): alerts shown or not (CAlert::SetShowAlerts) - left alone while something
		else holds them off; dialogs answered with their default button (IDialogMgr::SetSuppressDialogs) unless the level
		shows them - left alone while something else suppresses them; and progress bars not shown
		(SuppressProgressBarDisplay) while dialogs are not. (ActiveScriptState's fourth, the asset management system's sign-in,
		is IAMSPManager's INTERNAL USE ONLY door: not taken.)
		@param showAlerts IN the engine's IScriptEngine::GetShowAlerts (the level is not NEVER_INTERACT).
		@param showDialogs IN its GetShowDialogs (the level is INTERACT_WITH_ALL).
		@return what ScriptRequestDone puts back - handed to it once, on the main thread. */
	virtual void* ScriptRequestBegins(bool showAlerts, bool showDialogs) = 0;

	/** Puts back what ScriptRequestBegins changed, as ActiveScriptState's end does, and lets go of what it returned. */
	virtual void ScriptRequestDone(void* begun) = 0;

	// ---- THE LAYOUT WINDOWS HELD STILL (2026-11-28, app.kesWithViewsHeld). APPENDED LAST.

	/** hold true: every layout window open now and shown is told not to draw (WM_SETREDRAW - what it shows stays as it
		was), and where every layout view is looking is kept (2026-12-02); hold false: the matching end - each view kept
		by its hold is put back (its page, zoom and centre - layout_windows recall's steps) and the outermost one lets each
		window draw again and has it drawn once. Counted: a hold inside a hold ends with the outer one. Main thread only.
		ui\KESUIFrozenViews.h says why Win32.
		@return how many windows are held after the call. */
	virtual int32 HoldLayoutViews(bool hold) = 0;

	// ---- THE PANEL A SCRIPTING PANEL STANDS FOR, BY ITS ID (2026-12-08, panel.kesScreenBounds and panel.kesClosed written).
	//      APPENDED LAST.

	/** The widgetID of the panel a scripting Panel stands for - as the panels listing prints it and IKIDMCPWindowQuery's panel
		calls take it; the panel found as PanelPlacement finds it, its id read from the panel manager's own list.
		@param panelScript IN the scripting Panel, handed over unread: the boss is the UI's.
		@return 0 when it names no panel. */
	virtual uint32 PanelWidgetOfScript(IPMUnknown* panelScript) = 0;

	// ---- INDESIGN'S OWN WINDOW (2026-12-11, app.kesWindowBounds / kesWindowState / kesRememberWindowPlace - KESAppWindow;
	//      the UI half's KESUIMainWindow). APPENDED LAST.

	/** InDesign's main window as it stands: its box in SCREEN pixels (GetWindowRect) and kKESWindowNormal / Maximized /
		Minimized. Minimized, the box is the one it comes back to (GetWindowPlacement's normal place, in screen pixels). Main
		thread only.
		@return false with `why` when no main window is found. */
	virtual bool AppWindow(int32& left, int32& top, int32& right, int32& bottom, int32& state, std::string& why) = 0;

	/** InDesign's main window put at a box in screen pixels, neither maximized nor minimized: from either it is restored first
		(WM_SYSCOMMAND SC_RESTORE, as the title bar's button). The caller checks the numbers; this refuses a box on none of the
		screens. Main thread only.
		@return false with `why` when it was not placed. */
	virtual bool SetAppWindowBounds(int32 left, int32 top, int32 right, int32 bottom, std::string& why) = 0;

	/** InDesign's main window maximized, minimized or restored (kKESWindowNormal / Maximized / Minimized) by WM_SYSCOMMAND, as
		the title bar's buttons do; normal from a minimized window that was maximized takes both off. Main thread only.
		@return false with `why` when the window did not come to that state. */
	virtual bool SetAppWindowState(int32 state, std::string& why) = 0;

	// ---- THE PERSON'S RECENT ACTIONS FOR SCRIPTS (2026-12-13, app.kesRecentActions / kesRepeatAction / kesWatchActions -
	//      KESRecentActions; the UI half's KESUIRepeat). APPENDED LAST.

	/** The recent ones, newest first (at most ten), each asked whether it can be done now as it is read. Empty while the watch
		is off. A closed document's styles are gone first. Main thread only. */
	virtual void RecentActions(std::vector<KESRecentAction>& out) = 0;

	/** The row of that number done again - 0: the newest - as a press of its row did, and moved to the top keeping its number.
		Main thread only.
		@return false with `why` when the watch is off, no row has that number, or it cannot be done now (nothing done). */
	virtual bool RepeatRecentAction(int32 number, std::string& why) = 0;

	/** The watch turned on or off: the choice kept (IKESRepeatControl::SetOn - the application label kesWatchActions), every
		action watched or none, the recent ones forgotten when off. Main thread only.
		@return false with `why` when the choice could not be kept - the watch has turned all the same. */
	virtual bool WatchActions(bool on, std::string& why) = 0;

	// ---- A WARNING FOR THE PERSON (2026-12-17: what InDesign skipped reading an IDML or a snippet, KESImportProblems; 2026-12-27:
	//      an XML export's stylesheet, KESXsltExport). APPENDED LAST.

	/** text shown in a warning of InDesign's. Asked for at the top of the event loop, no command running. Main thread. */
	virtual void Warn(const std::string& text) = 0;

	// ---- WHAT THE kes NAMES ASKED OF THE WINDOW AND ACTION TOOLS' INTERFACES (2026-12-22, the KES split). APPENDED LAST.

	/** Does this document have a window - any presentation at all (2026-10-10, APPENDED LAST, the vtable rule)?
		WHY IT EXISTS (another plug-in's test of the same day). A document open with NO window is invisible: nobody can see it,
		 close it by hand, or save it, and it keeps its .indd locked. A plug-in that reopens a closed document windowless
		 and fails to give it back leaves exactly that - another plug-in did, after a jump whose window would not come forward, and
		 nothing on screen said so. ping's documents line asks this of every open document (KIDMCPDocRecord::ActiveLine)
		 so a hidden document is named the moment one is there.
		The SDK's own "any presentation" predicate, FindPresCriteria::accept_all - the question another plug-in's and another plug-in's UI halves
		ask for the same reason; its implementation is in WidgetBin, which is why the model half cannot ask it itself.
		@param db IN the document's database (nil = false).
		@return true when the document has at least one presentation. */
	virtual bool DocumentHasWindow(IDataBase* db) = 0;

	/** Where a panel is drawn: its own view's rectangle in SCREEN pixels - the box the panels listing prints, the size
		SizePanel sets. Main thread only.
		@param widgetID IN the panel, as the panels listing prints it.
		@param why OUT when false: no such panel, or it is not on screen (closed, hidden, a tab behind another, its column
		       folded into icons).
		@return true when the panel is on screen and its box is known. */
	virtual bool PanelBox(uint32 widgetID, int32& left, int32& top, int32& right, int32& bottom, std::string& why) = 0;

	/** Gives a panel on screen a box: its width and height through SizePanel (the panel's own limits and its dock's column
		hold, as there - what it ended up as is PanelBox's to say), then, a floating panel, its window moved by as much as the
		panel's top-left stands from where it was asked (MovePanel). A DOCKED PANEL ASKED TO ANOTHER PLACE IS REFUSED BEFORE
		ANYTHING CHANGES: its place is its dock's column; given its present top-left it is sized.
		@param why OUT when false: why nothing was done.
		@return true when the panel was asked. */
	virtual bool SetPanelBox(uint32 widgetID, int32 left, int32 top, int32 right, int32 bottom, std::string& why) = 0;

	/** Closes one panel as the close box of its tab does, or opens it again: PaletteRefUtils::ChangeIsClosed of the panel's
		container. MEASURED 2026-12-08 (the Layers panel tabbed with Links):
		marked closed, the panel alone goes - its tab group's other panel stays, where HidePanelByWidgetID (ShowHidePanels)
		hides the palette with every tab in it - and GetIsClosed reads true; the mark taken off, the panel is not shown by that
		alone, so opening is the mark off and then IPanelMgr::ShowPanelByWidgetID (without the keyboard). Already as asked:
		nothing is done.
		@param why OUT when false: no such panel, one InDesign does not let be closed (CanClose), or the mark did not change.
		@return true when the mark ends as asked. */
	virtual bool ClosePanel(uint32 widgetID, bool closed, std::string& why) = 0;

	/** (2026-11-25, app.kesPlugInDetails - KESPlugInManager) Every menu action and every panel by the plug-in that owns it: an
		action's owner is the plug-in of its action component's class (IActionManager::QueryActionComponent, ::GetClass,
		IClassInfo::GetOwnerComponent), a panel's the plug-in of its view's class. Each action as "area > name" (the accelerator's
		& taken out), each panel by its name - InDesign's words, in the UI's language. The seven mined ids are left out; no
		action's state is read. APPENDED LAST.
		@param menus  OUT (owner PluginID, "area > name") for each action.
		@param panels OUT (owner PluginID, name) for each panel.
		@return false when the action manager could not be reached. */
	virtual bool UiByPlugIn(std::vector<std::pair<uint32, std::string>>& menus, std::vector<std::pair<uint32, std::string>>& panels) = 0;

	// ---- WHAT THE MCP SIDE'S UI HALF ASKS OF THE SHORTCUTS AND THE RECENT ACTIONS (2026-12-22, the KES split). APPENDED LAST.

	/** The shortcuts of one action, in every context, as Windows names keys (IKIDMCPUiInspect::StopScriptKeys says for what).
		@param outKeys OUT one (virtual-key code, MOD_ flags) per shortcut; one no Windows key stands for is left out.
		@param outSpelled OUT each one as the Keyboard Shortcuts dialog spells it, in the same order. */
	virtual void ShortcutWindowsKeys(int32 actionID, std::vector<std::pair<uint32, uint32> >& outKeys, std::vector<std::string>& outSpelled) = 0;

	/** What the record of the person's recent actions heard lately (IKIDMCPActionQuery::Heard says what the listing holds). */
	virtual void HeardActions(std::string& out) = 0;

	/** Is this action one of those left alone because reading its state ends InDesign (KESUIRepeatRules::IsMinedAction)?
		@param forState IN true asks for the reading of a state: the rest of that plug-in's actions are left alone too
		       (KESUIRepeat::IsMinedForState). */
	virtual bool MinedAction(int32 actionID, bool forState) = 0;

	/** (document.kesSelectedSwatches and its five siblings - KESPanelSelection) The UIDs of the rows selected in
		one of six panels - panel is a KESPanelSelection::Panel - in the panel's order; whether each is of the panel's kind is
		the caller's question. Main thread only.
		@return false with `why` empty when the panel is not shown or shows another document (an empty answer); false with `why`
				when its rows do not say what they stand for in this version of InDesign. */
	virtual bool PanelSelection(IDataBase* db, int32 panel, std::vector<UID>& outRows, std::string& why) = 0;

	/** These rows selected in that panel and no other ([] none) - the panel shown first, a closed parent opened, nothing told to
		the panel that would apply a swatch or a condition. db must be the front document's; every UID must have a row, or
		nothing is selected. Main thread only.
		@return false with `why` when it is not done. */
	virtual bool SelectInPanel(IDataBase* db, int32 panel, const std::vector<UID>& rows, std::string& why) = 0;
};

/** ShortcutSets' flags (2026-11-03). */
const int32 kKESSetEditable = 1;		// a set of the person's own - InDesign's own sets cannot be changed
const int32 kKESSetInUse = 2;		// the set the shortcut manager uses now

/** How InDesign's own window stands - AppWindow / SetAppWindowState (2026-12-11). */
const int32 kKESWindowNormal = 0;
const int32 kKESWindowMaximized = 1;
const int32 kKESWindowMinimized = 2;

#endif // __IKESUiReader__

// End, IKESUiReader.h.
