//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - where page items stand, asked of many at once. KESSpatial.h says what and why.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IAnchoredObjectData.h"		// whether an item in the text has a place of its own, away from its line
#include "IDocument.h"
#include "IGeometry.h"
#include "IGeometryFacade.h"			// GetItemBounds - the box of an item that holds no path of its own
#include "IGraphicAttributeUtils.h"		// stroke weight, alignment, colour
#include "IGraphicFrameData.h"			// GetTextContentUID - a frame that holds text
#include "IGraphicStyleDescriptor.h"
#include "IHierarchy.h"
#include "ILayoutUtils.h"				// PageType
#include "ILayerList.h"				// which of two layers lies in front
#include "ILink.h"
#include "ILinkManager.h"				// QueryLinksByObjectUID - what kind of file a picture is
#include "ILinkResource.h"
#include "IPageItemTypeUtils.h"			// IsGroup - the one item whose items are asked of
#include "IPageItemVisibilityFacade.h"
#include "IMasterOverrideList.h"		// a parent's item a page has its own of, or has taken away
#include "IMasterPage.h"				// which parent a page shows
#include "IMasterSpreadList.h"			// a document's parent spreads - kesItemsLeaving asks them too
#include "IMultiColumnTextFrame.h"		// the text a frame shows, for what is anchored in it
#include "IPageList.h"
#include "IPageSetupPrefs.h"			// the document's bleed and slug
#include "IPathGeometry.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ISpread.h"
#include "ISpreadLayer.h"				// a guide layer's items are no things
#include "ISpreadList.h"
#include "ISwatchUtils.h"				// GetNoneSwatchUID - a stroke of None reaches nowhere
#include "ITextModel.h"
#include "ITextUtils.h"					// CollectOwnedItems
#include "IXPAttributeFacade.h"			// an item's opacity and blend mode
#include "GraphicStylesID.h"			// IID_IGRAPHICSTYLE_DESCRIPTOR
#include "GraphicTypes.h"				// kStrokeAlignCenter / Inside / Outside
#include "PersistUtils.h"				// ::GetUIDRef
#include "PMPathPoint.h"
#include "ScriptData.h"
#include "ScriptingID.h"				// kInvalidParameterError
#include "SplineID.h"					// kSplineItemBoss - the only class whose stroke is read (KESGeometry says why)
#include "SpreadID.h"					// IID_IPAGEPREFERENCES
#include "TextID.h"						// kInlineBoss
#include "TransformUtils.h"				// InnerToPasteboardMatrix
#include "Utils.h"

#include "KESCaret.h"					// LinesIn - where a frame's lines stand
#include "KESItemSize.h"				// ComposeAnchor - an anchored item's text composed before its place is read
#include "KESOverWords.h"
#include "KESScriptingDefs.h"
#include "KESRust.h"
#include "KESSpatial.h"
#include "KESPlainText.h"
#include "kid/kid_spatial.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <vector>

namespace
{
	const size_t kMostRows = 20000;			// as document.kesQuery: ExtendScript is slow past it
	const double kCurveTolerance = 0.05;	// points a curve's straight pieces may leave it

	/** A coordinate rounded to a millionth of a point. WHY (measured 2026-11-28, using it): two frames made to meet - one
		at 230 mm of the left page, one at 20 mm of the right - stood 0.00000000018 pt into each other, what the arithmetic
		of millimetres to points leaves, and a touch was answered as an overlap. Rounded, they meet again. */
	double Snap(double v)
	{
		return std::round(v * 1000000.0) / 1000000.0;
	}

	/** How a question is judged (the header). */
	struct Judged
	{
		bool	fByShape;
		bool	fStroke;
		bool	fTouch;
		bool	fSnap;		// places rounded (Snap) - not where a distance is handed back: 10 mm read 9.99999975
		Judged() : fByShape(true), fStroke(true), fTouch(false), fSnap(true) {}
	};

	/** One item that holds a path, as it stands on its spread - pasteboard points. */
	struct Thing
	{
		UID						fUID;
		double					fLeft, fTop, fRight, fBottom;
		std::vector<uint32_t>	fPointCounts;		// one for every path of it
		std::vector<uint8_t>	fClosed;
		std::vector<double>		fPoints;			// six a point: left handle, anchor, right handle
		double					fReach;				// how far its stroke reaches outside its path
		Thing() : fUID(kInvalidUID), fLeft(0), fTop(0), fRight(0), fBottom(0), fReach(0) {}
	};

	/** A thing's box, rounded when the question rounds (Judged::fSnap). */
	void PutBox(Thing& out, const PMRect& box, const Judged& how)
	{
		out.fLeft = how.fSnap ? Snap(::ToDouble(box.Left())) : ::ToDouble(box.Left());
		out.fTop = how.fSnap ? Snap(::ToDouble(box.Top())) : ::ToDouble(box.Top());
		out.fRight = how.fSnap ? Snap(::ToDouble(box.Right())) : ::ToDouble(box.Right());
		out.fBottom = how.fSnap ? Snap(::ToDouble(box.Bottom())) : ::ToDouble(box.Bottom());
	}

