//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - edges that stop short of the bleed. KESShortBleed.h says which.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IDocument.h"
#include "IDocumentLayer.h"				// a layer that is hidden or does not print
#include "IGeometry.h"
#include "IGraphicAttributeUtils.h"		// fill, stroke, non-printing
#include "IGraphicStyleDescriptor.h"
#include "IHierarchy.h"
#include "IMasterSpread.h"
#include "IMasterSpreadList.h"
#include "IPageItemTypeUtils.h"			// IsGroup, IsGraphic
#include "IPageItemVisibilityFacade.h"
#include "IPageList.h"
#include "IPathGeometry.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ISpread.h"
#include "ISpreadLayer.h"
#include "ISpreadList.h"
#include "ISwatchUtils.h"				// [None] and [Paper]
#include "GraphicStylesID.h"			// IID_IGRAPHICSTYLE_DESCRIPTOR
#include "PersistUtils.h"
#include "PMPathPoint.h"
#include "ScriptData.h"
#include "SplineID.h"					// kSplineItemBoss
#include "TransformUtils.h"				// InnerToSpreadMatrix
#include "Utils.h"

#include "KESPageBleed.h"
#include "KESRust.h"
#include "KESScriptingDefs.h"
#include "KESShortBleed.h"
#include "kid/kid_spatial.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <vector>

namespace
{

const double kNearTrim = 3.0;		// points: an edge farther inside the page was not meant for the page's edge
const double kUsual = 8.504;		// points, 3 mm: what an edge is judged by where the document sets no bleed at all
const double kReaches = 0.05;		// points: what a bleed set in millimetres and an item placed in them may differ by
const size_t kMostRows = 20000;		// ExtendScript is slow past it

enum Sides { kLeft = 1, kTop = 2, kRight = 4, kBottom = 8, kEvery = 15 };

/** What is asked about one spread, as kid_spatial_short_bleeds takes it. */
struct Asked
{
	std::vector<UID>		fItems;
	std::vector<double>		fRects;		// four an item
	std::vector<uint8_t>	fSides;
	std::vector<double>		fPages;		// eight a page
	bool					fNoneSet = false;	// no bleed is set: judged by the usual one

