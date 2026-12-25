//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - page items put somewhere (KESPutItems.h says what and why).
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESPutItems.h"

#include "ICommand.h"
#include "ICommandSequence.h"		// IAbortableCmdSeq - one step of the undo history a call
#include "IGeometry.h"
#include "IHierarchy.h"
#include "IPMMatrixListData.h"		// kSetPMMatrixCmdBoss's data: one matrix an item
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ITransform.h"
#include "CmdUtils.h"
#include "ErrorUtils.h"
#include "GenericID.h"				// kSetPMMatrixCmdBoss
#include "PersistUtils.h"			// GetUIDRef
#include "ScriptData.h"
#include "ScriptingID.h"			// kInvalidParameterError
#include "TransformUtils.h"			// InnerToPasteboardMatrix
#include "UIDList.h"

#include "KESItemSize.h"			// RulersZero, WhyLocked, HangsInText, BeyondPasteboard
#include "KESPlace.h"
#include "KESScriptingDefs.h"

#include <cmath>
#include <set>
#include <string>
#include <vector>

namespace
{

/** The most items one call takes. */
const size_t kMostItems = 2000;

/** An item given, with what placing it needs. */
struct Held
{
	UIDRef					ref;
	InterfacePtr<IScript>	script;
	PMMatrix				innerToParent;			///< as it stands now
	PMMatrix				parentToPasteboard;		///< its parent's (a spread's, a group's) frame on the pasteboard
	PMRect					innerBox;				///< its own box, with its stroke
};

KESPlace::Matrix Plain(const PMMatrix& m)
{
	KESPlace::Matrix out;
	out.a = ::ToDouble(m[0]);
	out.b = ::ToDouble(m[1]);
	out.c = ::ToDouble(m[2]);
	out.d = ::ToDouble(m[3]);
	out.tx = ::ToDouble(m[4]);
	out.ty = ::ToDouble(m[5]);
	return out;
}

PMMatrix Sdk(const KESPlace::Matrix& m)
{
	return PMMatrix(PMReal(m.a), PMReal(m.b), PMReal(m.c), PMReal(m.d), PMReal(m.tx), PMReal(m.ty));
}

bool Finite(const KESPlace::Matrix& m)
{
	return std::isfinite(m.a) && std::isfinite(m.b) && std::isfinite(m.c) && std::isfinite(m.d) && std::isfinite(m.tx) && std::isfinite(m.ty);
}

/** The items argument - a page item or an array of them - every one checked before anything moves: a page item of the same
	document as the first, given once, not anchored in text, not locked, not squashed flat. */
bool ReadItems(IScriptRequestData* data, std::vector<Held>& out, std::string& why)
{
	ScriptData given;
	if (data->ExtractRequestData(p_KESContentItems, given) != kSuccess || given.IsEmpty())
	{
		why = "give the items - a page item, or an array of them";
		return false;
	}
	// One page item, or an array of them - which the engine hands over as a list of objects or as a list of values:
	// ScriptData::GetObjectList reads all three, a nil object in the array staying nil (refused below, by its number). An
	// array holding what is no object does not come this far: InDesign refuses it by the parameter's type (measured 2026-12-13).
	ScriptList scripts;
	if (given.GetObjectList(scripts) != kSuccess || scripts.empty())
	{
		why = "give the items - a page item, or an array of them: none was given";
		return false;
	}
	if (scripts.size() > kMostItems)
	{
		why = "more than " + std::to_string(kMostItems) + " items were given - " + std::to_string(scripts.size());
		return false;
	}
	IDataBase* db = nil;
	std::set<UID> seen;
	for (size_t i = 0; i < scripts.size(); ++i)
	{
		const std::string which = "item " + std::to_string(i + 1);
		const UIDRef ref = (scripts[i] != nil) ? ::GetUIDRef(scripts[i]) : UIDRef();
		InterfacePtr<ITransform> transform(ref, UseDefaultIID());
		InterfacePtr<IGeometry> geometry(ref, UseDefaultIID());
		InterfacePtr<IHierarchy> hierarchy(ref, UseDefaultIID());
		if (ref.GetDataBase() == nil || transform == nil || geometry == nil || hierarchy == nil)
		{
			why = which + " is no page item";
			return false;
		}
		if (db == nil)
			db = ref.GetDataBase();
		else if (ref.GetDataBase() != db)
		{
			why = which + " is of another document than item 1";
			return false;
		}
		if (!seen.insert(ref.GetUID()).second)
		{
			why = which + " was given twice - each item once";
			return false;
		}
		// ANCHORED IN TEXT, ITSELF OR WHAT IT IS IN (2026-12-13): only the item's own anchor was asked, and a member of an
		//  anchored group was put where its row said - the group grew past its frame and the text went overset.
		if (KESItemSize::HangsInText(ref))
		{
			why = which + " stands in text (it is anchored there, or a group or a frame it is in is): it goes where its text goes";
			return false;
		}
		const std::string locked = KESItemSize::WhyLocked(ref);
		if (!locked.empty())
		{
			why = which + " cannot be moved: " + locked;
			return false;
		}
		Held one;
		one.ref = ref;
		one.script = scripts[i];
		one.innerToParent = transform->GetInnerToParentMatrix();
		if (one.innerToParent.IsSingular())
		{
			why = which + " is squashed flat (its width or height is 0): it cannot be turned";
			return false;
		}
		// A point times the left matrix first: parent -> the item's own frame -> the pasteboard.
		one.parentToPasteboard = one.innerToParent.Inverse() * ::InnerToPasteboardMatrix(geometry);
		one.innerBox = geometry->GetStrokeBoundingBox();
		out.push_back(one);
	}
	return true;
}

PMPoint Middle(const PMRect& box)
{
	return PMPoint((box.Left() + box.Right()) / 2, (box.Top() + box.Bottom()) / 2);
}

/** Whether the item, at this matrix to its parent, stands where InDesign keeps things: every corner of its box a number, and
	none more than a pasteboard beyond its spread's (KESItemSize::BeyondPasteboard). kSetPMMatrixCmdBoss asks nothing -
	measured 2026-12-13: it put a rectangle at 1e300 pt. */
bool Stands(const Held& item, const PMMatrix& innerToParent)
{
	if (!Finite(Plain(innerToParent)))
		return false;
	const PMMatrix innerToPasteboard = innerToParent * item.parentToPasteboard;
	PMPoint corners[4] = { item.innerBox.LeftTop(), item.innerBox.RightTop(), item.innerBox.RightBottom(), item.innerBox.LeftBottom() };
	for (int32 i = 0; i < 4; ++i)
		innerToPasteboard.Transform(&corners[i]);
	return !KESItemSize::BeyondPasteboard(item.ref, corners, 4);
}

/** Every item's new matrix to its parent, set by ONE command: one undo step, however many items. */
ErrorCode SetMatrices(const std::vector<Held>& items, const std::vector<PMMatrix>& innerToParent, std::string& why)
{
	InterfacePtr<ICommand> command(CmdUtils::CreateCommand(kSetPMMatrixCmdBoss));
	InterfacePtr<IPMMatrixListData> list(command, IID_IPMMATRIXLISTDATA);
	if (command == nil || list == nil)
	{
		why = "InDesign's command that sets an item's matrix could not be made";
		return kFailure;
	}
	PMMatrixCollection all;
	UIDList uids(items.front().ref.GetDataBase());
	for (size_t i = 0; i < items.size(); ++i)
	{
		all.push_back(innerToParent[i]);
		uids.Append(items[i].ref.GetUID());
	}
	list->Set(all);
	command->SetItemList(uids);
	const ErrorCode result = CmdUtils::ProcessCommand(command);
	if (result != kSuccess)
		why = "InDesign did not move the items (its error " + std::to_string(static_cast<int>(result)) + ": "
			  + ErrorUtils::PMGetErrorString(result).GetUTF8String() + ")";
	return result;
}

/** The new matrix to its parent: the item as `innerToPasteboard` puts it, turned by `turn` degrees about where its middle
	stands and that point put at `to` - every number on the pasteboard. */
PMMatrix Moved(const Held& item, const PMMatrix& innerToPasteboard, const PMPoint& to, double turn)
{
	PMPoint middle = Middle(item.innerBox);
	innerToPasteboard.Transform(&middle);
	const KESPlace::Matrix placed = KESPlace::Placed(Plain(innerToPasteboard), ::ToDouble(middle.X()), ::ToDouble(middle.Y()),
														   ::ToDouble(to.X()), ::ToDouble(to.Y()), turn);
	return Sdk(placed) * item.parentToPasteboard.Inverse();		// own frame -> pasteboard -> parent
}

/** The door's work as ONE named step of the undo history: `work` runs inside an abortable sequence, which is ended when it
	succeeds and aborted - everything it did taken back - when it fails. */
template <typename Work>
ErrorCode OneStep(const char* name, std::string& why, Work work)
{
	// NOTHING IS BEGUN UNDER A SET GLOBAL ERROR - a command processed under one ends in a protective shutdown (CmdUtils.h).
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this, so no command is run";
		return kFailure;
	}
	IAbortableCmdSeq* const sequence = CmdUtils::BeginAbortableCmdSeq("KESPutItems");
	if (sequence == nil)
	{
		why = "InDesign's command sequence could not be begun";
		return kFailure;
	}
	PMString title(name);
	title.SetTranslatable(kFalse);
	sequence->SetName(title);
	const ErrorCode result = work();
	if (result != kSuccess)
		CmdUtils::AbortCommandSequence(sequence);
	else
		CmdUtils::EndCommandSequence(sequence);
	return result;
}

}	// namespace