	/** The item as a thing; false for one that holds no path (a group, a guide). */
	bool ReadThing(IDataBase* db, UID uid, const Judged& how, Thing& out)
	{
		InterfacePtr<IPathGeometry> path(db, uid, UseDefaultIID());
		InterfacePtr<IGeometry> geometry(db, uid, UseDefaultIID());
		// (a group has a path geometry too, with no path in it - KESGeometry's ShapesOf)
		if (path == nil || geometry == nil || path->GetNumPaths() <= 0)
			return false;
		const PMMatrix m = ::InnerToPasteboardMatrix(geometry);
		out.fUID = uid;
		PutBox(out, how.fStroke ? geometry->GetStrokeBoundingBox(m) : geometry->GetPathBoundingBox(m), how);
		if (!how.fByShape)
			return true;

		bool anyOpen = false;
		for (int32 p = 0; p < path->GetNumPaths(); ++p)
		{
			PMPathPointList list;
			path->GetNthPath(p, list);
			const size_t n = list.size();
			if (n == 0)
				continue;
			const bool closed = path->IsPathClosed(p) != kFalse;
			anyOpen = anyOpen || !closed;
			out.fPointCounts.push_back(static_cast<uint32_t>(n));
			out.fClosed.push_back(closed ? 1 : 0);
			for (size_t j = 0; j < n; ++j)
			{
				PMPoint three[3] = { list[j].GetLeftDirPoint(), list[j].GetAnchorPoint(), list[j].GetRightDirPoint() };
				for (int k = 0; k < 3; ++k)
				{
					m.Transform(&three[k]);
					out.fPoints.push_back(Snap(::ToDouble(three[k].X())));
					out.fPoints.push_back(Snap(::ToDouble(three[k].Y())));
				}
			}
		}
		if (!how.fStroke || db->GetClass(uid) != kSplineItemBoss)
			return true;
		InterfacePtr<IGraphicStyleDescriptor> style(db, uid, IID_IGRAPHICSTYLE_DESCRIPTOR);
		Utils<IGraphicAttributeUtils> attributes;
		Utils<ISwatchUtils> swatches;
		if (style == nil || !attributes.Exists() || !swatches.Exists())
			return true;
		PMReal weight = 0;
		UID swatch = kInvalidUID;
		if (attributes->GetStrokeWeight(weight, style) != kSuccess || attributes->GetStrokeRenderingUID(swatch, style) != kSuccess
			|| swatch == kInvalidUID || swatch == swatches->GetNoneSwatchUID(db) || weight <= 0)
			return true;
		int32 alignment = kStrokeAlignCenter;
		attributes->GetStrokeAlignment(alignment, style);
		// An open path's stroke is centred whatever the alignment says (KESGeometry's InStroke).
		const double part = (alignment == kStrokeAlignCenter || anyOpen) ? 0.5 : (alignment == kStrokeAlignOutside ? 1.0 : 0.0);
		// The weight is the item's own; on the spread it is as wide as the item is scaled.
		PMPoint o(0, 0), x(1, 0), y(0, 1);
		m.Transform(&o);
		m.Transform(&x);
		m.Transform(&y);
		const double sx = std::hypot(::ToDouble(x.X() - o.X()), ::ToDouble(x.Y() - o.Y()));
		const double sy = std::hypot(::ToDouble(y.X() - o.X()), ::ToDouble(y.Y() - o.Y()));
		out.fReach = ::ToDouble(weight) * part * std::sqrt(sx * sy);
		return true;
	}

	/** The things under an item: itself when it holds a path; a group's are those of its items. ANY OTHER ITEM THAT
		HOLDS ITEMS - a button, a multi-state object, a form field - IS ONE THING, by its own box (the geometry
		facade's, with its stroke or its path's): it is what a person selects, and what its states hold stands in one
		place by design - looked into, a button's states were answered as standing in the same place and as
		overlapping one another (another plug-in measured it and counts such an item as one; so does this). Asked
		by shape, it is its box: it holds no path. */
	void ThingsUnder(IDataBase* db, UID uid, const Judged& how, std::vector<Thing>& out, int depth)
	{
		Thing thing;
		if (ReadThing(db, uid, how, thing))
		{
			out.push_back(thing);
			return;
		}
		InterfacePtr<IHierarchy> hierarchy(db, uid, UseDefaultIID());
		if (hierarchy == nil || depth > 32)
			return;
		if (Utils<IPageItemTypeUtils>()->IsGroup(UIDRef(db, uid)) != kTrue)
		{
			InterfacePtr<IGeometry> geometry(db, uid, UseDefaultIID());
			if (geometry == nil || hierarchy->GetChildCount() <= 0)
				return;
			thing.fUID = uid;
			const PMRect box = Utils<Facade::IGeometryFacade>()->GetItemBounds(UIDRef(db, uid),
				Transform::PasteboardCoordinates(),
				how.fStroke ? Geometry::OuterStrokeBounds() : Geometry::PathBounds());
			PutBox(thing, box, how);
			out.push_back(thing);
			return;
		}
		for (int32 i = 0; i < hierarchy->GetChildCount(); ++i)
			ThingsUnder(db, hierarchy->GetChildUID(i), how, out, depth + 1);
	}

	/** Every thing of a spread: the items of its layers, the pages layer and the guide layers left out. */
	void ThingsOfSpread(IDataBase* db, UID spreadUID, const Judged& how, std::vector<Thing>& out)
	{
		InterfacePtr<ISpread> spread(db, spreadUID, UseDefaultIID());
		InterfacePtr<IHierarchy> spreadH(spread, UseDefaultIID());
		if (spread == nil || spreadH == nil)
			return;
		InterfacePtr<IHierarchy> pagesLayer(spread->QueryPagesLayer());
		const UID pagesUID = (pagesLayer != nil) ? ::GetUID(pagesLayer) : kInvalidUID;
		for (int32 L = 0; L < spreadH->GetChildCount(); ++L)
		{
			const UID layerUID = spreadH->GetChildUID(L);
			if (layerUID == pagesUID)
				continue;
			InterfacePtr<ISpreadLayer> spreadLayer(db, layerUID, UseDefaultIID());
			if (spreadLayer == nil || spreadLayer->GetIsGuideLayer())
				continue;
			InterfacePtr<IHierarchy> layer(spreadLayer, UseDefaultIID());
			for (int32 i = 0; layer != nil && i < layer->GetChildCount(); ++i)
				ThingsUnder(db, layer->GetChildUID(i), how, out, 0);
		}
	}

	/** The spreads of a document, in order (its master spreads are not asked of a document). */
	void SpreadsOf(IDataBase* db, std::vector<UID>& into)
	{
		InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
		InterfacePtr<ISpreadList> spreads(doc, UseDefaultIID());
		for (int32 s = 0; spreads != nil && s < spreads->GetSpreadCount(); ++s)
			into.push_back(spreads->GetNthSpreadUID(s));
	}

	/** The things as the Rust side takes them (kid_spatial.h's KidThings): the arrays live here as long as the record. */
	class Packed
	{
	public:
		Packed(const std::vector<Thing>& things, bool shapes)
		{
			fRects.reserve(things.size() * 4);
			for (size_t i = 0; i < things.size(); ++i)
			{
				const Thing& t = things[i];
				fRects.push_back(t.fLeft);
				fRects.push_back(t.fTop);
				fRects.push_back(t.fRight);
				fRects.push_back(t.fBottom);
				if (!shapes)
					continue;
				fOutlineCounts.push_back(static_cast<uint32_t>(t.fPointCounts.size()));
				fPointCounts.insert(fPointCounts.end(), t.fPointCounts.begin(), t.fPointCounts.end());
				fClosed.insert(fClosed.end(), t.fClosed.begin(), t.fClosed.end());
				fPoints.insert(fPoints.end(), t.fPoints.begin(), t.fPoints.end());
				fReach.push_back(t.fReach);
			}
			fThings.count = things.size();
			fThings.rects = fRects.empty() ? nullptr : &fRects[0];
			fThings.outline_counts = fOutlineCounts.empty() ? nullptr : &fOutlineCounts[0];
			fThings.point_counts = fPointCounts.empty() ? nullptr : &fPointCounts[0];
			fThings.closed = fClosed.empty() ? nullptr : &fClosed[0];
			fThings.points = fPoints.empty() ? nullptr : &fPoints[0];
			fThings.reach = fReach.empty() ? nullptr : &fReach[0];
			fThings.tolerance = kCurveTolerance;
		}
		const KidThings* Get() const { return &fThings; }

