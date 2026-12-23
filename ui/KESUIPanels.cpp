//========================================================================================
//
//  KESUIPanels.cpp - see KESUIPanels.h. No state in this file: both plug-ins may compile it.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IApplication.h"
#include "IControlView.h"
#include "IMonitorInfo.h"				// GetPaletteAreaRect - a panel sized off the screen is moved back on (ResizePanel)
#include "IPanelMgr.h"					// GetPaletteRefContainingPanel - where a panel sits (PalettePlace)
#include "ISession.h"
#include "IWidgetParent.h"				// a docked panel's palette sizer is above it

// General includes:
#include "AppUIID.h"					// IOWLPaletteSizer's IID
#include "PaletteRefUtils.h"			// the palette tree
#include "PersistUtils.h"				// ::GetDataBase
#include "PMRect.h"

// The palette sizer of a docked panel (ResizePanel). In source/open, reached the way another plug-in's code
// reaches it - the SDK's own OpenTestHeader.h lists it as meant to compile from
// outside source/open.
#include "../../open/interfaces/ui/IOWLPaletteSizer.h"

#include <windows.h>				// GetAncestor - a floating dock named by its window (PalettePlace)
#include <sstream>
#include <string>

// Project includes:
#include "KESUIPanels.h"

namespace
{

/** "i/n" - where a child sits among its parent's children, 1-based, or "?/n" when it is not
	found there. */
std::string PositionAmong(const PaletteRef& parent, const PaletteRef& child)
{
	const uint16 n = PaletteRefUtils::GetChildCountOfPalette(parent);
	std::ostringstream o;
	for (uint16 i = 0; i < n; ++i)
	{
		if (PaletteRefUtils::GetNthChildOfPalette(parent, i) == child)
		{
			o << (i + 1) << "/" << n;
			return o.str();
		}
	}
	o << "?/" << n;
	return o.str();
}

/** A dock as the panels listing names it: a floating one by the handle of its window (the same
	number capture target='list' prints for an OWL.Dock), a docked one by its edge. */
std::string DockName(const PaletteRef& dock)
{
	std::ostringstream o;
	if (PaletteRefUtils::IsFloatingTabbedPaletteDock(dock))
	{
		const HWND hwnd = dock.GetOWLControl();
		const HWND root = (hwnd != nil) ? ::GetAncestor(hwnd, GA_ROOT) : nil;
		o << "float@0x" << std::hex << reinterpret_cast<unsigned __int64>(root != nil ? root : hwnd);
		return o.str();
	}
	switch (PaletteRefUtils::GetDockLocation(dock))
	{
	case PaletteRefUtils::kLeft_DockLocation:			return "dock:left";
	case PaletteRefUtils::kTop_DockLocation:			return "dock:top";
	case PaletteRefUtils::kRight_DockLocation:			return "dock:right";
	case PaletteRefUtils::kBottom_DockLocation:			return "dock:bottom";
	case PaletteRefUtils::kFloating_DockLocation:		return "dock:floating";
	case PaletteRefUtils::kAppContainer_DockLocation:	return "dock:app";
	default:											return "dock:?";
	}
}

}	// anonymous namespace