	void Add(UID item, const PMRect& box, uint8_t sides)
	{
		fItems.push_back(item);
		fRects.push_back(::ToDouble(box.Left()));
		fRects.push_back(::ToDouble(box.Top()));
		fRects.push_back(::ToDouble(box.Right()));
		fRects.push_back(::ToDouble(box.Bottom()));
		fSides.push_back(sides);
	}
};

bool Along(const PMPoint& a, const PMPoint& b)
{
	const double kStraight = 0.001;		// points
	return std::fabs(::ToDouble(a.X() - b.X())) <= kStraight || std::fabs(::ToDouble(a.Y() - b.Y())) <= kStraight;
}

/** Whether something with this matrix stands straight, or on its side. */
bool Straight(const PMMatrix& m)
{
	PMPoint o(0, 0), x(100, 0), y(0, 100);
	m.Transform(&o);
	m.Transform(&x);
	m.Transform(&y);
	return Along(o, x) && Along(o, y);
}

/** Whether a path is a rectangle whose sides lie along the page's. */
bool IsBox(const PMPathPointList& points, const PMMatrix& m)
{
	if (points.size() != 4)
		return false;
	PMPoint at[4];
	for (size_t i = 0; i < 4; ++i)
	{
		if (points[i].GetLeftDirPoint() != points[i].GetAnchorPoint() || points[i].GetRightDirPoint() != points[i].GetAnchorPoint())
			return false;
		at[i] = points[i].GetAnchorPoint();
		m.Transform(&at[i]);
	}
	return Along(at[0], at[1]) && Along(at[1], at[2]) && Along(at[2], at[3]) && Along(at[3], at[0]);
}

PMRect Common(const PMRect& a, const PMRect& b)
{
	return PMRect(std::max(a.Left(), b.Left()), std::max(a.Top(), b.Top()), std::min(a.Right(), b.Right()), std::min(a.Bottom(), b.Bottom()));
}

/** What an item paints, when it paints up to a straight edge. */
void AskOfItem(IDataBase* db, UID uid, Asked& out)
{
	InterfacePtr<IPathGeometry> path(db, uid, UseDefaultIID());
	InterfacePtr<IGeometry> geometry(db, uid, UseDefaultIID());
	InterfacePtr<IGraphicStyleDescriptor> style(db, uid, IID_IGRAPHICSTYLE_DESCRIPTOR);
	Utils<IGraphicAttributeUtils> attributes;
	Utils<ISwatchUtils> swatches;
	if (path == nil || geometry == nil || style == nil || !attributes.Exists() || !swatches.Exists() || path->GetNumPaths() != 1)
		return;
	bool16 silent = kFalse;
	if (attributes->GetNonPrint(silent, style) == kSuccess && silent)
		return;
	const UID none = swatches->GetNoneSwatchUID(db), paper = swatches->GetPaperSwatchUID(db);
	const auto paints = [&](UID swatch) { return swatch != kInvalidUID && swatch != none && swatch != paper; };
	UID swatch = kInvalidUID;
	const bool filled = (attributes->GetFillRenderingUID(swatch, style) == kSuccess && paints(swatch));
	PMReal weight = 0;
	swatch = kInvalidUID;
	const bool stroked = (attributes->GetStrokeWeight(weight, style) == kSuccess && weight > 0
						  && attributes->GetStrokeRenderingUID(swatch, style) == kSuccess && paints(swatch));
	const PMMatrix m = ::InnerToSpreadMatrix(geometry);
	PMPathPointList points;
	path->GetNthPath(0, points);

	if (!path->IsPathClosed(0))
	{
		if (!stroked || points.size() != 2)
			return;
		PMPoint a = points[0].GetAnchorPoint(), b = points[1].GetAnchorPoint();
		m.Transform(&a);
		m.Transform(&b);
		if (Along(a, b))
			out.Add(uid, geometry->GetStrokeBoundingBox(m),
					(std::fabs(::ToDouble(a.X() - b.X())) > std::fabs(::ToDouble(a.Y() - b.Y()))) ? (kLeft | kRight) : (kTop | kBottom));
		return;
	}
	if (!IsBox(points, m))
		return;
	if (filled)
	{
		out.Add(uid, stroked ? geometry->GetStrokeBoundingBox(m) : geometry->GetPathBoundingBox(m), kEvery);
		return;
	}
	InterfacePtr<IHierarchy> frame(db, uid, UseDefaultIID());
	for (int32 i = 0; frame != nil && i < frame->GetChildCount(); ++i)
	{
		const UID inside = frame->GetChildUID(i);
		InterfacePtr<IGeometry> picture(db, inside, UseDefaultIID());
		if (picture == nil || !Utils<IPageItemTypeUtils>()->IsGraphic(UIDRef(db, inside)))
			continue;
		const PMMatrix its = ::InnerToSpreadMatrix(picture);
		const PMRect whole = geometry->GetPathBoundingBox(m);
		const PMRect seen = Straight(its) ? Common(whole, picture->GetStrokeBoundingBox(its)) : whole;
		if (seen.Left() < seen.Right() && seen.Top() < seen.Bottom())
			out.Add(uid, seen, kEvery);
		return;
	}
}

void AskUnder(IDataBase* db, UID uid, Asked& out, int depth)
{
	Utils<Facade::IPageItemVisibilityFacade> visibility;
	if (visibility.Exists() && !visibility->GetVisibleState(UIDRef(db, uid)))
		return;
	if (Utils<IPageItemTypeUtils>()->IsGroup(UIDRef(db, uid)) != kTrue)
	{
		if (db->GetClass(uid) == kSplineItemBoss)
			AskOfItem(db, uid, out);
		return;
	}
	InterfacePtr<IHierarchy> group(db, uid, UseDefaultIID());
	for (int32 i = 0; group != nil && depth < 32 && i < group->GetChildCount(); ++i)
		AskUnder(db, group->GetChildUID(i), out, depth + 1);
}

/** @param spineToo the spine side of a page that stands alone is asked as well: folded and not cut, and white in the bleed of a PDF of
	single pages. (Not of a parent page: what runs over its spine shows on the page beside.) */
void AskOfSpread(IDataBase* db, UID spreadUID, bool spineToo, Asked& out)
{
	InterfacePtr<ISpread> spread(db, spreadUID, UseDefaultIID());
	InterfacePtr<IHierarchy> layers(spread, UseDefaultIID());
	if (spread == nil || layers == nil)
		return;
	InterfacePtr<IMasterSpread> parent(spread, UseDefaultIID());
	const bool spineAsked = spineToo && spread->GetNumPages() == 1 && parent == nil;
	bool any = false;
	std::vector<PageType> hands;		// (kUnisexPage for one whose every side is asked)
	InterfacePtr<IPageList> pages(db, db->GetRootUID(), UseDefaultIID());
	for (int32 i = 0; i < spread->GetNumPages(); ++i)
	{
		PMRect trim;
		const UID pageUID = spread->GetNthPageUID(i);
		KESPageBleed::Edges bleed = KESPageBleed::Round(db, pageUID, trim);
		// (a page that stands alone - the first of a facing document - has a bleed set at its spine too, but nothing is trimmed there)
		const PageType hand = (pages != nil && !spineAsked) ? pages->GetPageType(pageUID) : kUnisexPage;
		if (hand == kLeftPage)
			bleed.fRight = 0;
		else if (hand == kRightPage)
			bleed.fLeft = 0;
		const double page[8] = { ::ToDouble(trim.Left()), ::ToDouble(trim.Top()), ::ToDouble(trim.Right()), ::ToDouble(trim.Bottom()),
								 bleed.fLeft, bleed.fTop, bleed.fRight, bleed.fBottom };
		out.fPages.insert(out.fPages.end(), page, page + 8);
		any = any || !bleed.None();
		hands.push_back(hand);
	}
	// NO BLEED SET IS THE GREATER FAULT (2026-12-27, a programme on its way to the printer): a cover picture that stopped at the trim
	//  had nothing said of it, for want of a bleed to be short of.
	if (!any)
	{
		out.fNoneSet = true;
		for (size_t i = 0; i < hands.size(); ++i)
			for (size_t e = 4; e < 8; ++e)
				out.fPages[i * 8 + e] = ((e == 6 && hands[i] == kLeftPage) || (e == 4 && hands[i] == kRightPage)) ? 0 : kUsual;
	}
	InterfacePtr<IHierarchy> pagesLayer(spread->QueryPagesLayer());
	const UID pagesUID = (pagesLayer != nil) ? ::GetUID(pagesLayer) : kInvalidUID;
	for (int32 l = 0; l < layers->GetChildCount(); ++l)
	{
		const UID layerUID = layers->GetChildUID(l);
		InterfacePtr<ISpreadLayer> layer(db, layerUID, UseDefaultIID());
		if (layerUID == pagesUID || layer == nil || layer->GetIsGuideLayer())
			continue;
		InterfacePtr<IDocumentLayer> itsLayer(layer->QueryDocLayer());
		if (itsLayer != nil && (!itsLayer->IsVisible() || !itsLayer->IsPrintable()))
			continue;
		InterfacePtr<IHierarchy> items(layer, UseDefaultIID());
		for (int32 i = 0; items != nil && i < items->GetChildCount(); ++i)
			AskUnder(db, items->GetChildUID(i), out, 0);
	}
}

/** The spread asked of, or a document's, its parent spreads after them. */
void SpreadsAsked(const UIDRef& target, std::vector<UID>& into)
{
	InterfacePtr<ISpread> one(target, UseDefaultIID());
	if (one != nil)
	{
		into.push_back(target.GetUID());
		return;
	}
	InterfacePtr<IDocument> doc(target, UseDefaultIID());
	InterfacePtr<ISpreadList> spreads(doc, UseDefaultIID());
	for (int32 s = 0; spreads != nil && s < spreads->GetSpreadCount(); ++s)
		into.push_back(spreads->GetNthSpreadUID(s));
	InterfacePtr<IMasterSpreadList> parents(doc, UseDefaultIID());
	for (int32 s = 0; parents != nil && s < parents->GetMasterSpreadCount(); ++s)
		into.push_back(parents->GetNthMasterSpreadUID(s));
}

}	// anonymous namespace


