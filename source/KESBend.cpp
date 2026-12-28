//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - page items bent along a line, and unbent. See KESBend.h.
//
//  COORDINATES: a path is kept, read and written in its item's own coordinates. It is bent on the pasteboard: the shape is
//   taken there by the matrix the item had when it was first bent (kept in the label, with the box, which is of the same
//   moment), and what comes of it is taken back by the matrix the item has now. So an item moved, turned or made larger
//   since comes back to its line as large as it is now, and an item unbent stands where it has been moved to.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "ICommandSequence.h"			// IAbortableCmdSeq
#include "IDocument.h"
#include "IGeometry.h"
#include "IHierarchy.h"
#include "IMainItemTOPData.h"			// a path with text on it
#include "IMasterSpreadList.h"
#include "IPathGeometry.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ISpreadList.h"

// General includes:
#include "CmdUtils.h"
#include "ErrorUtils.h"
#include "GroupID.h"					// kGroupItemBoss
#include "PersistUtils.h"				// ::GetUIDRef
#include "PMMatrix.h"
#include "ScriptData.h"
#include "SplineID.h"					// kSplineItemBoss
#include "TransformUtils.h"				// InnerToPasteboardMatrix

// Project includes:
#include "KESBend.h"
#include "KESCurveMath.h"
#include "KESFormulaPath.h"				// an item's paths, labels and undo steps
#include "KESItemSize.h"				// WhyLocked, HangsInText, Spread, ComposeAnchor
#include "KESRustPaths.h"
#include "KESScriptingDefs.h"
#include "kid/kid_bend.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <random>						// a line's mark
#include <set>
#include <vector>