/* PalettePlace
   The palette tree's shape for a panel in a tab group is container -> tab group -> tab pane ->
   dock (PaletteRef.h:96-101, and measured for the Book panel on 2026-09-25 by another plug-in). Every step is
   checked before the next is asked: PaletteRefUtils.h says nothing of what its calls do with an
   invalid PaletteRef, so none is ever handed one (another plug-in's code keeps the same rule).
   A panel in some other shape - the toolbox, the Control panel - is named by what it is.
*/
std::string KESUIPanels::PalettePlace(IControlView* panel)
{
	if (panel == nil)
		return "?";
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IPanelMgr> panelMgr(app != nil ? app->QueryPanelManager() : nil);
	if (panelMgr == nil)
		return "?";

	const PaletteRef container = panelMgr->GetPaletteRefContainingPanel(panel);
	if (!container.IsValid())
		return "-";
	if (PaletteRefUtils::IsToolbar(container))
		return "toolbar";
	if (PaletteRefUtils::IsControlBar(container))
		return "controlbar";

	const PaletteRef group = PaletteRefUtils::GetParentOfPalette(container);
	if (!group.IsValid() || !PaletteRefUtils::IsTabGroup(group))
		return "other";
	const PaletteRef column = PaletteRefUtils::GetParentOfPalette(group);
	if (!column.IsValid() || !PaletteRefUtils::IsTabPane(column))
		return "other";
	// BOTH TESTS: whether IsDock also answers for a FLOATING dock is not said in the header, and another plug-in
	//  finds its floating dock with IsFloatingTabbedPaletteDock - so either is taken.
	const PaletteRef dock = PaletteRefUtils::GetParentOfPalette(column);
	if (!dock.IsValid()
			|| !(PaletteRefUtils::IsDock(dock) || PaletteRefUtils::IsFloatingTabbedPaletteDock(dock)))
		return "other";

	std::ostringstream o;
	o << DockName(dock)
	  << " c" << PositionAmong(dock, column)
	  << " g" << PositionAmong(column, group)
	  << " t" << PositionAmong(group, container);
	if (PaletteRefUtils::GetTabPaneMode(column) == PaletteRefUtils::kIcon_TabPaneMode)
		o << " icons";
	// THE DOCK'S OWN MODE, WHEN IT IS NOT THE ORDINARY ONE (2026-09-28). An icon's drawer, open, read
	//  "float@..." exactly like a floating palette, and a person and then I took it for one; the dock
	//  modes kConcealed / kRevealed (PaletteRefUtils.h:67-72) are the candidates for telling a drawer
	//  apart. Printed so the next reading of an open drawer says which, if either, it is.
	switch (PaletteRefUtils::GetDockMode(dock))
	{
	case PaletteRefUtils::kConcealed_DockMode:	o << " concealed";	break;
	case PaletteRefUtils::kRevealed_DockMode:	o << " revealed";	break;
	default:									break;
	}
	// WHAT PaletteRefUtils SAYS OF IT, WHEN THAT IS NOT THE ORDINARY ANSWER (2026-10-03, another plug-in's
	//  book panel recheck). Another plug-in remembers where InDesign's Book panel was and decides from these three
	//  answers - and not one of them could be read without a diagnostic build:
	//    dockvis=0   IsPaletteVisible(dock) is false - a dock InDesign hid (a book panel it throws out
	//                of a dock lands in one, measured 2026-09-27). Whether a palette folded into icons,
	//                or panels hidden with Tab, read so too was not measured - which is why it is printed.
	//    closed      GetIsClosed(container) - marked closed by its close box (PaletteRefUtils.h:455-465).
	//    floating=N  IsPaletteFloating(container), printed only when it disagrees with the kind of dock
	//                the panel sits in: an icon's open drawer reads "float@..." (2026-09-28), and this is
	//                what the panel itself answers there.
	if (!PaletteRefUtils::IsPaletteVisible(dock))
		o << " dockvis=0";
	if (PaletteRefUtils::GetIsClosed(container))
		o << " closed";
	const bool dockFloats = PaletteRefUtils::IsFloatingTabbedPaletteDock(dock) ? true : false;
	const bool panelFloats = PaletteRefUtils::IsPaletteFloating(container) ? true : false;
	if (dockFloats != panelFloats)
		o << " floating=" << (panelFloats ? 1 : 0);
	return o.str();
}


/** A panel's view, looked up the way the panels listing does it (by its UID in the panel database) and
	asked for AFRESH EVERY TIME: ShowPanel changes whether the panel is shown, and a panel that is not
	shown may be purged (IPanelMgr.h:118) - so a view held across the steps could be a dead one.
	@return an owned reference, or nil. */
IControlView* KESUIPanels::QueryPanelView(IPanelMgr* panelMgr, const WidgetID& wanted)
{
	IDataBase* const panelDB = ::GetDataBase(panelMgr);
	if (panelDB == nil)
		return nil;
	const uint32 count = panelMgr->GetPanelCount();
	for (uint32 i = 0; i < count; ++i)
	{
		UID uid;
		WidgetID widgetID;
		if (!panelMgr->GetNthPanelInfo(i, uid, nil, &widgetID) || widgetID != wanted)
			continue;
		InterfacePtr<IControlView> view(panelDB, uid, UseDefaultIID());
		return view.forget();
	}
	return nil;
}