	private:
		Packed(const Packed&);
		Packed& operator=(const Packed&);

		std::vector<double>		fRects, fPoints, fReach;
		std::vector<uint32_t>	fOutlineCounts, fPointCounts;
		std::vector<uint8_t>	fClosed;
		KidThings				fThings;
	};

	ScriptData ObjectOf(IDataBase* db, UID uid)
	{
		ScriptData d;
		InterfacePtr<IScript> object(UIDRef(db, uid), UseDefaultIID());
		if (object != nil)
			d.SetObject(object);
		return d;
	}

	std::string Lower(const ScriptData& d)
	{
		PMString text;
		std::string word;
		if (d.GetPMString(text) == kSuccess)
			word = text.GetUTF8String();
		return KESPlainText::Lower(word);
	}

	/** by, stroke and touch, as the header says them; left out, the defaults stand. */
	ErrorCode ReadJudged(IScriptRequestData* data, Judged& how, std::string& why)
	{
		ScriptData d;
		if (data->ExtractRequestData(p_KESSpatialBy, d) == kSuccess && d.GetType() != ScriptData::s_empty)
		{
			const std::string by = Lower(d);
			if (by == "bounds")
				how.fByShape = false;
			else if (by != "shape")
			{
				why = "by is \"shape\" (the paths themselves - the default) or \"bounds\" (the boxes that enclose them)";
				return kInvalidParameterError;
			}
		}
		bool16 flag = kFalse;
		ScriptData s;
		if (data->ExtractRequestData(p_KESSpatialStroke, s) == kSuccess && s.GetBoolean(&flag) == kSuccess)
			how.fStroke = (flag != kFalse);
		ScriptData t;
		if (data->ExtractRequestData(p_KESSpatialTouch, t) == kSuccess && t.GetBoolean(&flag) == kSuccess)
			how.fTouch = (flag != kFalse);
		return kSuccess;
	}

	/** A number argument; false when it was left out. */
	bool ReadNumber(IScriptRequestData* data, ScriptID id, double& out)
	{
		ScriptData d;
		PMReal real = 0;
		if (data->ExtractRequestData(id, d) != kSuccess || d.GetPMReal(&real) != kSuccess)
			return false;
		out = ::ToDouble(real);
		return true;
	}

	/** A length argument, in the script's units as geometricBounds is (a string such as "3mm" too), as points; false when
		it was left out. */
	bool ReadLength(IScriptRequestData* data, IScript* script, ScriptID id, double& out)
	{
		ScriptData d;
		if (data->ExtractRequestData(id, d) != kSuccess || d.GetType() == ScriptData::s_empty)
			return false;
		// (2026-12-02, the first live run) GIVEN BUT NO LENGTH - a NaN among them - is NaN, which each caller's !(x >= 0)
		//  refuses: it read as left out, and a reach of NaN went through as no limit at all.
		PMReal real = 0;
		out = (d.GetUnit(&real, ScriptData::kXCoordinate, script, data->GetRequestContext()) == kSuccess) ? ::ToDouble(real)
																										: std::numeric_limits<double>::quiet_NaN();
		return true;
	}

	/** The spreads a question is asked of: a document's, in order (its master spreads are not asked of a document) - or
		the one spread or master spread asked itself. None for anything else. */
	void SpreadsAsked(const UIDRef& target, std::vector<UID>& into)
	{
		InterfacePtr<ISpread> oneSpread(target, UseDefaultIID());
		if (oneSpread != nil)
		{
			into.push_back(target.GetUID());
			return;
		}
		InterfacePtr<IDocument> asDocument(target, UseDefaultIID());
		if (asDocument != nil)
			SpreadsOf(target.GetDataBase(), into);
	}

	std::string TooMany(size_t rows, const char* what)
	{
		std::ostringstream o;
		o << rows << " " << what << " - more than " << kMostRows << " are not handed to a script at once: ask of one item "
		  << "(pageItem.kesOverlappingItems), or of fewer";
		return o.str();
	}
}


ErrorCode KESSpatial::OverlappingItems(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	Judged how;
	const ErrorCode read = ReadJudged(data, how, why);
	if (read != kSuccess)
		return read;
	const UIDRef target = ::GetUIDRef(script);
	IDataBase* const db = target.GetDataBase();
	if (db == nil)
	{
		why = "this is of no document";
		return kFailure;
	}
	ScriptListData list;
	std::vector<UID> spreads;
	SpreadsAsked(target, spreads);
	InterfacePtr<IDocument> asDocument(target, UseDefaultIID());
	if (asDocument != nil || !spreads.empty())
	{
		for (size_t s = 0; s < spreads.size(); ++s)
		{
			std::vector<Thing> things;
			ThingsOfSpread(db, spreads[s], how, things);
			if (things.size() < 2)
				continue;
			const Packed packed(things, how.fByShape);
			KESRust::Answer answer(::kid_spatial_pairs(packed.Get(), how.fByShape ? 1 : 0, how.fTouch ? 1 : 0));
			if (!answer.Ok())
			{
				why = answer.Why();
				return kFailure;
			}
			if (list.size() + answer.Ints() / 2 > kMostRows)
			{
				why = TooMany(list.size() + answer.Ints() / 2, "pairs so far");
				return kFailure;
			}
			for (size_t i = 0; i + 1 < answer.Ints(); i += 2)
			{
				const size_t a = static_cast<size_t>(answer.Int(i)), b = static_cast<size_t>(answer.Int(i + 1));
				if (a >= things.size() || b >= things.size())
					continue;
				ScriptListData pair;
				pair.push_back(ObjectOf(db, things[a].fUID));
				pair.push_back(ObjectOf(db, things[b].fUID));
				list.push_back(ScriptData(pair));
			}
		}
		data->AppendReturnData(script, methodID, ScriptData(list));
		return kSuccess;
	}

	// A page item: what the things under it overlap among the things of its spread.
	// (2026-12-02, the first live run of the 11-30 fix) An item anchored in text is composed FIRST: just made, an inline one is
	//  on no spread at all until its text is composed - its spread was read before, and it overlapped nothing.
	KESItemSize::ComposeAnchor(target);
	InterfacePtr<IHierarchy> hierarchy(target, UseDefaultIID());
	const UID spreadUID = (hierarchy != nil) ? hierarchy->GetSpreadUID() : kInvalidUID;
	std::vector<Thing> mine, things;
	ThingsUnder(db, target.GetUID(), how, mine, 0);
	if (spreadUID != kInvalidUID)
		ThingsOfSpread(db, spreadUID, how, things);
	std::map<uint32, size_t> placeOf;
	for (size_t i = 0; i < things.size(); ++i)
		placeOf[things[i].fUID.Get()] = i;
	std::vector<size_t> minePlaces;
	for (size_t i = 0; i < mine.size(); ++i)
	{
		const std::map<uint32, size_t>::const_iterator at = placeOf.find(mine[i].fUID.Get());
		if (at != placeOf.end())
			minePlaces.push_back(at->second);
	}
	if (minePlaces.empty())
	{
		why = "this item is not one that stands on a spread by itself with a path - a rectangle, an oval, a polygon, a line, a "
			  "frame, or a group of them, is; a graphic inside its frame and an item anchored in text are not asked";
		return kInvalidParameterError;
	}
	const Packed packed(things, how.fByShape);
	std::vector<bool> found(things.size(), false);
	for (size_t i = 0; i < minePlaces.size(); ++i)
	{
		KESRust::Answer answer(::kid_spatial_touching(packed.Get(), minePlaces[i], how.fByShape ? 1 : 0, how.fTouch ? 1 : 0));
		if (!answer.Ok())
		{
			why = answer.Why();
			return kFailure;
		}
		for (size_t k = 0; k < answer.Ints(); ++k)
		{
			const size_t at = static_cast<size_t>(answer.Int(k));
			if (at < found.size())
				found[at] = true;
		}
	}
	for (size_t i = 0; i < minePlaces.size(); ++i)
		found[minePlaces[i]] = false;
	for (size_t i = 0; i < things.size(); ++i)
		if (found[i])
			list.push_back(ObjectOf(db, things[i].fUID));
	data->AppendReturnData(script, methodID, ScriptData(list));
	return kSuccess;
}