/* Find
*/
ErrorCode KESShortBleed::Find(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	const UIDRef target = ::GetUIDRef(script);
	IDataBase* const db = target.GetDataBase();
	std::vector<UID> spreads;
	if (db != nil)
		SpreadsAsked(target, spreads);
	if (spreads.empty())
	{
		why = "this is no document and no spread";
		return kFailure;
	}
	ScriptData too;
	bool16 flag = kFalse;
	const bool spineToo = data->ExtractRequestData(p_KESSpineToo, too) == kSuccess && too.GetBoolean(&flag) == kSuccess && flag != kFalse;
	ScriptListData list;
	for (size_t s = 0; s < spreads.size(); ++s)
	{
		Asked asked;
		AskOfSpread(db, spreads[s], spineToo, asked);
		if (asked.fItems.empty())
			continue;
		KESRust::Answer answer(::kid_spatial_short_bleeds(&asked.fRects[0], &asked.fSides[0], asked.fItems.size(), &asked.fPages[0],
														  asked.fPages.size() / 8, kNearTrim, kReaches));
		if (!answer.Ok())
		{
			why = answer.Why();
			return kFailure;
		}
		if (list.size() + answer.Ints() / 2 > kMostRows)
		{
			std::ostringstream o;
			o << "more than " << kMostRows << " edges stop short of the bleed - ask one spread at a time (spread.kesShortBleeds())";
			why = o.str();
			return kFailure;
		}
		for (size_t i = 0; i + 1 < answer.Ints(); i += 2)
		{
			const size_t at = static_cast<size_t>(answer.Int(i));
			const int64_t side = answer.Int(i + 1);
			InterfacePtr<IScript> item(db, (at < asked.fItems.size()) ? asked.fItems[at] : kInvalidUID, UseDefaultIID());
			if (item == nil)
				continue;
			const ScriptData::UnitType along = (side == kLeft || side == kRight) ? ScriptData::kXCoordinate : ScriptData::kYCoordinate;
			ScriptData object, edge, by, bleed;
			object.SetObject(item);
			PMString word((side == kLeft) ? "left" : (side == kTop) ? "top" : (side == kRight) ? "right" : "bottom", PMString::kUnknownEncoding);
			word.SetTranslatable(kFalse);
			edge.SetWideString(WideString(word));
			by.SetUnit(PMReal(answer.Real(i)), along, script, data->GetRequestContext());
			bleed.SetUnit(PMReal(asked.fNoneSet ? 0 : answer.Real(i + 1)), along, script, data->GetRequestContext());
			ScriptListData row;
			row.push_back(object);
			row.push_back(edge);
			row.push_back(by);
			row.push_back(bleed);
			list.push_back(ScriptData(row));
		}
	}
	data->AppendReturnData(script, methodID, ScriptData(list));
	return kSuccess;
}

// End, KESShortBleed.cpp.
