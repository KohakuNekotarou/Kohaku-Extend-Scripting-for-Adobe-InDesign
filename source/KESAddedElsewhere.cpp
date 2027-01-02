//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (model half): an item added to one page of a spread that stands on another,
//  and a parent's item that override() put off its parent's place.
//  What and why: KESAddedElsewhere.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IDataBase.h"
#include "IDocument.h"
#include "IHierarchy.h"
#include "ILayoutUtils.h"			// GetOwnerPageUID - the page an item stands on
#include "IMasterPage.h"
#include "IPageList.h"
#include "IRulerCoordinatePrefs.h"
#include "IScript.h"
#include "ISpread.h"

#include "PMMatrix.h"
#include "PMString.h"
#include "Utils.h"

#include "KESAddedElsewhere.h"

#include <cmath>

namespace
{
KESAddedElsewhere::Since* gSince = nil;

/** "page 3"; a parent's: "its parent spread's page 2". */
std::string Named(IDataBase* db, ISpread* spread, UID page)
{
	InterfacePtr<IPageList> pages(db, db->GetRootUID(), UseDefaultIID());
	if (pages != nil && pages->GetPageIndex(page) >= 0)
	{
		PMString name;
		pages->GetPageString(page, &name, kFalse, kFalse);
		name.SetTranslatable(kFalse);
		return "page " + name.GetUTF8String();
	}
	return "its parent spread's page " + std::to_string(spread->GetPageIndex(page) + 1);
}

/** Points to two decimals, without the zeros at their end: "55.28", "-0.5", "0". */
std::string Points(const PMReal& value)
{
	const long long hundredths = std::llround(::ToDouble(value) * 100);
	const long long size = hundredths < 0 ? -hundredths : hundredths;
	std::string out = (hundredths < 0 ? "-" : "") + std::to_string(size / 100);
	if (size % 100 != 0)
	{
		out += (size % 100 < 10 ? ".0" : ".") + std::to_string(size % 100);
		if (out.back() == '0')
			out.pop_back();
	}
	return out;
}
}	// anonymous namespace


bool KESAddedElsewhere::Counting()
{
	return gSince != nil;
}

void KESAddedElsewhere::Added(IScript* page, IScript* item)
{
	InterfacePtr<IHierarchy> placed(item, UseDefaultIID());
	InterfacePtr<IHierarchy> asked(page, UseDefaultIID());
	Utils<ILayoutUtils> layout;
	if (gSince == nil || placed == nil || asked == nil || !layout.Exists())
		return;
	IDataBase* const db = ::GetDataBase(page);
	const UID wanted = ::GetUID(page), stands = layout->GetOwnerPageUID(placed);
	if (db == nil || stands == wanted || stands == kInvalidUID)
		return;
	InterfacePtr<IDocument> document(db, db->GetRootUID(), UseDefaultIID());
	InterfacePtr<IRulerCoordinatePrefs> rulers((document != nil) ? document->GetDocWorkSpace() : UIDRef(nil, kInvalidUID), UseDefaultIID());
	InterfacePtr<ISpread> spread(db, asked->GetSpreadUID(), UseDefaultIID());
	// (Beside every page, the owner is the spread: an item meant for the pasteboard.)
	if (rulers == nil || rulers->GetRulerPerPage() == IRulerCoordinatePrefs::kRulerPerPage || spread == nil || spread->GetPageIndex(stands) < 0)
		return;
	if (gSince->fCount++ == 0)
		gSince->fFirst = "id " + std::to_string(::GetUID(item).Get()) + ", added to " + Named(db, spread, wanted) + ", stands on " + Named(db, spread, stands);
}

void KESAddedElsewhere::Overridden(IScript* page, IScript* item)
{
	InterfacePtr<IMasterPage> drawn(page, UseDefaultIID());
	InterfacePtr<IHierarchy> asked(page, UseDefaultIID());
	IDataBase* const db = ::GetDataBase(page);
	if (gSince == nil || drawn == nil || asked == nil || db == nil)
		return;
	PMMatrix shift;
	drawn->GetMasterPageTransform(&shift);
	const PMReal across = shift.GetXTranslation(), down = shift.GetYTranslation();
	if (std::fabs(::ToDouble(across)) < 0.01 && std::fabs(::ToDouble(down)) < 0.01)
		return;
	InterfacePtr<ISpread> spread(db, asked->GetSpreadUID(), UseDefaultIID());
	if (spread != nil && gSince->fShifted++ == 0)
		gSince->fFirstShifted = "id " + std::to_string(::GetUID(item).Get()) + " on " + Named(db, spread, ::GetUID(page)) + ", by " + Points(-across) + " pt across, "
							  + Points(-down) + " pt down";
}

KESAddedElsewhere::Since::Since() : fOuter(gSince), fCount(0), fShifted(0)
{
	gSince = this;
}

KESAddedElsewhere::Since::~Since()
{
	gSince = fOuter;
}

size_t KESAddedElsewhere::Since::Count() const
{
	return fCount;
}

std::string KESAddedElsewhere::Since::First() const
{
	return fFirst;
}

size_t KESAddedElsewhere::Since::Shifted() const
{
	return fShifted;
}

std::string KESAddedElsewhere::Since::FirstShifted() const
{
	return fFirstShifted;
}

// End, KESAddedElsewhere.cpp.