namespace
{

using KESCurveMath::Path;
using KESCurveMath::Paths;
using KESCurveMath::Pt;

const char* const kBendLabel = "kesBend";			///< on a bent path item: how it was bent, and its shape as it was (kid_bend_keep)
const char* const kLineLabel = "kesBendLine";		///< on a line something was bent along: "1 <its mark>"

const size_t kMostKnots = 20000;	///< of all the paths bent in one call, as kesWarp's: what needs more is refused in words
const size_t kMostRows = 20000;		///< of an answer: ExtendScript is slow with more

const char* const kAnchored = "this item is anchored in text, which puts it where the text wants it: release it from the text first";
const char* const kOtherSpread = "the line it was bent along stands on another spread";

/** A path item to be bent or unbent. */
struct Piece
{
	UIDRef					item;
	InterfacePtr<IScript>	script;
	Paths					now;			///< its paths as they are
	bool					remembers;		///< `how` and `flat` were read from its label
	bool					untouched;		///< its paths are what its last bend wrote - made larger evenly since, or not
	KidBend					how;
	Paths					flat;			///< its shape as it was
	Paths					made;			///< the paths it is to have
};

size_t Knots(const Paths& paths)
{
	size_t count = 0;
	for (size_t i = 0; i < paths.size(); ++i)
		count += paths[i].knots.size();
	return count;
}

/** A path item taken up: its paths, and what its label remembers. */
void TakeUp(const UIDRef& item, Piece& piece)
{
	piece.item = item;
	piece.script = InterfacePtr<IScript>(item, UseDefaultIID());
	KESFormulaPath::ReadItemPaths(item, piece.now);
	piece.how = KidBend();
	piece.flat.clear();
	piece.remembers = piece.untouched = false;
	const std::string label = KESFormulaPath::ItemLabel(piece.script, kBendLabel);
	if (label.empty())
		return;
	KESRust::Answer answer(::kid_bend_kept(reinterpret_cast<const uint8_t*>(label.data()), label.size(), &piece.how));
	if (!answer.Ok())
		return;
	KESRust::TakePaths(answer, piece.flat);
	piece.remembers = Knots(piece.flat) > 0;
	KESRust::PathLists now(piece.now);
	piece.untouched = piece.remembers && KESRust::Answer(::kid_bend_same(&piece.how, now.Get())).Ok();
}

/** Whether an item's label remembers a shape, by its first characters. */
bool Remembers(const UIDRef& item)
{
	InterfacePtr<IScript> script(item, UseDefaultIID());
	return KESFormulaPath::ItemLabel(script, kBendLabel).compare(0, 2, "1 ") == 0;
}

/** What making the item larger did to its paths since it was first bent: InDesign's scaling and resizing write the points and
	leave the matrix as it is, unless the preferences say otherwise. */
PMMatrix GrownBy(const KidBend& how)
{
	return PMMatrix(how.grown[0], 0.0, 0.0, how.grown[0], how.grown[1], how.grown[2]);
}

bool HasPathText(const UIDRef& item)
{
	InterfacePtr<IMainItemTOPData> top(item, UseDefaultIID());
	return top != nil && top->GetTOPSplineItemUID() != kInvalidUID;
}

/** The path items of an item: itself, or everything a group holds, in the hierarchy's order. `other` counts what is no path
	item, and the path items that hold something (which are in the list all the same). */
void PathItemsOf(const UIDRef& item, std::vector<UIDRef>& found, size_t& other)
{
	IDataBase* const db = item.GetDataBase();
	other = 0;
	if (db == nil)
		return;
	std::vector<UID> left(1, item.GetUID());
	while (!left.empty())
	{
		const UID uid = left.back();
		left.pop_back();
		InterfacePtr<IHierarchy> hierarchy(db, uid, UseDefaultIID());
		if (hierarchy == nil)
			continue;
		const ClassID kind = db->GetClass(uid);
		const int32 children = hierarchy->GetChildCount();
		if (kind == kGroupItemBoss)
		{
			for (int32 i = children; i-- > 0;)
				left.push_back(hierarchy->GetChildUID(i));
			continue;
		}
		if (kind == kSplineItemBoss)
			found.push_back(UIDRef(db, uid));
		if (kind != kSplineItemBoss || children > 0)
			++other;
	}
}

/** The first path of a line, on the pasteboard. */
bool ReadLine(const UIDRef& line, Paths& out)
{
	KESItemSize::ComposeAnchor(line);
	InterfacePtr<IGeometry> geometry(line, UseDefaultIID());
	if (geometry == nil)
		return false;
	KESFormulaPath::ReadItemPaths(line, out);
	if (out.empty())
		return false;
	out.resize(1);
	KESFormulaPath::TransformPaths(::InnerToPasteboardMatrix(geometry), out);
	return true;
}

PMMatrix MatrixOf(const KidBend& how)
{
	const double* const m = how.matrix;
	return PMMatrix(m[0], m[1], m[2], m[3], m[4], m[5]);
}

/** The matrix the item has now, and how many times as large the item is as when it was first bent. False for an item with no
	extent, and for a label nobody here wrote. */
bool Grown(const Piece& piece, PMMatrix& now, double& scale)
{
	InterfacePtr<IGeometry> geometry(piece.item, UseDefaultIID());
	if (geometry == nil)
		return false;
	now = ::InnerToPasteboardMatrix(geometry);
	const double then = std::fabs(::ToDouble(MatrixOf(piece.how).Determinant())), today = std::fabs(::ToDouble(now.Determinant()));
	scale = std::sqrt(today / then) * piece.how.grown[0];
	return then > 0.0 && today > 0.0 && std::isfinite(scale) && scale > 0.0;
}

/** `made` worked out: the piece's shape as it was, bent along `line` as its `how` says. `most`: the points it may have. */
bool Work(Piece& piece, const Paths& line, size_t most, std::string& why)
{
	PMMatrix now;
	double scale = 1.0;
	if (!Grown(piece, now, scale))
	{
		why = "the item has been flattened to nothing (scaled to 0), or its label kesBend is not one that kesBendAlong wrote";
		return false;
	}
	Paths shape = piece.flat;
	KESFormulaPath::TransformPaths(MatrixOf(piece.how), shape);
	double left = 0.0, top = 0.0, right = 0.0, bottom = 0.0;
	KESCurveMath::Bounds(shape, left, top, right, bottom);
	const double tolerance = std::max(0.002, std::min(0.05, 4.0e-5 * scale * std::max(right - left, bottom - top)));
	KESRust::PathLists given(shape), along(line);
	piece.made.clear();
	if (!KESRust::PathsAnswered(::kid_bend(given.Get(), along.Get(), &piece.how, scale, tolerance, most), piece.made, why))
		return false;
	KESFormulaPath::TransformPaths(now.Inverse(), piece.made);
	return true;
}

/** Whether the item's paths are those it is to have already, to well under what can be seen. */
bool Stands(const Piece& piece)
{
	const double least = 1.0e-6;
	if (piece.now.size() != piece.made.size())
		return false;
	for (size_t p = 0; p < piece.now.size(); ++p)
	{
		const Path& a = piece.now[p];
		const Path& b = piece.made[p];
		if (a.closed != b.closed || a.knots.size() != b.knots.size())
			return false;
		for (size_t k = 0; k < a.knots.size(); ++k)
		{
			const Pt from[3] = { a.knots[k].in, a.knots[k].at, a.knots[k].out }, to[3] = { b.knots[k].in, b.knots[k].at, b.knots[k].out };
			for (int i = 0; i < 3; ++i)
				if (!(std::fabs(from[i].x - to[i].x) <= least) || !(std::fabs(from[i].y - to[i].y) <= least))
					return false;
		}
	}
	return true;
}

/** `made` written and remembered. Inside the caller's step. kInvalidParameterError: refused before anything was written. */
ErrorCode Write(IScriptRequestData* data, Piece& piece, std::string& why)
{
	ErrorCode result = KESFormulaPath::WriteItemPaths(piece.item, piece.made, why);
	if (result != kSuccess)
		return result;
	Paths written;
	KESFormulaPath::ReadItemPaths(piece.item, written);		// as InDesign holds them, which is what the next call will read
	piece.how.own = piece.item.GetUID().Get();
	KESRust::PathLists flat(piece.flat), bent(written);
	const KESRust::Answer noted(::kid_bend_taken(&piece.how, bent.Get())), text(::kid_bend_keep(&piece.how, flat.Get()));
	if (!noted.Ok() || !text.Ok() || KESFormulaPath::SetItemLabel(data, piece.script, kBendLabel, text.Text(0)) != kSuccess)
	{
		why = "the item's shape as it was could not be put in its label, so the item is not bent";
		return kFailure;
	}
	return kSuccess;
}

/** A step ended: kept, or all of it taken back. */
ErrorCode End(IAbortableCmdSeq* step, ErrorCode result, std::string& why)
{
	if (result == kSuccess)
	{
		CmdUtils::EndCommandSequence(step);
		return kSuccess;
	}
	CmdUtils::AbortCommandSequence(step);
	if (why.empty())
		why = "InDesign did not take the path (its error " + std::to_string(static_cast<int>(result)) + ")";
	return result;
}

void Give(IScriptRequestData* data, IScript* script, const ScriptID& id, size_t points)
{
	ScriptData count;
	count.SetInt32(static_cast<int32>(points));
	data->AppendReturnData(script, id, count);
}

/** The mark of a line; 0 when it has none. */
uint64_t MarkOf(const UIDRef& line)
{
	InterfacePtr<IScript> script(line, UseDefaultIID());
	unsigned long long mark = 0;
	return (std::sscanf(KESFormulaPath::ItemLabel(script, kLineLabel).c_str(), "1 %16llx", &mark) == 1) ? mark : 0;
}

bool IsPathItem(IDataBase* db, UID uid)
{
	return db != nil && uid != kInvalidUID && db->IsValidUID(uid) != kFalse && db->GetClass(uid) == kSplineItemBoss;
}

/** Every path item of a document's spreads and parent spreads - those in groups and pasted into others too, but none in text. */
void PathItemsOfDocument(IDataBase* db, std::vector<UID>& found)
{
	std::vector<UID> left;
	InterfacePtr<IDocument> document(db, db->GetRootUID(), UseDefaultIID());
	InterfacePtr<ISpreadList> spreads(document, UseDefaultIID());
	InterfacePtr<IMasterSpreadList> masters(document, UseDefaultIID());
	for (int32 i = (masters != nil) ? masters->GetMasterSpreadCount() : 0; i-- > 0;)
		left.push_back(masters->GetNthMasterSpreadUID(i));
	for (int32 i = (spreads != nil) ? spreads->GetSpreadCount() : 0; i-- > 0;)
		left.push_back(spreads->GetNthSpreadUID(i));
	while (!left.empty())
	{
		const UID uid = left.back();
		left.pop_back();
		if (db->GetClass(uid) == kSplineItemBoss)
			found.push_back(uid);
		InterfacePtr<IHierarchy> hierarchy(db, uid, UseDefaultIID());
		for (int32 i = (hierarchy != nil) ? hierarchy->GetChildCount() : 0; i-- > 0;)
			left.push_back(hierarchy->GetChildUID(i));
	}
}

/** The lines of a document, found by what bent items remember of them. */
class Lines
{
public:
	explicit Lines(IDataBase* db) : fDB(db), fLooked(false) {}

