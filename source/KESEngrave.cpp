//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting (KES) - a picture engraved. See KESEngrave.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "ICommand.h"
#include "ICommandSequence.h"			// IAbortableCmdSeq
#include "IDataBase.h"					// SaveRestoreModifiedState - drawing leaves a clean document clean
#include "IDocumentLayer.h"				// IsLocked - nothing is made on a locked layer
#include "IGeometry.h"
#include "IGlobalRecompose.h"			// ForceRecompositionToComplete - the picture is drawn composed
#include "IGraphicAttributeUtils.h"		// the engraving's fill and stroke
#include "IHierarchy.h"
#include "IHierarchyCmdData.h"			// the engraving put just in front of the picture
#include "INewPageItemCmdData.h"		// kDefaultGraphicAttributes
#include "IPageItemName.h"				// GetPageItemName - the engraving named after its picture
#include "IPathUtils.h"					// CreateSpline
#include "IScript.h"
#include "IScriptRequestData.h"
#include "IScriptUtils.h"				// SetScriptingTag - the engraving's labels
#include "ISpreadLayer.h"				// QueryDocLayer
#include "IStringData.h"				// the name command's data
#include "ISwatchUtils.h"				// GetBlackSwatchUID, GetNoneSwatchUID
#include "CmdUtils.h"
#include "ErrorUtils.h"
#include "GenericID.h"					// kAddToHierarchyCmdBoss, kRemoveFromHierarchyCmdBoss, kSetPageItemNameCmdBoss
#include "LayerID.h"					// kSpreadLayerBoss
#include "PathTypes.h"
#include "PersistUtils.h"				// ::GetUIDRef
#include "PMMatrix.h"
#include "PMPathPoint.h"
#include "PMPoint.h"
#include "ScriptData.h"
#include "ScriptingID.h"				// kInvalidParameterError
#include "TransformUtils.h"				// InnerToPasteboardMatrix
#include "UIDList.h"
#include "Utils.h"

#include "KESCurveMath.h"
#include "KESEngrave.h"
#include "KESFormulaPath.h"			// PointsPerUnit, ReadItemPaths, WriteItemPaths, PointOf
#include "KESItemSize.h"				// ComposeAnchor, HangsInText
#include "KESPictureRaster.h"
#include "KESRustPaths.h"			// PathLists, TakePaths - paths to the Rust part and back
#include "KESScriptingDefs.h"
#include "kid/kid_engrave.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <string>
#include <vector>