ErrorCode KESPutItems::PutEach(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	(void)methodID;
	(void)script;
	std::vector<Held> items;
	if (!ReadItems(data, items, why))
		return kInvalidParameterError;

	ScriptData given;
	ScriptListData rows;
	if (data->ExtractRequestData(p_KESColorsPlaces, given) != kSuccess || given.GetList(rows) != kSuccess || rows.size() != items.size())
	{
		why = "give the places - an array of [x, y, angle], one for each item (" + std::to_string(items.size()) + "), as kesPointsAlong gives them";
		return kInvalidParameterError;
	}
	std::vector<PMMatrix> matrices;
	for (size_t i = 0; i < items.size(); ++i)
	{
		const std::string which = "place " + std::to_string(i + 1);
		ScriptListData row;
		PMReal x, y, angle;
		if (rows[i].GetList(row) != kSuccess || row.size() != 3
			|| row[0].GetUnit(&x, ScriptData::kXCoordinate, items[i].script, data->GetRequestContext()) != kSuccess
			|| row[1].GetUnit(&y, ScriptData::kYCoordinate, items[i].script, data->GetRequestContext()) != kSuccess
			|| row[2].GetPMReal(&angle) != kSuccess
			|| !std::isfinite(::ToDouble(x)) || !std::isfinite(::ToDouble(y)) || !std::isfinite(::ToDouble(angle)))
		{
			why = which + " is not [x, y, angle] - two lengths as the rulers give them and an angle in degrees";
			return kInvalidParameterError;
		}
		PMPoint zero;
		if (!KESItemSize::RulersZero(items[i].ref, zero, why))
			return kFailure;
		const PMMatrix now = items[i].innerToParent * items[i].parentToPasteboard;
		const double turn = ::ToDouble(angle) - KESPlace::TurnOf(Plain(now));
		matrices.push_back(Moved(items[i], now, PMPoint(x + zero.X(), y + zero.Y()), turn));
		if (!Stands(items[i], matrices.back()))
		{
			why = which + " puts its item beyond the pasteboard, or nowhere a number can say - nothing moved";
			return kInvalidParameterError;
		}
	}
	return OneStep("Put Each", why, [&]() { return SetMatrices(items, matrices, why); });
}