	/** The line a piece is bent along, or why there is none. */
	bool Find(const Piece& piece, UIDRef& line, std::string& why)
	{
		const UID named(piece.how.line);
		const UID spread = KESItemSize::Spread(piece.item);
		if (piece.how.own == piece.item.GetUID().Get() && IsPathItem(fDB, named) && MarkOf(UIDRef(fDB, named)) == piece.how.token)
			line = UIDRef(fDB, named);
		else
		{
			Look();
			UID nearest = kInvalidUID;
			std::pair<double, double> least(0.0, 0.0);
			const std::vector<UID>& marked = fMarked[piece.how.token];
			for (size_t i = 0; i < marked.size(); ++i)
			{
				const UIDRef one(fDB, marked[i]);
				std::pair<double, double> gap(0.0, 0.0);
				if (KESItemSize::Spread(one) == spread && Apart(piece, one, gap) && (nearest == kInvalidUID || gap < least))
				{
					nearest = marked[i];
					least = gap;
				}
			}
			if (nearest == kInvalidUID)
			{
				why = marked.empty() ? "the line it was bent along is no longer in this document (kesUnbend gives it back its shape, kesBendAlong bends it along another)"
									 : kOtherSpread;
				return false;
			}
			line = UIDRef(fDB, nearest);
		}
		if (spread == kInvalidUID || KESItemSize::Spread(line) != spread)
		{
			why = kOtherSpread;
			return false;
		}
		return true;
	}

private:
	/** How far a piece's box is from a line's, and then how far their middles are. */
	static bool Apart(const Piece& piece, const UIDRef& line, std::pair<double, double>& gap)
	{
		InterfacePtr<IGeometry> geometry(piece.item, UseDefaultIID());
		Paths here = piece.now, there;
		if (geometry == nil || !ReadLine(line, there))
			return false;
		KESFormulaPath::TransformPaths(::InnerToPasteboardMatrix(geometry), here);
		double a[4] = { 0.0, 0.0, 0.0, 0.0 }, b[4] = { 0.0, 0.0, 0.0, 0.0 };
		if (!KESCurveMath::Bounds(here, a[0], a[1], a[2], a[3]) || !KESCurveMath::Bounds(there, b[0], b[1], b[2], b[3]))
			return false;
		const double across = std::max(0.0, std::max(a[0] - b[2], b[0] - a[2])), down = std::max(0.0, std::max(a[1] - b[3], b[1] - a[3]));
		gap = std::make_pair(std::hypot(across, down), std::hypot((a[0] + a[2] - b[0] - b[2]) / 2.0, (a[1] + a[3] - b[1] - b[3]) / 2.0));
		return true;
	}