namespace
{

using KESCurveMath::Knot;
using KESCurveMath::Path;
using KESCurveMath::Paths;
using KESCurveMath::Pt;

const char* const kSettingsLabel = "kesEngrave";		///< the settings the engraving was made with: it can be made again from them
const char* const kMadeLabel = "kesEngraveMade";		///< "<lines> <points>"
const size_t kMostKnots = 300000;		///< of one engraving: one that needs more is refused, naming a spacing that would do
const double kMostSide = 1600.0;		///< pixels on the picture's longer side, at the most (the Rust part reads no more)
const size_t kMostGuidePoints = 200000;	///< the guides' points, a quarter spacing apart, at the most
const int32 kMostLevels = 64;			///< how deep a picture may stand in groups and frames

PMString Untranslated(const std::string& text)
{
	PMString out;
	out.SetUTF8String(text);
	out.SetTranslatable(kFalse);
	return out;
}

const uint8_t* Bytes(const std::string& text)
{
	return reinterpret_cast<const uint8_t*>(text.data());
}

void Apply(const PMMatrix& matrix, Paths& paths)
{
	for (size_t p = 0; p < paths.size(); ++p)
		for (size_t k = 0; k < paths[p].knots.size(); ++k)
		{
			Knot& knot = paths[p].knots[k];
			Pt* const points[3] = { &knot.in, &knot.at, &knot.out };
			for (int i = 0; i < 3; ++i)
			{
				PMPoint point(points[i]->x, points[i]->y);
				matrix.Transform(&point);
				points[i]->x = ::ToDouble(point.X());
				points[i]->y = ::ToDouble(point.Y());
			}
		}
}

size_t Knots(const Paths& paths)
{
	size_t count = 0;
	for (size_t i = 0; i < paths.size(); ++i)
		count += paths[i].knots.size();
	return count;
}

/** The settings given ("" when left out). false with why when they are no string. */
bool SettingsOf(IScriptRequestData* data, std::string& out, std::string& why)
{
	out.clear();
	ScriptData given;
	if (data->ExtractRequestData(p_KESPDFSettings, given) != kSuccess || given.IsEmpty())
		return true;
	PMString text;
	if (given.GetType() != ScriptData::s_string || given.GetPMString(text) != kSuccess)
	{
		why = "give the settings as a string of names and values - \"spacing = 2; angle = 30\"";
		return false;
	}
	out = text.GetUTF8String();
	return true;
}

/** The guides given - a page item, or an array of them - as their paths on the pasteboard, all in one list. false with why:
	what is not a page item of this document, the picture itself, an item with no path of its own. */
bool GuidesOf(IScriptRequestData* data, const UIDRef& picture, Paths& out, std::string& why)
{
	out.clear();
	ScriptData given;
	if (data->ExtractRequestData(p_KESEngraveGuides, given) != kSuccess || given.IsEmpty())
		return true;
	std::vector<UIDRef> items;
	bool read = true;
	if (given.GetType() == ScriptData::s_object)
	{
		InterfacePtr<IScript> one(given.QueryObject());
		read = (one != nil);
		if (read)
			items.push_back(::GetUIDRef(one));
	}
	else if (given.GetType() == ScriptData::s_objectlist)
	{
		ScriptList list;
		read = (given.GetObjectList(list) == kSuccess);
		for (size_t i = 0; read && i < list.size(); ++i)
		{
			read = (list[i] != nil);
			if (read)
				items.push_back(::GetUIDRef(list[i]));
		}
	}
	else if (given.GetType() == ScriptData::s_list)
	{
		ScriptListData list;
		read = (given.GetList(list) == kSuccess);
		for (size_t i = 0; read && i < list.size(); ++i)
		{
			InterfacePtr<IScript> element((list[i].GetType() == ScriptData::s_object) ? list[i].QueryObject() : nil);
			read = (element != nil);
			if (read)
				items.push_back(::GetUIDRef(element));
		}
	}
	else
		read = false;
	if (!read)
	{
		why = "give the guides as a page item of this document, or an array of them";
		return false;
	}
	for (size_t i = 0; i < items.size(); ++i)
	{
		const std::string which = (items.size() == 1) ? "the guide" : "guide " + std::to_string(i) + " (from 0)";
		if (items[i].GetDataBase() != picture.GetDataBase() || items[i].GetUID() == kInvalidUID)
		{
			why = which + " is not a page item of this document";
			return false;
		}
		if (items[i] == picture)
		{
			why = which + " is the picture itself: a guide is another item, whose path the lines turn to follow";
			return false;
		}
		Paths paths;
		KESFormulaPath::ReadItemPaths(items[i], paths);
		KESItemSize::ComposeAnchor(items[i]);		// an item anchored in text stands where its text was last composed
		InterfacePtr<IGeometry> geometry(items[i], UseDefaultIID());
		if (Knots(paths) == 0 || geometry == nil)
		{
			why = which + " has no path of its own (a group, a picture inside its frame - its frame has one)";
			return false;
		}
		Apply(::InnerToPasteboardMatrix(geometry), paths);
		out.insert(out.end(), paths.begin(), paths.end());
	}
	return true;
}

/** The guides in the raster's plane, as lines of points a quarter spacing apart, each point a knot with no handle (the Rust
	part reads the anchors). false with why when they would need more than kMostGuidePoints points. */
bool GuideLines(const Paths& onPasteboard, const PMMatrix& toPlane, double spacing, Paths& out, std::string& why)
{
	out.clear();
	Paths plane = onPasteboard;
	Apply(toPlane, plane);
	KESCurveMath::Polylines lines;
	const double step = spacing / 4.0;
	size_t total = 0;
	for (size_t p = 0; p < plane.size(); ++p)
	{
		const double length = KESCurveMath::Length(plane[p]);
		if (!(length > 0.0) || !std::isfinite(length))
			continue;		// a point has no way
		const double wanted = std::ceil(length / step) + 1.0;
		if (!(wanted <= static_cast<double>(kMostGuidePoints - total)))
		{
			why = "the guides are too long for this spacing: give a larger spacing, or shorter guides";
			return false;
		}
		const size_t count = static_cast<size_t>(wanted);
		total += count;
		std::vector<KESCurveMath::Place> places;
		KESCurveMath::PointsAlong(Paths(1, plane[p]), count, places);
		KESCurveMath::Polyline line;
		line.closed = plane[p].closed;
		for (size_t k = 0; k < places.size(); ++k)
			line.points.push_back(Pt(places[k].x, places[k].y));
		if (line.points.size() >= 2)
			lines.push_back(line);
	}
	KESCurveMath::FromPolylines(lines, out);
	return true;
}

/** Where the engraving is made: the spread layer the picture stands on, and the outer item - the picture itself, or the
	group or frame it stands in that stands on that layer. false with why: the picture hangs in text, or its place cannot be
	read. */
bool PlaceOf(const UIDRef& picture, UIDRef& outer, UIDRef& layer, std::string& why)
{
	IDataBase* const db = picture.GetDataBase();
	// MADE ON A LAYER, NEVER UNDER AN ANCHOR: a second item under an anchor took the anchor along when it was taken away
	//  (measured 2026-12-13 - KESFormulaPath's MakeBackItem).
	if (KESItemSize::HangsInText(picture))
	{
		why = "the picture hangs in text: an engraving is made on a layer, beside a picture that stands on a page or in a group - engrave a copy put on the page";
		return false;
	}
	outer = picture;
	for (int32 level = 0; level < kMostLevels; ++level)
	{
		InterfacePtr<IHierarchy> hierarchy(outer, UseDefaultIID());
		const UID parent = (hierarchy != nil) ? hierarchy->GetParentUID() : kInvalidUID;
		if (parent == kInvalidUID)
			break;
		if (db->GetClass(parent) == kSpreadLayerBoss)
		{
			layer = UIDRef(db, parent);
			return true;
		}
		outer = UIDRef(db, parent);
	}
	why = "the picture's place among the others could not be read";
	return false;
}

/** One undo step begun. nil with why.
	NOTHING IS BEGUN UNDER A SET GLOBAL ERROR - a command processed under one ends in a protective shutdown (CmdUtils.h). */
IAbortableCmdSeq* Begin(std::string& why)
{
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this, so no command is run";
		return nil;
	}
	IAbortableCmdSeq* const sequence = CmdUtils::BeginAbortableCmdSeq("KESEngrave");
	if (sequence == nil)
	{
		why = "InDesign's command sequence could not be begun";
		return nil;
	}
	sequence->SetName(Untranslated("Engrave Picture"));
	return sequence;
}