ErrorCode KESSpatial::NearestItems(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	const UIDRef target = ::GetUIDRef(script);
	IDataBase* const db = target.GetDataBase();
	// (2026-12-02, the first live run of the 11-30 fix) An item anchored in text stands where its text was last composed - and
	//  an inline one just made stands on NO spread until then: composed first, before its spread is asked (it was asked
	//  after, and the call was refused "on no spread"). As the DOM's own geometricBounds does.
	KESItemSize::ComposeAnchor(target);
	InterfacePtr<IHierarchy> hierarchy(target, UseDefaultIID());
	InterfacePtr<IGeometry> geometry(target, UseDefaultIID());
	const UID spreadUID = (hierarchy != nil) ? hierarchy->GetSpreadUID() : kInvalidUID;
	if (db == nil || geometry == nil || spreadUID == kInvalidUID)
	{
		why = "this item stands on no spread";
		return kInvalidParameterError;
	}
	double most = 1, reach = -1;
	ReadNumber(data, p_KESSpatialMost, most);
	// (!(x >= 0), not x < 0: what is no number is refused too)
	if (ReadLength(data, script, p_KESSpatialReach, reach) && !(reach >= 0))
	{
		why = "reach is a distance in the script's units, 0 or more (left out: no limit)";
		return kInvalidParameterError;
	}
	if (!(most >= 1 && most <= static_cast<double>(kMostRows)))
	{
		why = "most is how many to hand back, 1 to 20000 (left out: 1)";
		return kInvalidParameterError;
	}
	Judged how;
	how.fByShape = false;
	how.fSnap = false;
	std::vector<Thing> things, mine;
	ThingsOfSpread(db, spreadUID, how, things);
	ThingsUnder(db, target.GetUID(), how, mine, 0);
	std::vector<bool> own(things.size() + 1, false);
	for (size_t i = 0; i < things.size(); ++i)
		for (size_t k = 0; k < mine.size(); ++k)
			if (things[i].fUID == mine[k].fUID)
				own[i] = true;
	// The item itself stands last in the list, by its own box (a group has one though it is no thing): the others are
	// measured from it, and the things under it are not handed back.
	Thing self;
	// (Composed at the head of this function - an item anchored in text stands where its text was last composed.)
	const PMRect box = geometry->GetStrokeBoundingBox(::InnerToPasteboardMatrix(geometry));
	self.fUID = target.GetUID();
	self.fLeft = ::ToDouble(box.Left());
	self.fTop = ::ToDouble(box.Top());
	self.fRight = ::ToDouble(box.Right());
	self.fBottom = ::ToDouble(box.Bottom());
	const size_t selfPlace = things.size();
	things.push_back(self);
	const Packed packed(things, false);
	const size_t wanted = static_cast<size_t>(most);
	KESRust::Answer answer(::kid_spatial_nearest(packed.Get(), selfPlace, wanted + mine.size(), reach));
	if (!answer.Ok())
	{
		why = answer.Why();
		return kFailure;
	}
	ScriptListData list;
	for (size_t i = 0; i < answer.Ints() && list.size() < wanted; ++i)
	{
		const size_t at = static_cast<size_t>(answer.Int(i));
		if (at >= selfPlace || own[at])
			continue;
		ScriptListData one;
		one.push_back(ObjectOf(db, things[at].fUID));
		ScriptData distance;
		distance.SetUnit(PMReal(answer.Real(i)), ScriptData::kXCoordinate, script, data->GetRequestContext());
		one.push_back(distance);
		list.push_back(ScriptData(one));
	}
	data->AppendReturnData(script, methodID, ScriptData(list));
	return kSuccess;
}