	/** The marked lines of the document, looked for once. */
	void Look()
	{
		if (fLooked)
			return;
		fLooked = true;
		std::vector<UID> items;
		PathItemsOfDocument(fDB, items);
		for (size_t i = 0; i < items.size(); ++i)
		{
			const uint64_t mark = MarkOf(UIDRef(fDB, items[i]));
			if (mark != 0)
				fMarked[mark].push_back(items[i]);
		}
	}

	IDataBase*								fDB;
	bool									fLooked;
	std::map<uint64_t, std::vector<UID> >	fMarked;
};

/** Why a piece may not be written: locked, with text on its path, or changed by hand (unless forced). "" when it may. */
std::string WhyNot(const Piece& piece, bool force)
{
	const std::string locked = KESItemSize::WhyLocked(piece.item);
	if (!locked.empty())
		return "its path is not changed: " + locked;
	if (HasPathText(piece.item))
		return "it has text on its path, which cannot follow: take the text off the path first";
	if (!force && !piece.untouched)
		return "its path was changed since it was bent, and the change would be lost: kesBendAlong bends it as it is now, and kesBendAgain(true) and kesUnbend(true) write over the change";
	return "";
}

/** The bent path items of an item, taken up. */
bool BentPieces(const UIDRef& item, std::vector<Piece>& pieces, std::string& why)
{
	std::vector<UIDRef> items;
	size_t other = 0;
	PathItemsOf(item, items, other);
	for (size_t i = 0; i < items.size(); ++i)
	{
		Piece piece;
		TakeUp(items[i], piece);
		if (piece.remembers)
			pieces.push_back(piece);
	}
	if (pieces.empty())
		why = "this item remembers no shape it was bent from (kesBent says whether it does): kesBendAlong bends it";
	return !pieces.empty();
}

/** One piece worked out along its own line, as the line is now. */
bool Anew(Piece& piece, Lines& lines, size_t most, std::string& why)
{
	UIDRef line;
	if (!lines.Find(piece, line, why))
		return false;
	Paths path;
	if (!ReadLine(line, path))
	{
		why = "the line it was bent along has no path";
		return false;
	}
	piece.how.line = line.GetUID().Get();
	return Work(piece, path, most, why);
}

/** A number argument: `out` stays when it is left out. False when it is no finite number. */
bool NumberIn(IScriptRequestData* data, const ScriptID& id, double& out)
{
	ScriptData given;
	PMReal number = 0;
	if (data->ExtractRequestData(id, given) != kSuccess || given.IsEmpty())
		return true;
	if (given.GetPMReal(&number) != kSuccess || !std::isfinite(::ToDouble(number)))
		return false;
	out = ::ToDouble(number);
	return true;
}

bool FlagIn(IScriptRequestData* data, const ScriptID& id, bool leftOut)
{
	ScriptData given;
	bool16 value = kFalse;
	if (data->ExtractRequestData(id, given) != kSuccess || given.IsEmpty() || given.GetBoolean(&value) != kSuccess)
		return leftOut;
	return value != kFalse;
}

/** The line a script gave: a path item of the document, on the item's own spread, and none of what is bent. */
bool LineIn(IScriptRequestData* data, const UIDRef& item, const std::vector<UIDRef>& items, UIDRef& line, Paths& path, std::string& why)
{
	ScriptData given;
	if (data->ExtractRequestData(p_KESBendLine, given) == kSuccess && given.GetType() == ScriptData::s_object)
	{
		InterfacePtr<IScript> one(given.QueryObject());
		line = (one != nil) ? ::GetUIDRef(one) : UIDRef();
	}
	if (line.GetDataBase() != item.GetDataBase() || !IsPathItem(line.GetDataBase(), line.GetUID()))
	{
		why = "give the line to bend along: a page item of this document with a path of its own - a line, a curve, a circle (of a group, the item in it)";
		return false;
	}
	if (std::find(items.begin(), items.end(), line) != items.end())
	{
		why = "the line is one of the items to be bent: give another";
		return false;
	}
	const UID spread = KESItemSize::Spread(item);
	if (spread == kInvalidUID || KESItemSize::Spread(line) != spread)
	{
		why = "the item and the line do not stand on the same spread";
		return false;
	}
	if (!ReadLine(line, path))
	{
		why = "the line has no path";
		return false;
	}
	return true;
}

/** Whether the pieces were bent together and are as that left them: what is bent now is then their shapes as they were. */
bool BentTogether(const std::vector<Piece>& pieces)
{
	for (size_t i = 0; i < pieces.size(); ++i)
	{
		const KidBend& a = pieces[0].how;
		const KidBend& b = pieces[i].how;
		if (!pieces[i].untouched || a.left != b.left || a.top != b.top || a.right != b.right || a.bottom != b.bottom)
			return false;
	}
	return true;
}

/** The box round all the pieces' shapes as they were, on the pasteboard: left, top, right, bottom. */
bool BoxOf(const std::vector<Piece>& pieces, double (&box)[4])
{
	bool any = false;
	for (size_t i = 0; i < pieces.size(); ++i)
	{
		Paths shape = pieces[i].flat;
		KESFormulaPath::TransformPaths(MatrixOf(pieces[i].how), shape);
		double one[4] = { 0.0, 0.0, 0.0, 0.0 };
		if (!KESCurveMath::Bounds(shape, one[0], one[1], one[2], one[3]))
			continue;
		for (int side = 0; side < 4; ++side)
			box[side] = !any ? one[side] : (side < 2) ? std::min(box[side], one[side]) : std::max(box[side], one[side]);
		any = true;
	}
	return any;
}

}	// anonymous namespace