/** The floating dock a palette sits in - the palette itself when it is one; invalid when the palette is
	docked. The guard only stops a walk that never ends. */
PaletteRef KESUIPanels::FloatingDockOf(const PaletteRef& from)
{
	PaletteRef p = from;
	for (int32 guard = 0; p.IsValid() && guard < 16; ++guard)
	{
		if (PaletteRefUtils::IsFloatingTabbedPaletteDock(p))
			return p;
		p = PaletteRefUtils::GetParentOfPalette(p);
	}
	return PaletteRef();
}


/** Where a panel is now - asked again after every step that moves it (QueryPanelView says why). */
PaletteRef KESUIPanels::ContainerOf(IPanelMgr* panelMgr, const WidgetID& widgetID)
{
	InterfacePtr<IControlView> view(QueryPanelView(panelMgr, widgetID));
	return (view != nil) ? panelMgr->GetPaletteRefContainingPanel(view) : PaletteRef();
}


/** A panel's name as a person reads it, from the key - or the PATH OF KEYS - the panel list holds.

	Translate() ON ITS OWN WAS NOT ENOUGH, AND THE REASON IS STRUCTURAL. PanelList.fh lets
	the panelName field carry a submenu in front of the name, separated by a colon
	("MyWindowSubmenu:MyPanelName"), and InDesign's menu builder splits on that colon and
	translates each half. Handed the whole composite, the string table finds no such key and
	hands it straight back - so this listing printed
	"KohakuNekotarou:0x1EA500kOtherPanelTitleKey" while the Window menu, on the same screen, said
	"Kohaku Plug-Ins > another plug-in".

	AND IT WAS NOT THE OWNING PLUG-IN'S FAULT, which is what makes it worth fixing HERE rather
	than there. Measured 2026-08-27: InDesign's own panels print exactly the same way
	("StylesSubmenu:CharStyles_Menu", "TypeSubmenu:&Paragraph_menu"), because every panel that
	lives in a submenu has a composite name. One reading was blamed on another plug-in before this was
	measured.

	@param raw IN the panelName as the panel list holds it. Taken BY VALUE because Translate()
	       rewrites the string in place and the caller still wants the key.
	@param composite OUT true when a colon was found - which is exactly when the caller should
	       also print the raw key, since a path is not something a .fr can be grepped for.
*/
std::string KESUIPanels::TranslatedPanelName(PMString raw, bool& composite)
{
	const std::string whole = raw.GetUTF8String();
	composite = (whole.find(':') != std::string::npos);

	if (!composite)
	{
		raw.Translate();
		return raw.GetUTF8String();
	}

	// THE KEYS ARE ASCII, WHICH IS WHAT MAKES SPLITTING THE UTF-8 SAFE HERE: a byte equal to
	// ':' cannot be part of a multi-byte character in UTF-8, so no character can be cut in half.
	std::string out;
	size_t start = 0;
	while (start <= whole.size())
	{
		const size_t stop  = whole.find(':', start);
		const size_t count = (stop == std::string::npos) ? std::string::npos : (stop - start);

		PMString part(whole.substr(start, count).c_str());
		part.Translate();

		if (!out.empty())
			out += " > ";
		out += part.GetUTF8String();

		if (stop == std::string::npos)
			break;
		start = stop + 1;
	}
	return out;
}


