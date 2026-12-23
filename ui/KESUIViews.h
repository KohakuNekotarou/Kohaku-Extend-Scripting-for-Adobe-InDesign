//========================================================================================
//
//  KESUIViews.h - a layout view: where it is looking, a page brought into it, and which view a widget under a
//  point belongs to. Both the kes names and the MCP tools stand on these. NO STATE HERE, so either plug-in may compile this file for
//  itself. Main thread only.
//
//========================================================================================

#ifndef __KESUIViews_h__
#define __KESUIViews_h__

#include "UIDRef.h"

class IControlView;
class IDataBase;
class IPanorama;

namespace KESUIViews
{
	/** The panorama of a layout view, a split pane's found on its parent. @return an owned reference, or nil. */
	IPanorama* QueryPanoramaOf(IControlView* view);

	/** Puts a page into one view, and makes it that view's current page. @return true when the command ran. */
	bool EnsureViewShowsPage(IControlView* view, IDataBase* db, UID pageUID);

	/** The layout view a widget found under a point belongs to. Not owned; nil when it is beside every view. */
	IControlView* LayoutViewAt(IControlView* under);
}

#endif // __KESUIViews_h__

// End, KESUIViews.h.