/* Along
*/
ErrorCode KESBend::Along(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	const UIDRef item = ::GetUIDRef(script);
	std::vector<UIDRef> items;
	size_t other = 0;
	PathItemsOf(item, items, other);
	if (items.empty() || other > 0)
	{
		why = "what is bent is paths: an item with a path of its own, or a group of such items, that holds no text, no picture and nothing pasted into it (make outlines of text first: createOutlines)";
		return kInvalidParameterError;
	}
	if (KESItemSize::HangsInText(item))
	{
		why = kAnchored;
		return kInvalidParameterError;
	}

	KidBend how = KidBend();
	how.stretch = FlagIn(data, p_KESPlotStretch, true) ? 1 : 0;
	how.flip = FlagIn(data, p_KESBendFlip, false) ? 1 : 0;
	how.level = 0.5;
	if (!NumberIn(data, p_KESBendLevel, how.level) || !(std::fabs(how.level) <= 1000.0))
	{
		why = "level says what of the item lies on the line: 0 its bottom, 0.5 its middle (when left out), 1 its top - or any number past these, and the item stands off the line";
		return kInvalidParameterError;
	}
	if (!NumberIn(data, p_KESBendTwist, how.twist) || !(std::fabs(how.twist) <= 1000.0))
	{
		why = "twist is how many half turns the item makes about the line on the line's whole length: 0 when left out, 1 for a Moebius band on a closed line";
		return kInvalidParameterError;
	}
	double offset = 0.0;
	ScriptData given;
	PMReal length = 0;
	if (data->ExtractRequestData(p_KESOffsetAmount, given) == kSuccess && !given.IsEmpty())
	{
		if (given.GetUnit(&length, ScriptData::kXCoordinate, script, data->GetRequestContext()) != kSuccess || !(std::fabs(::ToDouble(length)) <= 1.0e6))
		{
			why = "offset is how far along the line the item begins: a length in the script's units (or a string such as \"10mm\")";
			return kInvalidParameterError;
		}
		offset = ::ToDouble(length);
	}
	UIDRef line;
	Paths path;
	if (!LineIn(data, item, items, line, path, why))
		return kInvalidParameterError;

	std::vector<Piece> pieces(items.size());
	for (size_t i = 0; i < items.size(); ++i)
	{
		TakeUp(items[i], pieces[i]);
		const std::string notThis = WhyNot(pieces[i], true);
		if (!notThis.empty())
		{
			why = (items.size() > 1 ? "an item of this group cannot be bent - " : "this item cannot be bent - ") + notThis;
			return kInvalidParameterError;
		}
	}
	if (!BentTogether(pieces))
		for (size_t i = 0; i < pieces.size(); ++i)
		{
			pieces[i].flat = pieces[i].now;
			InterfacePtr<IGeometry> geometry(pieces[i].item, UseDefaultIID());
			const PMMatrix now = (geometry != nil) ? ::InnerToPasteboardMatrix(geometry) : PMMatrix();
			for (int m = 0; m < 6; ++m)
				pieces[i].how.matrix[m] = ::ToDouble(now[m]);
			pieces[i].how.grown[0] = 1.0;
			pieces[i].how.grown[1] = pieces[i].how.grown[2] = 0.0;
		}
	double box[4] = { 0.0, 0.0, 0.0, 0.0 };
	if (!BoxOf(pieces, box))
	{
		why = "there is no path to bend";
		return kInvalidParameterError;
	}

	uint64_t mark = MarkOf(line);
	const bool newMark = mark == 0;
	std::random_device anyNumber;
	while (mark == 0)
		mark = (static_cast<uint64_t>(anyNumber()) << 32) | anyNumber();
	how.left = box[0];
	how.top = box[1];
	how.right = box[2];
	how.bottom = box[3];
	how.line = line.GetUID().Get();
	how.token = mark;
	size_t points = 0;
	for (size_t i = 0; i < pieces.size(); ++i)
	{
		Piece& piece = pieces[i];
		std::copy(piece.how.matrix, piece.how.matrix + 6, how.matrix);
		std::copy(piece.how.grown, piece.how.grown + 3, how.grown);
		piece.how = how;
		// The offset is a length as things are now; what is remembered grows with the item.
		PMMatrix now;
		double scale = 1.0;
		piece.how.offset = Grown(piece, now, scale) ? offset / scale : offset;
		if (!Work(piece, path, kMostKnots - points, why))
			return kInvalidParameterError;
		points += Knots(piece.made);
	}

	IAbortableCmdSeq* const step = KESFormulaPath::BeginStep("Bend Along Path", why);
	if (step == nil)
		return kFailure;
	ErrorCode result = kSuccess;
	if (newMark)
	{
		char text[24];
		std::snprintf(text, sizeof(text), "1 %016llx", static_cast<unsigned long long>(mark));
		InterfacePtr<IScript> marked(line, UseDefaultIID());
		result = KESFormulaPath::SetItemLabel(data, marked, kLineLabel, text);
	}
	for (size_t i = 0; i < pieces.size() && result == kSuccess; ++i)
		result = Write(data, pieces[i], why);
	result = End(step, result, why);
	if (result == kSuccess)
		Give(data, script, methodID, points);
	return result;
}


