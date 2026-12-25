//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - a page with the document's bleed round it: see KESPageBleed.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IDocument.h"
#include "IGeometry.h"
#include "IHierarchy.h"
#include "IPageList.h"
#include "IPageSetupPrefs.h"			// GetBleedBoxPref
#include "ISpread.h"

#include <algorithm>

#include "KESPageBleed.h"
#include "KESPageRaster.h"				// PageInSpread

namespace
{
const double kTouching = 0.01;			// points: two pages side by side share an edge

double AtLeastNone(const PMReal& distance)
{
	return std::max(0.0, ::ToDouble(distance));
}
}	// anonymous namespace


KESPageBleed::Edges KESPageBleed::Set(IDataBase* db, const UID& page)
{
	Edges set;
	InterfacePtr<IDocument> doc(db, (db != nil) ? db->GetRootUID() : kInvalidUID, UseDefaultIID());
	if (doc == nil)
		return set;
	InterfacePtr<IPageSetupPrefs> setup(doc->GetDocWorkSpace(), IID_IPAGEPREFERENCES);
	InterfacePtr<IPageList> pages(doc, UseDefaultIID());
	if (setup == nil)
		return set;
	// (the inside is kept in left and the outside in right - IPageSetupPrefs.h)
	const PMRect bleed = setup->GetBleedBoxPref();
	const bool leftHand = (pages != nil && pages->GetPageType(page) == kLeftPage);
	set.fLeft = AtLeastNone(leftHand ? bleed.Right() : bleed.Left());
	set.fRight = AtLeastNone(leftHand ? bleed.Left() : bleed.Right());
	set.fTop = AtLeastNone(bleed.Top());
	set.fBottom = AtLeastNone(bleed.Bottom());
	return set;
}


KESPageBleed::Edges KESPageBleed::Round(IDataBase* db, const UID& page, PMRect& box)
{
	Edges round;
	box = PMRect(0, 0, 0, 0);
	InterfacePtr<IGeometry> geometry(db, page, UseDefaultIID());
	InterfacePtr<IHierarchy> hierarchy(db, page, UseDefaultIID());
	if (geometry == nil || hierarchy == nil)
		return round;
	box = KESPageRaster::PageInSpread(geometry);
	const Edges set = Set(db, page);
	if (set.None())
		return round;
	// (a page that was turned has its bleed turned with it)
	const PMRect out = KESPageRaster::PageInSpread(geometry, &set);
	round.fLeft = AtLeastNone(box.Left() - out.Left());
	round.fTop = AtLeastNone(box.Top() - out.Top());
	round.fRight = AtLeastNone(out.Right() - box.Right());
	round.fBottom = AtLeastNone(out.Bottom() - box.Bottom());
	InterfacePtr<ISpread> spread(db, hierarchy->GetSpreadUID(), UseDefaultIID());
	for (int32 i = 0; spread != nil && i < spread->GetNumPages(); ++i)
	{
		const UID next = spread->GetNthPageUID(i);
		InterfacePtr<IGeometry> itsGeometry(db, next, UseDefaultIID());
		if (next == page || itsGeometry == nil)
			continue;
		const PMRect its = KESPageRaster::PageInSpread(itsGeometry);
		const bool level = (its.Top() < box.Bottom() && box.Top() < its.Bottom());
		const bool above = (its.Left() < box.Right() && box.Left() < its.Right());
		if (level && its.Right() <= box.Left() + kTouching)
			round.fLeft = std::min(round.fLeft, AtLeastNone(box.Left() - its.Right()));
		if (level && its.Left() >= box.Right() - kTouching)
			round.fRight = std::min(round.fRight, AtLeastNone(its.Left() - box.Right()));
		if (above && its.Bottom() <= box.Top() + kTouching)
			round.fTop = std::min(round.fTop, AtLeastNone(box.Top() - its.Bottom()));
		if (above && its.Top() >= box.Bottom() - kTouching)
			round.fBottom = std::min(round.fBottom, AtLeastNone(its.Top() - box.Bottom()));
	}
	return round;
}

// End, KESPageBleed.cpp.