/** A command made by IGraphicAttributeUtils run, and given back. */
ErrorCode RunAttr(ICommand* command)
{
	InterfacePtr<ICommand> owned(command);
	return (owned != nil) ? CmdUtils::ProcessCommand(owned) : kFailure;
}

/** The engraving's item made on the layer just in front of the outer item, its path the outlines (given on the pasteboard),
	filled with [Black] and with no stroke. Inside the caller's sequence. An invalid UIDRef with why when a command fails. */
UIDRef MakeEngraving(const UIDRef& outer, const UIDRef& layer, const Paths& onPasteboard, std::string& why)
{
	const UIDRef none(nil, kInvalidUID);
	IDataBase* const db = layer.GetDataBase();
	PMPathPointList first;
	for (size_t k = 0; k < onPasteboard[0].knots.size(); ++k)
		first.push_back(KESFormulaPath::PointOf(onPasteboard[0].knots[k]));
	Utils<IPathUtils> pathUtils;
	const UIDRef made = pathUtils.Exists() ? pathUtils->CreateSpline(layer, first, INewPageItemCmdData::kDefaultGraphicAttributes, kFalse,
																   onPasteboard[0].closed, Transform::PasteboardCoordinates())
										   : none;
	if (made.GetDataBase() == nil || made.GetUID() == kInvalidUID)
	{
		why = "InDesign did not make the engraving's item";
		return none;
	}

	// Its path: all the outlines, in its own coordinates.
	{
		InterfacePtr<IGeometry> geometry(made, UseDefaultIID());
		const PMMatrix toPasteboard = (geometry != nil) ? ::InnerToPasteboardMatrix(geometry) : PMMatrix();
		if (geometry == nil || toPasteboard.IsSingular())
		{
			why = "the engraving's item could not be measured where it stands";
			return none;
		}
		Paths own = onPasteboard;
		Apply(toPasteboard.Inverse(), own);
		if (KESFormulaPath::WriteItemPaths(made, own, why) != kSuccess)
			return none;
	}

	// Just in front of the outer item: the index after its own (IHierarchy's first child is the back).
	InterfacePtr<ICommand> remove(CmdUtils::CreateCommand(kRemoveFromHierarchyCmdBoss));
	InterfacePtr<ICommand> add(CmdUtils::CreateCommand(kAddToHierarchyCmdBoss));
	InterfacePtr<IHierarchyCmdData> addData(add, UseDefaultIID());
	if (remove == nil || add == nil || addData == nil)
	{
		why = "the engraving could not be put in front of the picture";
		return none;
	}
	remove->SetItemList(UIDList(made));
	if (CmdUtils::ProcessCommand(remove) != kSuccess)
	{
		why = "the engraving could not be put in front of the picture";
		return none;
	}
	int32 index = -1;
	{
		InterfacePtr<IHierarchy> layerHierarchy(layer, UseDefaultIID());
		InterfacePtr<IHierarchy> outerHierarchy(outer, UseDefaultIID());
		if (layerHierarchy != nil && outerHierarchy != nil)
			index = layerHierarchy->GetChildIndex(outerHierarchy);
	}
	if (index < 0)
	{
		why = "the engraving could not be put in front of the picture";
		return none;
	}
	K2Vector<int32> indexes;
	indexes.push_back(index + 1);
	addData->SetParent(UIDList(layer));
	addData->SetIndexInParent(indexes);
	add->SetItemList(UIDList(made));
	if (CmdUtils::ProcessCommand(add) != kSuccess)
	{
		why = "the engraving could not be put in front of the picture";
		return none;
	}

	// [Black], and no stroke.
	Utils<IGraphicAttributeUtils> attrs;
	Utils<ISwatchUtils> swatches;
	const UIDList items(made);
	ErrorCode result = (attrs.Exists() && swatches.Exists()) ? RunAttr(attrs->CreateFillRenderingCommand(swatches->GetBlackSwatchUID(db), &items, kTrue, kTrue)) : kFailure;
	if (result == kSuccess)
		result = RunAttr(attrs->CreateStrokeRenderingCommand(swatches->GetNoneSwatchUID(db), &items, kTrue, kTrue));
	if (result != kSuccess)
	{
		why = "InDesign did not paint the engraving";
		return none;
	}
	return made;
}