/* Again
*/
ErrorCode KESBend::Again(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	const UIDRef item = ::GetUIDRef(script);
	std::vector<Piece> pieces;
	if (!BentPieces(item, pieces, why))
		return kInvalidParameterError;
	if (KESItemSize::HangsInText(item))
	{
		why = kAnchored;
		return kInvalidParameterError;
	}
	const bool force = FlagIn(data, p_KESBendForce, false);
	Lines lines(item.GetDataBase());
	size_t points = 0;
	bool allStand = true;
	for (size_t i = 0; i < pieces.size(); ++i)
	{
		std::string notThis = WhyNot(pieces[i], force);
		if (!notThis.empty() || !Anew(pieces[i], lines, kMostKnots - points, notThis))
		{
			why = (pieces[i].item == item ? "this item is not bent again - " : "an item of this group cannot be bent again - ") + notThis;
			return kInvalidParameterError;
		}
		points += Knots(pieces[i].made);
		allStand = allStand && Stands(pieces[i]);
	}
	if (!allStand)
	{
		IAbortableCmdSeq* const step = KESFormulaPath::BeginStep("Bend Again", why);
		if (step == nil)
			return kFailure;
		ErrorCode result = kSuccess;
		for (size_t i = 0; i < pieces.size() && result == kSuccess; ++i)
			result = Write(data, pieces[i], why);
		result = End(step, result, why);
		if (result != kSuccess)
			return result;
	}
	Give(data, script, methodID, points);
	return kSuccess;
}