ErrorCode KESSpatial::ItemsLeaving(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	const UIDRef target = ::GetUIDRef(script);
	IDataBase* const db = target.GetDataBase();
	InterfacePtr<IDocument> doc(db, (db != nil) ? db->GetRootUID() : kInvalidUID, UseDefaultIID());
	InterfacePtr<IPageList> pageList(doc, UseDefaultIID());
	std::vector<UID> spreads;
	SpreadsAsked(target, spreads);
	InterfacePtr<IDocument> asDocument(target, UseDefaultIID());
	if (db == nil || doc == nil || pageList == nil || (asDocument == nil && spreads.empty()))
	{
		why = "this is no document and no spread";
		return kFailure;
	}
	// A document's parent spreads are asked too, after its own (2026-12-18): an item on a parent shows on every page that uses it,
	// and a folio that landed on a parent's pasteboard was named nowhere. Its other questions stay with its own spreads.
	if (asDocument != nil)
	{
		InterfacePtr<IMasterSpreadList> masters(doc, UseDefaultIID());
		for (int32 m = 0; masters != nil && m < masters->GetMasterSpreadCount(); ++m)
			spreads.push_back(masters->GetNthMasterSpreadUID(m));
	}
	int edge = 0;		// 0 the pages, 1 with the bleed, 2 with the slug
	ScriptData e;
	if (data->ExtractRequestData(p_KESSpatialEdge, e) == kSuccess && e.GetType() != ScriptData::s_empty)
	{
		const std::string word = Lower(e);
		if (word == "bleed")
			edge = 1;
		else if (word == "slug")
			edge = 2;
		else if (word != "page")
		{
			why = "edge is \"page\" (the default), \"bleed\" or \"slug\"";
			return kInvalidParameterError;
		}
	}
	bool16 flag = kFalse;
	bool outsideToo = false;
	Judged how;
	how.fByShape = false;
	ScriptData o, s;
	if (data->ExtractRequestData(p_KESSpatialOutsideToo, o) == kSuccess && o.GetBoolean(&flag) == kSuccess)
		outsideToo = (flag != kFalse);
	if (data->ExtractRequestData(p_KESSpatialStroke, s) == kSuccess && s.GetBoolean(&flag) == kSuccess)
		how.fStroke = (flag != kFalse);

	// The document's bleed or slug: top and bottom as they are; the inside offset is kept in left, the outside in right
	// (IPageSetupPrefs.h) - "all the same" keeps the one value in top.
	double top = 0, bottom = 0, inside = 0, outside = 0;
	InterfacePtr<IPageSetupPrefs> setup(doc->GetDocWorkSpace(), IID_IPAGEPREFERENCES);
	if (edge != 0 && setup != nil)
	{
		const PMRect offsets = (edge == 1) ? setup->GetBleedBoxPref() : setup->GetSlugBoxPref();
		const bool uniform = ((edge == 1) ? setup->GetUseUniformBleed() : setup->GetUseUniformSlug()) != kFalse;
		top = ::ToDouble(offsets.Top());
		bottom = uniform ? top : ::ToDouble(offsets.Bottom());
		inside = uniform ? top : ::ToDouble(offsets.Left());
		outside = uniform ? top : ::ToDouble(offsets.Right());
	}

	ScriptListData list;
	for (size_t sp = 0; sp < spreads.size(); ++sp)
	{
		InterfacePtr<ISpread> spread(db, spreads[sp], UseDefaultIID());
		const int32 pages = (spread != nil) ? spread->GetNumPages() : 0;
		if (pages <= 0)
			continue;
		// The box that encloses the spread's pages, and the pages at its two ends: a left page's outside is its left
		// edge, a right page's its right; the edge at the spine has the inside offset.
		double l = 0, t = 0, r = 0, b = 0;
		UID leftmost = kInvalidUID, rightmost = kInvalidUID;
		bool any = false;
		for (int32 p = 0; p < pages; ++p)
		{
			InterfacePtr<IGeometry> page(spread->QueryNthPage(p));
			if (page == nil)
				continue;
			const PMRect box = page->GetStrokeBoundingBox(::InnerToPasteboardMatrix(page));
			const double pl = ::ToDouble(box.Left()), pt = ::ToDouble(box.Top()), pr = ::ToDouble(box.Right()), pb = ::ToDouble(box.Bottom());
			if (!any || pl < l)
			{
				l = pl;
				leftmost = ::GetUID(page);
			}
			if (!any || pr > r)
			{
				r = pr;
				rightmost = ::GetUID(page);
			}
			t = any ? (std::min)(t, pt) : pt;
			b = any ? (std::max)(b, pb) : pb;
			any = true;
		}
		if (!any)
			continue;
		const double leftOffset = (pageList->GetPageType(leftmost) == kLeftPage) ? outside : inside;
		const double rightOffset = (pageList->GetPageType(rightmost) == kLeftPage) ? inside : outside;
		const double boundary[4] = { Snap(l - leftOffset), Snap(t - top), Snap(r + rightOffset), Snap(b + bottom) };

		std::vector<Thing> things;
		ThingsOfSpread(db, spreads[sp], how, things);
		if (things.empty())
			continue;
		const Packed packed(things, false);
		KESRust::Answer answer(::kid_spatial_leaving(packed.Get(), boundary, outsideToo ? 1 : 0));
		if (!answer.Ok())
		{
			why = answer.Why();
			return kFailure;
		}
		if (list.size() + answer.Ints() > kMostRows)
		{
			why = TooMany(list.size() + answer.Ints(), "items so far");
			return kFailure;
		}
		for (size_t i = 0; i < answer.Ints(); ++i)
		{
			const size_t at = static_cast<size_t>(answer.Int(i));
			if (at < things.size())
				list.push_back(ObjectOf(db, things[at].fUID));
		}
	}
	data->AppendReturnData(script, methodID, ScriptData(list));
	return kSuccess;
}


ErrorCode KESSpatial::DuplicateItems(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	const UIDRef target = ::GetUIDRef(script);
	IDataBase* const db = target.GetDataBase();
	std::vector<UID> spreads;
	SpreadsAsked(target, spreads);
	InterfacePtr<IDocument> asDocument(target, UseDefaultIID());
	if (db == nil || (asDocument == nil && spreads.empty()))
	{
		why = "this is no document and no spread";
		return kFailure;
	}
	double tolerance = 0.01;
	// AT MOST THE LARGEST PAGE (2026-12-11, a review): 1e308 was taken, and every item a duplicate of every other.
	if (ReadLength(data, script, p_KESSpatialTolerance, tolerance) && !(tolerance >= 0 && tolerance <= 15552))
	{
		why = "tolerance is how far a side may differ, in the script's units, from 0 to 15552 pt - the largest page (left out: a "
			  "hundredth of a point)";
		return kInvalidParameterError;
	}
	Judged how;
	how.fByShape = false;
	how.fStroke = false;		// the path's box: two copies with different strokes stand in the same place
	ScriptListData list;
	for (size_t sp = 0; sp < spreads.size(); ++sp)
	{
		std::vector<Thing> things;
		ThingsOfSpread(db, spreads[sp], how, things);
		if (things.size() < 2)
			continue;
		const Packed packed(things, false);
		KESRust::Answer answer(::kid_spatial_duplicates(packed.Get(), tolerance));
		if (!answer.Ok())
		{
			why = answer.Why();
			return kFailure;
		}
		size_t at = 0;
		while (at < answer.Ints())
		{
			const size_t count = static_cast<size_t>(answer.Int(at++));
			ScriptListData group;
			for (size_t k = 0; k < count && at < answer.Ints(); ++k, ++at)
			{
				const size_t place = static_cast<size_t>(answer.Int(at));
				if (place < things.size())
					group.push_back(ObjectOf(db, things[place].fUID));
			}
			if (group.size() >= 2)
				list.push_back(ScriptData(group));
		}
		if (list.size() > kMostRows)
		{
			why = TooMany(list.size(), "groups so far");
			return kFailure;
		}
	}
	data->AppendReturnData(script, methodID, ScriptData(list));
	return kSuccess;
}