/** The engraving named after its picture, as the Layers panel shows it. Inside the caller's sequence. */
ErrorCode NameAfter(const UIDRef& made, const UIDRef& picture)
{
	std::string name = "Engraved picture";
	{
		InterfacePtr<IPageItemName> named(picture, UseDefaultIID());
		const std::string own = (named != nil) ? std::string(named->GetPageItemName().GetUTF8String()) : std::string();
		if (!own.empty())
			name = "Engraved " + own;
	}
	InterfacePtr<ICommand> command(CmdUtils::CreateCommand(kSetPageItemNameCmdBoss));
	InterfacePtr<IStringData> text(command, IID_ISTRINGDATA);
	if (command == nil || text == nil)
		return kFailure;
	text->Set(Untranslated(name));
	command->SetItemList(UIDList(made));
	return CmdUtils::ProcessCommand(command);
}

/** One of the engraving's labels written, through the scripting utilities. Inside the caller's sequence. */
ErrorCode SetLabel(IScriptRequestData* data, const UIDRef& made, const char* key, const std::string& value)
{
	Utils<IScriptUtils> scriptUtils;
	InterfacePtr<IScript> held(made, UseDefaultIID());
	if (!scriptUtils || held == nil)
		return kFailure;
	ScriptList list;
	list.push_back(held);
	return scriptUtils->SetScriptingTag(list, data->GetRequestContext(), Untranslated(value), PMString(key));
}

}	// anonymous namespace