/* Unbend
*/
ErrorCode KESBend::Unbend(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	const UIDRef item = ::GetUIDRef(script);
	std::vector<Piece> pieces;
	if (!BentPieces(item, pieces, why))
		return kInvalidParameterError;
	const bool force = FlagIn(data, p_KESBendForce, false);
	size_t points = 0;
	for (size_t i = 0; i < pieces.size(); ++i)
	{
		const std::string notThis = WhyNot(pieces[i], force);
		if (!notThis.empty())
		{
			why = (pieces[i].item == item ? "this item is not unbent - " : "an item of this group cannot be unbent - ") + notThis;
			return kInvalidParameterError;
		}
		points += Knots(pieces[i].flat);
	}
	IAbortableCmdSeq* const step = KESFormulaPath::BeginStep("Unbend Path", why);
	if (step == nil)
		return kFailure;
	ErrorCode result = kSuccess;
	for (size_t i = 0; i < pieces.size() && result == kSuccess; ++i)
	{
		if (pieces[i].how.grown[0] != 1.0 || pieces[i].how.grown[1] != 0.0 || pieces[i].how.grown[2] != 0.0)
			KESFormulaPath::TransformPaths(GrownBy(pieces[i].how), pieces[i].flat);
		result = KESFormulaPath::WriteItemPaths(pieces[i].item, pieces[i].flat, why);
		if (result == kSuccess)
			result = KESFormulaPath::SetItemLabel(data, pieces[i].script, kBendLabel, "");
	}
	result = End(step, result, why);
	if (result == kSuccess)
		Give(data, script, methodID, points);
	return result;
}