namespace
{
	/** What an item is to the words of others: something that hides them, words itself, both - or neither. */
	struct Drawn
	{
		bool	fGround;
		bool	fText;
		bool	fLine;		///< an open path with a stroke: it crosses out what it runs through
		Drawn() : fGround(false), fText(false), fLine(false) {}
	};

	/** A placed JPEG: the one kind of picture that is solid all over (a PNG, a PSD or a PDF can be seen through). */
	bool IsJpeg(IDataBase* db, UID graphic)
	{
		InterfacePtr<ILinkManager> links(db, db->GetRootUID(), UseDefaultIID());
		UIDList found(db);						// (never UIDList(): Append to a default one is dropped)
		if (links == nil || links->QueryLinksByObjectUID(graphic, found) == 0 || found.Length() == 0)
			return false;
		InterfacePtr<ILink> link(db, found.At(0), UseDefaultIID());
		InterfacePtr<ILinkResource> resource(db, (link != nil) ? link->GetResource() : kInvalidUID, UseDefaultIID());
		return resource != nil && resource->GetFormatType() == "JPEG";
	}

	/** @param hangs the item is anchored in a text: what holds it there has no parent, so that no layer is found from it - it is the text's. */
	Drawn DrawnOf(IDataBase* db, UID uid, bool hangs = false)
	{
		Drawn out;
		// (a shape alone: the transparency facade is no door to ask every object at)
		if (db->GetClass(uid) != kSplineItemBoss)
			return out;
		const UIDRef ref(db, uid);
		InterfacePtr<IGraphicStyleDescriptor> style(ref, IID_IGRAPHICSTYLE_DESCRIPTOR);
		InterfacePtr<IHierarchy> hierarchy(ref, UseDefaultIID());
		InterfacePtr<IGraphicFrameData> frame(ref, UseDefaultIID());
		Utils<IGraphicAttributeUtils> attributes;
		Utils<ISwatchUtils> swatches;
		Utils<IXPAttributeFacade> transparency;
		Utils<Facade::IPageItemVisibilityFacade> visibility;
		if (style == nil || hierarchy == nil || frame == nil || !attributes.Exists() || !swatches.Exists() || !transparency.Exists() || !visibility.Exists())
			return out;
		InterfacePtr<ISpreadLayer> layer(db, hierarchy->GetLayerUID(), UseDefaultIID());
		bool16 silent = kFalse;
		if ((!hangs && (layer == nil || !layer->IsVisible() || !layer->IsPrintable())) || visibility->IsHidden(ref)
			|| (attributes->GetNonPrint(silent, style) == kSuccess && silent))
			return out;
		out.fText = frame->GetTextContentUID() != kInvalidUID;

		UID fill = kInvalidUID;
		const bool paints = (!out.fText && hierarchy->GetChildCount() == 1 && IsJpeg(db, hierarchy->GetChildUID(0)))
			|| (attributes->GetFillRenderingUID(fill, style) == kSuccess && fill != kInvalidUID && fill != swatches->GetNoneSwatchUID(db));
		if (paints)
		{
			K2Vector<PMReal> opacity;
			K2Vector<int32> blend;
			const bool through = (transparency->GetOpacity(UIDList(ref), opacity) == kSuccess && opacity.size() == 1 && opacity[0] < 100)
				|| (transparency->GetBlendMode(UIDList(ref), blend) == kSuccess && blend.size() == 1 && blend[0] != kPMBlendNormal);
			// (paint that overprints lets the words under it through: a varnish on a badge)
			bool16 over = kFalse;
			const bool overprints = fill != kInvalidUID && attributes->GetOverprintFill(over, style) == kSuccess && over;
			out.fGround = !through && !overprints;
		}
		InterfacePtr<IPathGeometry> path(ref, UseDefaultIID());
		UID stroke = kInvalidUID;
		PMReal weight = 0;
		out.fLine = !out.fGround && !out.fText && path != nil && path->GetNumPaths() == 1 && !path->IsPathClosed(0)
			&& attributes->GetStrokeWeight(weight, style) == kSuccess && weight > 0
			&& attributes->GetStrokeRenderingUID(stroke, style) == kSuccess && stroke != kInvalidUID && stroke != swatches->GetNoneSwatchUID(db);
		return out;
	}

	/** The lines of a frame as things, each less the fifth at its top and at its bottom: a caret is as tall as the line's leading,
		and what takes in the room between two lines hides no letter. */
	std::vector<Thing> LinesAsThings(IDataBase* db, UID frame)
	{
		const double kRoom = 0.2;
		std::vector<KESCaret::LineCorners> lines;
		KESCaret::LinesIn(db, frame, lines);
		std::vector<Thing> out;
		for (size_t i = 0; i < lines.size(); ++i)
		{
			const double* const at = lines[i].fAt;
			if (std::hypot(at[6] - at[0], at[7] - at[1]) < 0.5)
				continue;		// an empty line
			Thing t;
			for (int c = 0; c < 4; ++c)
			{
				const int other = (c < 2) ? 1 - c : 5 - c;		// the other end of the same caret: 0 and 1, 2 and 3
				for (int handle = 0; handle < 3; ++handle)
					for (int axis = 0; axis < 2; ++axis)
						t.fPoints.push_back(at[c * 2 + axis] + (at[other * 2 + axis] - at[c * 2 + axis]) * kRoom);
			}
			t.fPointCounts.push_back(4);
			t.fClosed.push_back(1);
			t.fLeft = t.fRight = t.fPoints[0];
			t.fTop = t.fBottom = t.fPoints[1];
			for (size_t p = 0; p + 1 < t.fPoints.size(); p += 2)
			{
				t.fLeft = std::min(t.fLeft, t.fPoints[p]);
				t.fRight = std::max(t.fRight, t.fPoints[p]);
				t.fTop = std::min(t.fTop, t.fPoints[p + 1]);
				t.fBottom = std::max(t.fBottom, t.fPoints[p + 1]);
			}
			out.push_back(t);
		}
		return out;
	}

