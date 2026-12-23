//========================================================================================
//
//  KESUIPanels.h - a panel of InDesign's found, named, placed in words and given a size: what the kes names
//  (panel.kesPlacement, panel.kesScreenBounds) and the panel tool both stand on. NO STATE HERE - no static, no cache, nothing
//  registered - so either plug-in may compile this file for itself. Main thread only.
//
//========================================================================================

#ifndef __KESUIPanels_h__
#define __KESUIPanels_h__

#include "PaletteRef.h"
#include "PMPoint.h"
#include "PMString.h"
#include "widgetid.h"

#include <string>

class IApplication;
class IControlView;
class IPanelMgr;

namespace KESUIPanels
{
	/** A panel's view, asked for afresh every time (the .cpp says why). @return an owned reference, or nil. */
	IControlView* QueryPanelView(IPanelMgr* panelMgr, const WidgetID& wanted);

	/** The floating dock a palette sits in - the palette itself when it is one; invalid when it is docked. */
	PaletteRef FloatingDockOf(const PaletteRef& from);

	/** Where a panel is now; invalid when it is in no palette. */
	PaletteRef ContainerOf(IPanelMgr* panelMgr, const WidgetID& widgetID);

	/** Where a panel is, in words: dock or float@, column, group, tab - the place column of the panels listing. */
	std::string PalettePlace(IControlView* panel);

	/** A panel's name as a person reads it, from the key - or the path of keys - the panel list holds.
		@param composite OUT whether it was a path: a submenu in front of the name. */
	std::string TranslatedPanelName(PMString raw, bool& composite);

	/** What giving a panel a size came to. */
	struct Resized
	{
		bool	fAsked;			// false: it had that size already, nothing was asked
		bool	fFloating;		// its view was resized; otherwise its docked palette was asked
		bool	fLimitsAgain;	// docked: the palette's limits were worked out again first
		PMPoint	fWanted;		// the size asked for, a side not given as it stood
		PMPoint	fAllowed;		// what the panel's own rules allow of that
		int32	fMovedUp;		// floating: how far its window was moved up, px
		int32	fBelow;			// floating: how far its bottom was below the screen's palette area before that, px
		int32	fAreaHeight;	// floating, and below: that area's height, px
		Resized() : fAsked(false), fFloating(false), fLimitsAgain(false), fMovedUp(0), fBelow(0), fAreaHeight(0) {}
	};

	/** Gives a panel on screen a width and a height (0 or less = left as it is), and lets the palettes lay out. What size it
		ended up with is the caller's to read, from a view asked for afresh.
		@return false when the panel is in no palette - nothing was done. */
	bool ResizePanel(IApplication* app, IPanelMgr* panelMgr, const WidgetID& widgetID, int32 width, int32 height, Resized& out);
}

#endif // __KESUIPanels_h__

// End, KESUIPanels.h.