/* ResizePanel
   Two routes, a floating panel's and a docked one's; the words about it are the caller's (IKIDMCPWindowQuery::SizePanel).
*/
bool KESUIPanels::ResizePanel(IApplication* app, IPanelMgr* panelMgr, const WidgetID& widgetID, int32 width, int32 height, Resized& out)
{
	out = Resized();
	if (app == nil || panelMgr == nil)
		return false;
	InterfacePtr<IControlView> view(QueryPanelView(panelMgr, widgetID));
	if (view == nil)
		return false;
	const PaletteRef palette = panelMgr->GetPaletteRefContainingPanel(view);
	if (!palette.IsValid())
		return false;

	const PMRect before = view->GetFrame();
	const PMReal wantW = (width > 0) ? PMReal(width) : before.Width();
	const PMReal wantH = (height > 0) ? PMReal(height) : before.Height();
	const int32 dW = ::ToInt32(wantW - before.Width());
	const int32 dH = ::ToInt32(wantH - before.Height());

	// WHAT THE PANEL ITSELF ALLOWS, asked of it for either route (IControlView.h:174-176 - ConstrainDimensions is the
	//  caller's to call, and only reads): a size it holds to its own rules is the panel's answer, not a failure of this
	//  call (2026-10-25, proposal N5 - a sweep of another plug-in's widths read 156 "errors" at its floor of 266 px).
	out.fWanted = PMPoint(wantW, wantH);
	out.fAllowed = view->ConstrainDimensions(out.fWanted);
	out.fAsked = (dW != 0 || dH != 0);
	out.fFloating = PaletteRefUtils::IsPaletteFloating(palette) ? true : false;

	if (out.fAsked && out.fFloating)
	{
		// THROUGH ConstrainDimensions, WHICH IS THE CALLER'S JOB (IControlView.h:174-176) - the panel's
		//  own size rules live there (another plug-in's panel: the top pane's height; a list panel: its minimum).
		view->Resize(out.fAllowed);

		// A FLOATING PANEL GROWS DOWNWARDS, AND MAY GROW OFF THE SCREEN (measured 2026-10-01: another plug-in's
		//  panel at y=306 asked for 900 px on a 768-px screen reached y=1189 - rows built, but nowhere a
		//  person can see them or capture can photograph them). Another plug-in shrinks such a panel back.
		//  a caller who asked for a height wants
		//  the height, so here the floating dock is MOVED UP instead, as far as the top of the screen's
		//  palette area - and what is still below the screen after that is the caller's to say.
		PaletteRefUtils::ForcePaletteSystemToPerformLayout();
		const PaletteRef dock = FloatingDockOf(ContainerOf(panelMgr, widgetID));
		InterfacePtr<const IMonitorInfo> monitors(app, UseDefaultIID());
		if (dock.IsValid() && monitors != nil)
		{
			const SysRect b = PaletteRefUtils::GetPaletteBounds(dock);
			SysPoint topLeft;
			::SetSysPoint(topLeft, SysRectLeft(b), SysRectTop(b));
			const GSysRect area = monitors->GetPaletteAreaRect(topLeft);
			const int32 below = SysRectBottom(b) - SysRectBottom(area);
			if (below > 0)
			{
				const int32 lifted = SysRectTop(b) - below;		// (no std::max: windows.h is included above)
				const int32 newTop = (lifted > SysRectTop(area)) ? lifted : SysRectTop(area);
				out.fBelow = below;
				out.fMovedUp = SysRectTop(b) - newTop;
				out.fAreaHeight = SysRectHeight(area);
				if (out.fMovedUp > 0)
					PaletteRefUtils::SetPalettePosition(dock, SysRectLeft(b), newTop);
			}
		}
	}
	else if (out.fAsked)
	{
		// THE SIZER FIRST: a docked palette clamps a request to the min/max worked out at its last
		//  resize (another plug-in's code UpdatePaletteSizeLimits; linksui's "so we have to force a
		//  recalculation"). It lives above the panel, so it is asked through the parent chain.
		InterfacePtr<const IWidgetParent> wp(view, UseDefaultIID());
		InterfacePtr<IOWLPaletteSizer> sizer(wp != nil
			? (IOWLPaletteSizer*)wp->QueryParentFor(IOWLPaletteSizer::kDefaultIID) : nil);
		if (sizer != nil)
			sizer->UpdateOWLPaletteSizes();
		out.fLimitsAgain = (sizer != nil);

		const SysRect bounds = PaletteRefUtils::GetPaletteBounds(palette);
		SysPoint newSize;
		::SetSysPoint(newSize, SysRectWidth(bounds) + dW, SysRectHeight(bounds) + dH);
		PaletteRefUtils::SetPaletteSize(palette, newSize);
	}

	// The palette layout is not synchronous (PaletteRefUtils.h:343): let it run before the panel is
	// asked again - afresh, since a view held across a layout can be a dead one (QueryPanelView).
	PaletteRefUtils::ForcePaletteSystemToPerformLayout();
	return true;
}

// End, KESUIPanels.cpp.
