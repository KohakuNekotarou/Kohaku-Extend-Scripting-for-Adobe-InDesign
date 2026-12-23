//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES), the UI half - the layout windows' drawing kept off the screen. KESUIFrozenViews.h
//  says why.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "ICommand.h"
#include "IControlView.h"
#include "IDataBase.h"
#include "IDocument.h"
#include "ILayoutControlData.h"
#include "ILayoutUIUtils.h"				// MakeZoomCmd, GetVisiblePageUID
#include "ILayoutViewUtils.h"			// GetAllLayoutViews
#include "IPanorama.h"					// where a view is looking

// General includes:
#include "CmdUtils.h"
#include "ErrorUtils.h"					// GlobalErrorStatePreserver
#include "K2Vector.h"
#include "PersistUtils.h"
#include "PMPoint.h"
#include "SpreadID.h"					// kPageBoss
#include "Utils.h"

#include "KESUIFrozenViews.h"
#include "KESUIViews.h"				// a view's panorama, a page brought into it

#include <windows.h>

#include <memory>
#include <new>
#include <vector>

using KESUIViews::EnsureViewShowsPage;
using KESUIViews::QueryPanoramaOf;

namespace
{
	int gFreezeDepth = 0;				// the freezes standing - the outermost one freezes and thaws
	std::vector<HWND> gFrozen;			// the windows the outermost freeze told not to draw, not yet thawed
	std::vector<KESUIViewPlaces::Places*> gPlaces;	// one for each freeze standing: where the views were looking

	bool HasClass(HWND hwnd, const wchar_t* name)
	{
		wchar_t cls[64] = { 0 };
		::GetClassNameW(hwnd, cls, 63);
		return ::wcscmp(cls, name) == 0;
	}

	// A DOCUMENT WINDOW'S LAYOUT WINDOW: the DroverLord "OS_ViewContainer" an OWL.Document holds as its own child (docked
	// or floating).
	BOOL CALLBACK OnChild(HWND hwnd, LPARAM lp)
	{
		if (!HasClass(hwnd, L"OWL.Document"))
			return TRUE;
		for (HWND c = ::GetWindow(hwnd, GW_CHILD); c != nullptr; c = ::GetWindow(c, GW_HWNDNEXT))
		{
			wchar_t title[32] = { 0 };
			::GetWindowTextW(c, title, 31);
			if (HasClass(c, L"DroverLord - Window Class") && ::wcscmp(title, L"OS_ViewContainer") == 0)
				reinterpret_cast<std::vector<HWND>*>(lp)->push_back(c);
		}
		return TRUE;
	}

	BOOL CALLBACK OnTopLevel(HWND hwnd, LPARAM lp)
	{
		DWORD pid = 0;
		::GetWindowThreadProcessId(hwnd, &pid);
		if (pid == ::GetCurrentProcessId())
			::EnumChildWindows(hwnd, OnChild, lp);
		return TRUE;
	}
}	// anonymous namespace

// ---- (2026-12-02) KESUIViewPlaces - where the layout views are looking, kept and put back around app.kesWithViewsHeld's
//  function (KESUIFrozenViews.h says why). The steps of layout_windows' recall (KIDMCPUIWindows.cpp), kept apart from its one slot (gMarks): a held function must not
//  overwrite what layout_windows remember kept, nor recall put back what a function's hold kept.

struct KESUIViewPlaces::Places
{
	struct Place
	{
		const IControlView*	fView;		// compared, never followed: the view may be gone when the places are put back
		const IDataBase*	fDb;		// likewise - with the view, what says "the same view of the same document"
		PMReal				fZoom;		// the actual scale, as MakeZoomCmd takes it
		PMPoint				fCentre;	// what the zoom is set around, as recall
		PMPoint				fOrigin;	// what is at the frame's top-left: the scroll itself, put back last
		UID					fPage;
		Place() : fView(nil), fDb(nil), fZoom(0.0), fPage(kInvalidUID) {}
	};
	std::vector<Place> fAll;
};

namespace
{
	/** Every layout view of every open document, and the database each belongs to (nil for one with none). */
	void AllLayoutViews(K2Vector<IControlView*>& views, std::vector<IDataBase*>& dbs)
	{
		Utils<ILayoutViewUtils> layoutViewUtils;
		if (!layoutViewUtils.Exists())
			return;
		layoutViewUtils->GetAllLayoutViews(views, nil, nil);
		for (int32 i = 0; i < static_cast<int32>(views.size()); ++i)
		{
			InterfacePtr<ILayoutControlData> layout(views[i], UseDefaultIID());
			IDocument* const doc = (layout != nil) ? layout->GetDocument() : nil;
			dbs.push_back((doc != nil) ? ::GetDataBase(doc) : nil);
		}
	}