	/** The things anchored in the words a frame shows that have a place of their own - not in the line, nor above it: a quote set in the middle
		of the page, whose anchor stands below it, lies over the lines before the anchor, which do not wrap round it. */
	void HungFrom(IDataBase* db, UID frame, const Judged& how, std::vector<Thing>& out)
	{
		InterfacePtr<IGraphicFrameData> data(db, frame, UseDefaultIID());
		InterfacePtr<IMultiColumnTextFrame> text(data != nil ? data->QueryMCTextFrame() : nil);
		InterfacePtr<ITextModel> model(text != nil ? text->QueryTextModel() : nil);
		Utils<ITextUtils> utils;
		if (model == nil || !utils.Exists() || text->TextSpan() <= 0)
			return;
		OwnedItemDataList owned;
		utils->CollectOwnedItems(model, text->TextStart(), text->TextSpan(), &owned, kFalse);
		for (size_t i = 0; i < owned.size(); ++i)
		{
			if (owned[i].fClassID != kInlineBoss)
				continue;
			InterfacePtr<IAnchoredObjectData> anchored(db, owned[i].fUID, UseDefaultIID());
			InterfacePtr<IHierarchy> holder(db, owned[i].fUID, UseDefaultIID());
			if (anchored != nil && anchored->GetPosition() == IAnchoredObjectData::kAnchoredObject && holder != nil && holder->GetChildCount() > 0)
				ThingsUnder(db, holder->GetChildUID(0), how, out, 0);
		}
	}

	/** How many of `lines` one of `above` meets. */
	int32 Reached(const std::vector<Thing>& above, const std::vector<Thing>& lines)
	{
		std::vector<Thing> all(above);
		all.insert(all.end(), lines.begin(), lines.end());
		const Packed packed(all, true);
		KESRust::Answer answer(::kid_spatial_pairs(packed.Get(), 1, 0));
		std::set<size_t> met;
		for (size_t i = 0; answer.Ok() && i + 1 < answer.Ints(); i += 2)
			if (static_cast<size_t>(answer.Int(i)) < above.size() && static_cast<size_t>(answer.Int(i + 1)) >= above.size())
				met.insert(static_cast<size_t>(answer.Int(i + 1)));
		return static_cast<int32>(met.size());
	}

	/** The words of a parent page: each text frame that has any, and where its lines stand on the parent. */
	typedef std::vector<std::pair<UID, std::vector<Thing> > > ParentWords;

	const ParentWords& WordsOfParent(IDataBase* db, UID parentPage, std::map<uint32, ParentWords>& known)
	{
		const std::map<uint32, ParentWords>::iterator had = known.find(parentPage.Get());
		if (had != known.end())
			return had->second;
		ParentWords& out = known[parentPage.Get()];
		InterfacePtr<IHierarchy> hierarchy(db, parentPage, UseDefaultIID());
		Utils<ILayoutUtils> layout;
		if (hierarchy == nil || !layout.Exists())
			return out;
		Judged byBox;
		byBox.fByShape = false;
		std::vector<Thing> things;
		ThingsOfSpread(db, hierarchy->GetSpreadUID(), byBox, things);
		for (size_t i = 0; i < things.size(); ++i)
		{
			InterfacePtr<IHierarchy> item(db, things[i].fUID, UseDefaultIID());
			if (item == nil || layout->GetOwnerPageUID(item) != parentPage || !DrawnOf(db, things[i].fUID).fText)
				continue;
			const std::vector<Thing> lines = LinesAsThings(db, things[i].fUID);
			if (!lines.empty())
				out.push_back(std::make_pair(things[i].fUID, lines));
		}
		return out;
	}

	/** Whether a parent's item is not shown by `page`: the page - or a parent between them - has its own of it, or took it away. */
	bool OverriddenOn(IDataBase* db, UID page, UID item)
	{
		InterfacePtr<IMasterOverrideList> own(db, page, UseDefaultIID());
		if (own != nil && own->HasOverrides(item))
			return true;
		InterfacePtr<IHierarchy> hierarchy(db, page, UseDefaultIID());
		InterfacePtr<IMasterOverrideList> spread(db, hierarchy != nil ? hierarchy->GetSpreadUID() : kInvalidUID, UseDefaultIID());
		Utils<ILayoutUtils> layout;
		for (int32 n = 0; spread != nil && layout.Exists() && n < spread->GetOverrideIndexCount(item); ++n)
		{
			const UID replacing = spread->GetOverride(spread->GetNthOverrideIndex(item, n));
			InterfacePtr<IHierarchy> there(db, replacing, UseDefaultIID());
			if (there == nil || layout->GetOwnerPageUID(there) == page)
				return true;
		}
		return false;
	}

	int32 LayerPlace(IDataBase* db, UID item)
	{
		InterfacePtr<IHierarchy> hierarchy(db, item, UseDefaultIID());
		InterfacePtr<ISpreadLayer> layer(db, hierarchy != nil ? hierarchy->GetLayerUID() : kInvalidUID, UseDefaultIID());
		InterfacePtr<ILayerList> layers(db, db->GetRootUID(), UseDefaultIID());
		return (layer != nil && layers != nil) ? layers->GetLayerIndex(layer->GetDocLayerUID()) : 0;
	}

	/** The outermost group an item is in - itself in none. */
	UID TopOf(IDataBase* db, UID item)
	{
		UID top = item;
		for (int depth = 0; depth < 32; ++depth)
		{
			InterfacePtr<IHierarchy> hierarchy(db, top, UseDefaultIID());
			const UID parent = (hierarchy != nil) ? hierarchy->GetParentUID() : kInvalidUID;
			if (parent == kInvalidUID || Utils<IPageItemTypeUtils>()->IsGroup(UIDRef(db, parent)) != kTrue)
				break;
			top = parent;
		}
		return top;
	}