/* AllAgain
*/
ErrorCode KESBend::AllAgain(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	IDataBase* const db = ::GetUIDRef(script).GetDataBase();
	if (db == nil)
		return kFailure;
	std::vector<UID> items, bent;
	PathItemsOfDocument(db, items);
	std::map<UID, UID> lineOf;			// of each bent item, the line it is bent along
	Lines lines(db);
	for (size_t i = 0; i < items.size(); ++i)
	{
		const UIDRef item(db, items[i]);
		if (!Remembers(item))
			continue;
		Piece piece;
		TakeUp(item, piece);
		if (!piece.remembers)
			continue;
		UIDRef line;
		std::string none;
		bent.push_back(items[i]);
		lineOf[items[i]] = lines.Find(piece, line, none) ? line.GetUID() : kInvalidUID;
	}

	IAbortableCmdSeq* step = nil;
	ErrorCode result = kSuccess;
	ScriptListData rows;
	std::set<UID> done;
	for (size_t i = 0; i < bent.size() && result == kSuccess; ++i)
	{
		// The item, and before it the line it is bent along where that is bent itself, and so on (round in a ring: once).
		std::vector<UID> waiting;
		for (UID uid = bent[i]; lineOf.count(uid) != 0 && done.insert(uid).second; uid = lineOf[uid])
			waiting.push_back(uid);
		for (; !waiting.empty() && result == kSuccess; waiting.pop_back())
		{
			Piece piece;
			TakeUp(UIDRef(db, waiting.back()), piece);
			std::string because = WhyNot(piece, false);
			if (because.empty() && Anew(piece, lines, kMostKnots, because) && !Stands(piece))
			{
				if (step == nil)
					step = KESFormulaPath::BeginStep("Bend All Again", why);
				if (step == nil)
					return kFailure;
				result = Write(data, piece, because);
				if (result == kInvalidParameterError)
					result = kSuccess;		// that item alone is left as it is
				else if (result != kSuccess)
					why = because;
			}
			if (because.empty() || rows.size() >= kMostRows)
				continue;
			ScriptData object, words;
			object.SetObject(piece.script);
			PMString text;
			text.SetUTF8String(because);
			text.SetTranslatable(kFalse);
			words.SetPMString(text);
			ScriptListData row;
			row.push_back(object);
			row.push_back(words);
			rows.push_back(ScriptData(row));
		}
	}
	if (step != nil)
		result = End(step, result, why);
	if (result != kSuccess)
		return result;
	ScriptData answer;
	answer.SetList(rows);
	data->AppendReturnData(script, methodID, answer);
	return kSuccess;
}


/* GetBent
*/
ErrorCode KESBend::GetBent(const ScriptID& propID, IScriptRequestData* data, IScript* script)
{
	std::vector<UIDRef> items;
	size_t other = 0;
	PathItemsOf(::GetUIDRef(script), items, other);
	bool bent = false;
	for (size_t i = 0; i < items.size() && !bent; ++i)
		bent = Remembers(items[i]);
	ScriptData answer;
	answer.SetBoolean(bent ? kTrue : kFalse);
	data->AppendReturnData(script, propID, answer);
	return kSuccess;
}

// End, KESBend.cpp.