	/** A view's zoom set, with the centre set before it and again after, as recall (a magnification moves what is at the
		centre). A failed zoom is no error left standing. */
	void ZoomAround(IControlView* view, IPanorama* pano, const PMReal& zoom, const PMPoint& centre)
	{
		pano->ScrollContentLocationToFrameCenter(centre, kTrue);
		Utils<ILayoutUIUtils> layoutUiUtils;
		ICommand* const made = layoutUiUtils.Exists() ? layoutUiUtils->MakeZoomCmd(view, zoom, ILayoutControlData::kFitNone) : nil;
		InterfacePtr<ICommand> zoomCmd(made);
		if (zoomCmd == nil || CmdUtils::ProcessCommand(zoomCmd) != kSuccess)
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		pano->ScrollContentLocationToFrameCenter(centre, kTrue);
	}
}	// anonymous namespace

KESUIViewPlaces::Places* KESUIViewPlaces::Take()
{
	Places* const kept = new (std::nothrow) Places;
	if (kept == nil)
		return nil;
	K2Vector<IControlView*> views;
	std::vector<IDataBase*> dbs;
	AllLayoutViews(views, dbs);
	Utils<ILayoutUIUtils> layoutUiUtils;
	for (int32 i = 0; i < static_cast<int32>(views.size()); ++i)
	{
		InterfacePtr<IPanorama> pano(QueryPanoramaOf(views[i]));
		if (pano == nil || dbs[i] == nil)
			continue;
		Places::Place place;
		place.fView = views[i];
		place.fDb = dbs[i];
		place.fZoom = pano->GetXScaleFactor(kTrue);
		place.fCentre = pano->GetContentLocationAtFrameCenter();
		place.fOrigin = pano->GetContentLocationAtFrameOrigin();
		place.fPage = layoutUiUtils.Exists() ? layoutUiUtils->GetVisiblePageUID(views[i]) : kInvalidUID;
		kept->fAll.push_back(place);
	}
	return kept;
}

int KESUIViewPlaces::PutBack(Places* kept)
{
	const std::unique_ptr<Places> owned(kept);
	if (kept == nil || kept->fAll.empty())
		return 0;
	// NO COMMAND UNDER A SET GLOBAL ERROR (one processed under one ends in a protective shutdown - CmdUtils.h), and a
	//  function that threw can leave one standing here: cleared while the views are moved, and the function's error
	//  standing again after (the preserver's destructor).
	GlobalErrorStatePreserver keepErrorState;
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);

	K2Vector<IControlView*> views;
	std::vector<IDataBase*> dbs;
	AllLayoutViews(views, dbs);
	Utils<ILayoutUIUtils> layoutUiUtils;
	int moved = 0;
	for (int32 i = 0; i < static_cast<int32>(views.size()); ++i)
	{
		IDataBase* const db = dbs[i];
		const Places::Place* place = nil;
		for (size_t k = 0; k < kept->fAll.size() && place == nil; ++k)
			if (kept->fAll[k].fView == views[i] && kept->fAll[k].fDb == db)
				place = &kept->fAll[k];
		if (place == nil || db == nil)
			continue;		// a view opened inside the function: left where the function left it
		InterfacePtr<IPanorama> pano(QueryPanoramaOf(views[i]));
		if (pano == nil)
			continue;
		bool movedThis = false;

		// THE PAGE FIRST, as recall does: without it InDesign's current spread stays the one the function went to. Only a
		//  page that is a page of that document now: the function may have deleted it, and a view and a database at the
		//  addresses of before can be another document's after a close and an open inside.
		const UID nowPage = layoutUiUtils.Exists() ? layoutUiUtils->GetVisiblePageUID(views[i]) : kInvalidUID;
		if (place->fPage != kInvalidUID && place->fPage != nowPage && db->IsValidUID(place->fPage)
			&& db->GetClass(place->fPage) == kPageBoss)
			movedThis = EnsureViewShowsPage(views[i], db, place->fPage);

		const bool zoomOff = (pano->GetXScaleFactor(kTrue) != place->fZoom);
		if (zoomOff)
		{
			ZoomAround(views[i], pano, place->fZoom, place->fCentre);
			movedThis = true;
		}
		// THE SCROLL LAST, BY THE FRAME'S TOP-LEFT, AND BY THE CENTRE WHEN THAT DID NOT LAND (measured 2026-12-02, each way
		//  one pixel off where the other was not): at 200% the centre put back landed a pixel short and the top-left did not;
		//  at 75% a top-left reached by a zoom (-628, -303) was not reached by scrolling to it - the scroll stopped at the
		//  page's own (-627, -302) - and the centre reached it.
		if (pano->GetContentLocationAtFrameOrigin() != place->fOrigin)
		{
			pano->ScrollContentLocationToFrameOrigin(place->fOrigin, kTrue);
			movedThis = true;
		}
		if (pano->GetContentLocationAtFrameOrigin() != place->fOrigin)
			pano->ScrollContentLocationToFrameCenter(place->fCentre, kTrue);
		// A POINT OFF IS LEFT WHEN THE FUNCTION THREW after it turned the page and zoomed, from a place only a zoom had
		//  reached (measured 2026-12-02: a new document at 75% - top-left (-628, -302) - came back at (-627, -302); the same
		//  function without the throw came back exactly). The rollback of the throw moves the view first (to the old page's
		//  place, at the function's zoom), and a scroll moves by whole pixels from where the view stands - so the steps
		//  above land elsewhere from there. Neither a second zoom at the same scale nor a zoom told the centre (MakeZoomCmd's
		//  pt) reached it.
		if (movedThis)
			++moved;
	}
	return moved;
}

