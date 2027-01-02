//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - where an item stands on its page: KESPagePlace.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "ErrorUtils.h"
#include "IGeometry.h"
#include "IGeometryFacade.h"			// GetItemBounds - a group's box too
#include "IHierarchy.h"
#include "IScript.h"
#include "IScriptEngine.h"
#include "IScriptRequestData.h"
#include "IScriptRequestHandler.h"
#include "IScriptUtils.h"
#include "PersistUtils.h"				// ::GetUIDRef
#include "RequestContext.h"
#include "ScriptData.h"
#include "ScriptingDefs.h"				// p_GeometricBounds
#include "ScriptingID.h"				// kInvalidParameterError
#include "SpreadID.h"					// kPageBoss
#include "TransformUtils.h"				// InnerToPasteboardMatrix
#include "Utils.h"

#include "KESItemSize.h"				// ComposeAnchor, HangsInText
#include "KESPagePlace.h"
#include "KESScriptingDefs.h"
#include "KESTouchedPages.h"			// PageOfItem

#include <cmath>

namespace
{

/** The four sides as geometricBounds orders them: top, left, bottom, right. */
struct Sides
{
	double	fAt[4];
};

Sides SidesOf(const PMRect& box)
{
	const Sides s = { { ::ToDouble(box.Top()), ::ToDouble(box.Left()), ::ToDouble(box.Bottom()), ::ToDouble(box.Right()) } };
	return s;
}

ScriptData::UnitType AxisOf(int32 side)
{
	return (side % 2 == 0) ? ScriptData::kYCoordinate : ScriptData::kXCoordinate;
}

/** An item and the page it is asked of. */
struct Asked
{
	UIDRef	fItem;
	UIDRef	fPage;
};

UID SpreadOf(const UIDRef& ref)
{
	InterfacePtr<IHierarchy> hierarchy(ref, UseDefaultIID());
	return (hierarchy != nil) ? hierarchy->GetSpreadUID() : kInvalidUID;
}

/** The item, composed to where it stands, and the page given - its own when none is. */
bool AskedOf(IScriptRequestData* data, IScript* script, Asked& out, std::string& why)
{
	out.fItem = ::GetUIDRef(script);
	IDataBase* const db = out.fItem.GetDataBase();
	KESItemSize::ComposeAnchor(out.fItem);
	InterfacePtr<IGeometry> geometry(out.fItem, UseDefaultIID());
	if (db == nil || geometry == nil)
	{
		why = "this is no page item";
		return false;
	}
	ScriptData given;
	const bool answered = data->ExtractRequestData(p_KESOverridePage, given) == kSuccess && !given.IsEmpty();
	InterfacePtr<IScript> page((answered && given.GetType() == ScriptData::s_object) ? given.QueryObject() : nil);
	const bool named = page != nil || (answered && given.GetType() != ScriptData::s_object);		// (an object that is none: left out)
	out.fPage = (page != nil) ? ::GetUIDRef(page) : UIDRef(db, KESTouchedPages::PageOfItem(db, out.fItem.GetUID()));
	// (a page's name comes as far as this: InDesign lets a string by where an object is declared)
	if (named && (page == nil || out.fPage.GetDataBase() != db || db->GetClass(out.fPage.GetUID()) != kPageBoss))
	{
		why = "page is a page of this item's document (document.pages[n])";
		return false;
	}
	if (out.fPage.GetUID() == kInvalidUID)
	{
		why = "this item stands on no page - give the page to count from";
		return false;
	}
	if (SpreadOf(out.fItem) != SpreadOf(out.fPage))
	{
		why = "the page is of another spread than this item - item.move(page) first";
		return false;
	}
	return true;
}

/** Where the item stands, from its page's top left corner, in points. */
Sides StandsAt(const Asked& asked)
{
	InterfacePtr<IGeometry> page(asked.fPage, UseDefaultIID());
	const Sides on = SidesOf(page->GetPathBoundingBox(::InnerToPasteboardMatrix(page)));
	Sides s = SidesOf(Utils<Facade::IGeometryFacade>()->GetItemBounds(asked.fItem, Transform::PasteboardCoordinates(), Geometry::PathBounds()));
	for (int32 i = 0; i < 4; ++i)
		s.fAt[i] -= on.fAt[i % 2];
	return s;
}

void Answer(ScriptID methodID, IScriptRequestData* data, IScript* script, const Sides& sides)
{
	ScriptListData list;
	for (int32 i = 0; i < 4; ++i)
	{
		ScriptData one;
		one.SetUnit(PMReal(sides.fAt[i]), AxisOf(i), script, data->GetRequestContext());
		list.push_back(one);
	}
	data->AppendReturnData(script, methodID, ScriptData(list));
}

}	// anonymous namespace