/* Engrave
*/
ErrorCode KESEngrave::Engrave(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	const UIDRef picture = ::GetUIDRef(script);
	IDataBase* const db = picture.GetDataBase();
	InterfacePtr<IGeometry> pictureGeometry(picture, UseDefaultIID());
	if (data == nil || db == nil || pictureGeometry == nil)
	{
		why = "this is no page item";
		return kInvalidParameterError;
	}

	// The settings first - what is wrong with them is said before anything is drawn: lengths in the rulers' unit, widths in
	// the unit a stroke's weight is in, as kesTaper reads them.
	std::string settings;
	if (!SettingsOf(data, settings, why))
		return kInvalidParameterError;
	const double unit = KESFormulaPath::PointsPerUnit(data, script, ScriptData::kXCoordinate);
	const double lineUnit = KESFormulaPath::PointsPerUnit(data, script, ScriptData::kLineUnits);
	double spacing = 0.0;
	{
		KESRust::Answer answer(::kid_engrave_settings(Bytes(settings), settings.size(), unit, lineUnit));
		if (!answer.Ok())
		{
			why = answer.Why();
			return kInvalidParameterError;
		}
		spacing = answer.Real(0);
	}
	if (!(spacing > 0.0) || !std::isfinite(spacing))
	{
		why = "the spacing could not be read";
		return kInvalidParameterError;
	}

	UIDRef outer, layer;
	if (!PlaceOf(picture, outer, layer, why))
		return kInvalidParameterError;
	{
		InterfacePtr<ISpreadLayer> spreadLayer(layer, UseDefaultIID());
		InterfacePtr<IDocumentLayer> documentLayer((spreadLayer != nil) ? spreadLayer->QueryDocLayer() : nil);
		if (documentLayer != nil && documentLayer->IsLocked())
		{
			why = "the picture's layer is locked: nothing is made on it - unlock the layer first";
			return kInvalidParameterError;
		}
	}
	Paths guides;
	if (!GuidesOf(data, picture, guides, why))
		return kInvalidParameterError;

	// The picture drawn by itself, composed first, as it prints - about four pixels to a spacing, at the most kMostSide on its
	// longer side (a little under it: the raster's size is rounded) - and engraved in the plane it is drawn in.
	Paths outlines;
	long long lines = 0, knots = 0;
	try
	{
		KESPictureRaster::Raster raster;
		{
			IDataBase::SaveRestoreModifiedState keepClean(db);
			InterfacePtr<IGlobalRecompose> recompose(db, db->GetRootUID(), UseDefaultIID());
			if (recompose != nil)
				recompose->ForceRecompositionToComplete();
			const ErrorCode drew = raster.Draw(picture, why, kMostSide - 8.0, std::max(9.0, 72.0 * 4.0 / spacing));
			if (drew != kSuccess)
				return drew;
		}
		std::vector<float> dark, cover;
		int32 width = 0, height = 0;
		raster.Grid(dark, cover, width, height);
		double left = 0.0, top = 0.0, right = 0.0, bottom = 0.0;
		raster.Box(left, top, right, bottom);
		const PMMatrix toPlane = raster.ToPlane();
		if (dark.empty() || dark.size() != cover.size() || toPlane.IsSingular())
		{
			why = "InDesign could not draw the picture into a raster";
			return kFailure;
		}
		Paths guideLines;
		if (!GuideLines(guides, toPlane, spacing, guideLines, why))
			return kInvalidParameterError;
		KESRust::PathLists given(guideLines);
		KESRust::Answer answer(::kid_engrave(&dark[0], &cover[0], static_cast<size_t>(width), static_cast<size_t>(height), left, top, right, bottom,
												guideLines.empty() ? nullptr : given.Get(), Bytes(settings), settings.size(), unit, lineUnit, kMostKnots));
		if (!answer.Ok())
		{
			why = answer.Why();
			return kInvalidParameterError;
		}
		lines = answer.NextInt();
		knots = answer.NextInt();
		KESRust::TakePaths(answer, outlines);
		if (outlines.empty() || outlines[0].knots.size() < 2)
		{
			why = "the Rust part gave no outline";
			return kFailure;
		}
		Apply(toPlane.Inverse(), outlines);		// back to the pasteboard
	}
	catch (const std::bad_alloc&)
	{
		why = "no memory for the engraving: give a larger spacing";
		return kFailure;
	}

	// One undo step: the item made in front of the picture, painted, named and labelled - or nothing.
	IAbortableCmdSeq* const sequence = Begin(why);
	if (sequence == nil)
		return kFailure;
	const UIDRef made = MakeEngraving(outer, layer, outlines, why);
	ErrorCode result = (made.GetDataBase() != nil) ? kSuccess : kFailure;
	if (result == kSuccess && (result = NameAfter(made, picture)) != kSuccess)
		why = "InDesign did not name the engraving";
	if (result == kSuccess && !settings.empty() && (result = SetLabel(data, made, kSettingsLabel, settings)) != kSuccess)
		why = "the label that keeps the engraving's settings could not be written";
	if (result == kSuccess && (result = SetLabel(data, made, kMadeLabel, std::to_string(lines) + " " + std::to_string(knots))) != kSuccess)
		why = "the label that counts the engraving's lines and points could not be written";
	if (result != kSuccess)
	{
		CmdUtils::AbortCommandSequence(sequence);
		if (why.empty())
			why = "InDesign did not make the engraving (its error " + std::to_string(static_cast<int>(result)) + ")";
		return result;
	}
	CmdUtils::EndCommandSequence(sequence);

	InterfacePtr<IScript> madeScript(made, UseDefaultIID());
	if (madeScript == nil)
	{
		why = "the engraving could not be handed back to the script";
		return kFailure;
	}
	ScriptData out;
	out.SetObject(madeScript);
	data->AppendReturnData(script, methodID, out);
	return kSuccess;
}

// End, KESEngrave.cpp.