int KESUIFrozenViews::Freeze()
{
	// Kept at EVERY freeze, the inner ones too: an inner function's moves are put back at its own end.
	gPlaces.push_back(KESUIViewPlaces::Take());
	if (gFreezeDepth++ > 0)
		return static_cast<int>(gFrozen.size());
	std::vector<HWND> windows;
	::EnumWindows(OnTopLevel, reinterpret_cast<LPARAM>(&windows));
	const DWORD thread = ::GetCurrentThreadId();
	for (size_t i = 0; i < windows.size(); ++i)
	{
		if (::GetWindowThreadProcessId(windows[i], nullptr) != thread)
			continue;
		// ONLY A WINDOW THAT IS SHOWN, by its own style: WM_SETREDRAW TRUE sets WS_VISIBLE again (DefWindowProc) - told to
		// a window that was hidden, the thaw would show it.
		if ((::GetWindowLongW(windows[i], GWL_STYLE) & WS_VISIBLE) == 0)
			continue;
		::SendMessageW(windows[i], WM_SETREDRAW, FALSE, 0);
		gFrozen.push_back(windows[i]);
	}
	return static_cast<int>(gFrozen.size());
}

int KESUIFrozenViews::Thaw()
{
	if (gFreezeDepth <= 0)
		return 0;
	// PUT BACK WHILE STILL HELD: the page, zoom and scroll go back unseen, and the one draw below shows where they stand.
	if (!gPlaces.empty())
	{
		KESUIViewPlaces::Places* const kept = gPlaces.back();
		gPlaces.pop_back();
		KESUIViewPlaces::PutBack(kept);
	}
	if (--gFreezeDepth > 0)
		return static_cast<int>(gFrozen.size());
	std::vector<HWND> frozen;
	frozen.swap(gFrozen);
	const DWORD thread = ::GetCurrentThreadId();
	for (size_t i = 0; i < frozen.size(); ++i)
	{
		// A window gone inside the freeze (its document closed) is left - and a handle given again since to another window
		// is told nothing: the same thread's layout window only.
		if (!::IsWindow(frozen[i]) || ::GetWindowThreadProcessId(frozen[i], nullptr) != thread
			|| !HasClass(frozen[i], L"DroverLord - Window Class"))
			continue;
		::SendMessageW(frozen[i], WM_SETREDRAW, TRUE, 0);
		// ASKED TO DRAW, NOT DRAWN HERE (no RDW_UPDATENOW - measured 2026-11-28): the function had closed the document, and a
		// script's close inside a call from C++ leaves the document half closed until the call ends; drawn at once, its
		// window's rulers read what was gone and InDesign crashed (RULERS.RPLN, access violation). Left to InDesign's own
		// next paint, the window is drawn when the close is done - or is gone.
		::RedrawWindow(frozen[i], nullptr, nullptr, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
	}
	return 0;
}

// End, KESUIFrozenViews.cpp.