	/** A page's items over the words its parents show there - a group said as one. What a parent holds
		a page may show moved (IMasterPage's transform: a page whose size changed after its parent was made). */
	void OverParents(IDataBase* db, UID spreadUID, const std::vector<Thing>& things, std::map<uint32, ParentWords>& known, std::vector<KESOverWords::Over>& out)
	{
		InterfacePtr<ISpread> spread(db, spreadUID, UseDefaultIID());
		for (int32 p = 0; spread != nil && p < spread->GetNumPages(); ++p)
		{
			const UID page = spread->GetNthPageUID(p);
			InterfacePtr<IGeometry> here(db, page, UseDefaultIID());
			std::vector<UID> between(1, page);		// the page, then each parent on the way up
			std::vector<PMMatrix> steps;				// from each parent to what it is applied to
			for (int depth = 0; here != nil && depth < 8; ++depth)
			{
				InterfacePtr<IMasterPage> applied(db, between.back(), UseDefaultIID());
				PMMatrix moved;
				if (applied == nil || !applied->IsValid())
					break;
				applied->GetMasterPageTransform(&moved);
				steps.push_back(moved);
				InterfacePtr<ISpread> parents(db, applied->GetMasterSpreadUID(), UseDefaultIID());
				if (parents == nil || parents->GetNumPages() <= 0)
					break;
				const UID parent = parents->GetNthPageUID(std::min<int32>(applied->GetMasterSpreadPageIndex(), parents->GetNumPages() - 1));
				InterfacePtr<IGeometry> there(db, parent, UseDefaultIID());
				if (there == nil)
					break;
				PMMatrix back = ::InnerToPasteboardMatrix(there);
				back.Invert();
				const PMMatrix onto = ::InnerToPasteboardMatrix(here);
				const ParentWords& words = WordsOfParent(db, parent, known);
				for (size_t w = 0; w < words.size(); ++w)
				{
					std::vector<Thing> lines = words[w].second;
					double left = 0, top = 0, right = 0, bottom = 0;
					for (size_t l = 0; l < lines.size(); ++l)
					{
						Thing& line = lines[l];
						for (size_t c = 0; c + 1 < line.fPoints.size(); c += 2)
						{
							PMPoint at(line.fPoints[c], line.fPoints[c + 1]);
							back.Transform(&at);
							for (size_t up = steps.size(); up > 0; --up)
								steps[up - 1].Transform(&at);
							onto.Transform(&at);
							const double x = line.fPoints[c] = ::ToDouble(at.X()), y = line.fPoints[c + 1] = ::ToDouble(at.Y());
							line.fLeft = (c == 0) ? x : std::min(line.fLeft, x);
							line.fRight = (c == 0) ? x : std::max(line.fRight, x);
							line.fTop = (c == 0) ? y : std::min(line.fTop, y);
							line.fBottom = (c == 0) ? y : std::max(line.fBottom, y);
						}
						left = (l == 0) ? line.fLeft : std::min(left, line.fLeft);
						right = (l == 0) ? line.fRight : std::max(right, line.fRight);
						top = (l == 0) ? line.fTop : std::min(top, line.fTop);
						bottom = (l == 0) ? line.fBottom : std::max(bottom, line.fBottom);
					}
					int shown = -1;			// (asked once something stands there)
					std::set<uint32> said;
					for (size_t i = 0; i < things.size() && shown != 0; ++i)
					{
						const Thing& over = things[i];
						if (over.fLeft >= right || over.fRight <= left || over.fTop >= bottom || over.fBottom <= top)
							continue;
						if (shown < 0)
						{
							shown = 1;
							for (size_t b = 0; b < between.size() && shown == 1; ++b)
								shown = OverriddenOn(db, between[b], words[w].first) ? 0 : 1;
							if (shown == 0)
								break;
						}
						const Drawn drawn = DrawnOf(db, over.fUID);
						std::vector<Thing> asked;
						Thing shape;
						if (drawn.fGround || drawn.fLine)
						{
							if (ReadThing(db, over.fUID, Judged(), shape))
								asked.push_back(shape);
						}
						else if (drawn.fText)
							asked = LinesAsThings(db, over.fUID);
						const int32 reached = asked.empty() ? 0 : Reached(asked, lines);
						if (reached == 0 || LayerPlace(db, over.fUID) < LayerPlace(db, words[w].first))
							continue;
						const UID whole = TopOf(db, over.fUID);
						if (said.insert(whole.Get()).second)
							out.push_back(KESOverWords::Over{ whole, words[w].first, reached, !drawn.fGround && !drawn.fLine, page });
					}
				}
				between.push_back(parent);
			}
		}
	}
}


void KESOverWords::Read(IDataBase* db, std::vector<Over>& out)
{
	std::vector<UID> spreads;
	SpreadsOf(db, spreads);
	const size_t ofPages = spreads.size();
	std::map<uint32, ParentWords> parents;
	InterfacePtr<IMasterSpreadList> masters(db, db->GetRootUID(), UseDefaultIID());
	for (int32 m = 0; masters != nil && m < masters->GetMasterSpreadCount(); ++m)
		spreads.push_back(masters->GetNthMasterSpreadUID(m));
	for (size_t s = 0; s < spreads.size(); ++s)
	{
		// The boxes first: most items of most spreads end there.
		Judged byBox;
		byBox.fByShape = false;
		std::vector<Thing> things;			// in the order they are drawn
		ThingsOfSpread(db, spreads[s], byBox, things);
		if (s < ofPages && !things.empty())
			OverParents(db, spreads[s], things, parents, out);
		std::set<uint32> hangs;				// those anchored in the text of the thing before them
		for (size_t i = things.size(); i > 0; --i)
		{
			std::vector<Thing> hung;
			HungFrom(db, things[i - 1].fUID, byBox, hung);
			for (size_t h = 0; h < hung.size(); ++h)
				hangs.insert(hung[h].fUID.Get());
			things.insert(things.begin() + i, hung.begin(), hung.end());
		}
		if (things.size() < 2)
			continue;
		const Packed packed(things, false);
		KESRust::Answer answer(::kid_spatial_pairs(packed.Get(), 0, 0));
		std::map<size_t, Drawn> drawn;
		std::map<size_t, std::vector<Thing> > lines;
		const auto look = [&](size_t i) -> const Drawn& {
			const std::map<size_t, Drawn>::iterator had = drawn.find(i);
			return had != drawn.end() ? had->second : (drawn[i] = DrawnOf(db, things[i].fUID, hangs.count(things[i].fUID.Get()) > 0));
		};
		const auto linesOf = [&](size_t i) -> const std::vector<Thing>& {
			const std::map<size_t, std::vector<Thing> >::iterator had = lines.find(i);
			return had != lines.end() ? had->second : (lines[i] = LinesAsThings(db, things[i].fUID));
		};
		for (size_t i = 0; answer.Ok() && i + 1 < answer.Ints(); i += 2)
		{
			const size_t below = static_cast<size_t>(answer.Int(i)), above = static_cast<size_t>(answer.Int(i + 1));
			if (above >= things.size() || !look(below).fText)
				continue;
			const Drawn over = look(above);
			if ((!over.fGround && !over.fText) || linesOf(below).empty())
				continue;
			std::vector<Thing> asked;
			if (!over.fGround)
				asked = linesOf(above);
			else
			{
				Thing shape;
				if (ReadThing(db, things[above].fUID, Judged(), shape))
					asked.push_back(shape);
			}
			const int32 reached = asked.empty() ? 0 : Reached(asked, linesOf(below));
			if (reached > 0)
				out.push_back(Over{ things[above].fUID, things[below].fUID, reached, !over.fGround, kInvalidUID });
		}
	}
}

// End, KESSpatial.cpp.