ErrorCode KESPagePlace::Read(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	Asked asked;
	if (!AskedOf(data, script, asked, why))
		return kInvalidParameterError;
	Answer(methodID, data, script, StandsAt(asked));
	return kSuccess;
}


ErrorCode KESPagePlace::Put(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	Asked asked;
	if (!AskedOf(data, script, asked, why))
		return kInvalidParameterError;
	if (KESItemSize::HangsInText(asked.fItem))
	{
		why = "this item is anchored in text, and its text puts it where it stands";
		return kInvalidParameterError;
	}

	ScriptData given;
	ScriptListData wanted;
	const bool list = data->ExtractRequestData(p_KESPixelBounds, given) == kSuccess && given.GetList(wanted) == kSuccess;
	const Sides now = StandsAt(asked);
	Sides by = { { 0.0, 0.0, 0.0, 0.0 } };
	bool whole = list && (wanted.size() == 2 || wanted.size() == 4);
	for (int32 i = 0; whole && i < 4; ++i)
	{
		PMReal at = 0;
		const int32 from = (wanted.size() == 2) ? i % 2 : i;
		whole = wanted[from].GetUnit(&at, AxisOf(i), script, data->GetRequestContext()) == kSuccess && std::isfinite(::ToDouble(at));
		by.fAt[i] = ::ToDouble(at) - now.fAt[from];
	}
	if (!whole)
	{
		why = "bounds are [top, left, bottom, right] from the page's top left corner, or [top, left] to move the item as it is - in the "
			  "script's units, or strings with a unit (\"20mm\")";
		return kInvalidParameterError;
	}

	// As much as is wanted, added to geometricBounds as it reads now: wherever the rulers count from, a step is a step.
	InterfacePtr<IScriptEngine> engine(data->GetRequestContext().QueryScriptEngine());
	Utils<IScriptUtils> utils;
	InterfacePtr<IScriptRequestHandler> handler(utils.Exists() ? utils->QueryScriptRequestHandler(data->GetRequestContext()) : nil);
	InterfacePtr<IScriptRequestData> read(engine != nil ? engine->CreateScriptRequestData() : nil);
	InterfacePtr<IScriptRequestData> write(engine != nil ? engine->CreateScriptRequestData() : nil);
	why = "geometricBounds could not be asked of this item";
	if (handler == nil || read == nil || write == nil)
		return kFailure;
	read->SetRequestContext(data->GetRequestContext());
	write->SetRequestContext(data->GetRequestContext());
	const ScriptID bounds(p_GeometricBounds);
	ScriptListData stands;
	if (handler->DoGetProperty(script, bounds, read) != kSuccess || read->GetNumReturnData(script) == 0
		|| read->GetNthReturnData(script, 0).GetErrorCode() != kSuccess || read->GetNthReturnData(script, 0).GetReturnValue().GetList(stands) != kSuccess
		|| stands.size() != 4)
	{
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		return kFailure;
	}
	ScriptListData put;
	for (int32 i = 0; i < 4; ++i)
	{
		PMReal at = 0;
		if (stands[i].GetUnit(&at, AxisOf(i), script, data->GetRequestContext()) != kSuccess)
			return kFailure;
		ScriptData one;
		one.SetUnit(at + PMReal(by.fAt[i]), AxisOf(i), script, data->GetRequestContext());
		put.push_back(one);
	}
	ErrorCode err = write->InsertRequestData(bounds, ScriptData(put));
	if (err == kSuccess)
		err = handler->DoSetProperty(script, bounds, write);
	PMString said;
	if (write->GetNumReturnData(script) > 0)
	{
		said = write->GetNthReturnData(script, 0).GetErrorString();
		if (err == kSuccess)
			err = write->GetNthReturnData(script, 0).GetErrorCode();
	}
	if (err != kSuccess)
	{
		if (said.IsEmpty())
			said = ErrorUtils::PMGetErrorString(err);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		why = "InDesign refused it: " + std::string(said.GetUTF8String().c_str());
		return kFailure;
	}
	why.clear();
	Answer(methodID, data, script, StandsAt(asked));
	return kSuccess;
}

// End, KESPagePlace.cpp.
