//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign - which page an item stands on, what a shape is called, its label and its name. See
//  KESTouchedPages.h. (The page lookup was measured in KIDMCPPixelRun, until 2026-10-12 - its history is in git.)
//
//  NOTHING THAT TRAVELS TO THE CALLER CARRIES A NON-ASCII CHARACTER - only the comments do.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESTouchedPages.h"

// Interface includes:
#include "IApplication.h"			// IScriptVersionInfo - ShapeWord's request context
#include "IDataBase.h"				// GetClass - "is this UID still there, and what is it?"
#include "IFrameList.h"				// the frames of one story = the pages text can spill onto
#include "IHierarchy.h"				// GetSpreadUID / what GetOwnerPageUID takes
#include "ILayoutUtils.h"			// GetOwnerPageUID - any page item -> its page
#include "IParcelList.h"			// GetParcelFrameUID - the column a parcel is set in
#include "IPageItemTypeUtils.h"		// IsGroup / IsTextFrame - ShapeWord
#include "IPathGeometry.h"			// ShapeWord - the path the shape is read from
#include "IPathUtils.h"				// IsLine / IsRectangle / IsOval / IsPolygon
#include "IPageItemName.h"			// GetPageItemName - NameOf (expect matches a page item's name, 2026-11-03)
#include "IScript.h"				// GetObjectInfo - ShapeWord asks the DOM its own class (2026-12-17)
#include "IScriptLabel.h"
#include "IScriptManager.h"			// the ExtendScript manager - the request context ShapeWord asks under
#include "IScriptUtils.h"			// QueryScriptManager
#include "IScriptVersionInfo.h"		// GetCurrentScriptDOMVersion
#include "ScriptingID.h"			// IID_ISCRIPTPERSIST - LabelOf (a page item carries IScript, not a bare IScriptLabel)
#include "ITextFrameColumn.h"		// QueryTextModel, from a frame in a frame list
#include "ITextModel.h"				// QueryFrameList - the story -> its frames
#include "ITextParcelList.h"		// GetParcelContaining - the parcel a character is set in
#include "ITOPSplineData.h"			// GetMainSplineItemUID - the path a story on a path runs on (HolderOfStory)
#include "ITextUtils.h"				// GetPageUIDRef - the purpose-built text-frame route

// General includes:
#include "GroupID.h"				// kGroupItemBoss - ShapeWord
#include "JavaScriptID.h"			// kJavaScriptMgrBoss - ShapeWord
#include "ParcelKey.h"
#include "PersistUtils.h"			// ::GetDataBase
#include "PMLocaleId.h"
#include "ScriptInfo.h"				// RequestContext / ObjectScriptElement - ShapeWord
#include "PMString.h"
#include "SplineID.h"				// kSplineItemBoss - ShapeWord
#include "TextOnPathID.h"			// kTOPSplineItemBoss - HolderOfStory
#include "SpreadID.h"				// kPageBoss - what an owner UID has to be to be a page
#include "Utils.h"

#include <cstdlib>					// strtoul - the "u<hex>" keys


UID KESTouchedPages::PageOfItem(IDataBase* db, UID uid)
{
	if (db == nil || uid == kInvalidUID)
		return kInvalidUID;

	// GetClass answers kInvalidClass for a UID that was deleted (IDataBase.h) - the cheap existence
	// test everything below depends on.
	const ClassID what = db->GetClass(uid);
	if (what == kInvalidClass)
		return kInvalidUID;
	if (what == kPageBoss)
		return uid;

	// Text on a path: its frame and the spline that holds it have no place of their own on the spread - the path it runs on has.
	{
		UID at = uid;
		ClassID cls = what;
		for (int level = 0; level < 2 && (cls == kTOPFrameItemBoss || cls == kMultiColumnItemBoss); ++level)
		{
			InterfacePtr<IHierarchy> inside(db, at, UseDefaultIID());
			at = (inside != nil) ? inside->GetParentUID() : kInvalidUID;
			cls = (at != kInvalidUID) ? db->GetClass(at) : ClassID(kInvalidClass);
		}
		if (cls == kTOPSplineItemBoss)
		{
			InterfacePtr<ITOPSplineData> top(db, at, UseDefaultIID());
			const UID path = (top != nil) ? top->GetMainSplineItemUID() : kInvalidUID;
			if (path != kInvalidUID && db->GetClass(path) == kSplineItemBoss)
				return PageOfItem(db, path);
		}
	}

	// Not (yet) under a spread: asked nothing - see the header.
	{
		InterfacePtr<IHierarchy> placed(db, uid, UseDefaultIID());
		if (placed != nil && placed->GetSpreadUID() == kInvalidUID)
			return kInvalidUID;
	}

	// The text route only for what it is documented to take: an object that carries ITextFrameColumn.
	{
		InterfacePtr<ITextFrameColumn> column(db, uid, UseDefaultIID());
		Utils<ITextUtils> textUtils;
		if (column != nil && textUtils.Exists())
		{
			const UIDRef pageRef = textUtils->GetPageUIDRef(UIDRef(db, uid));
			if (pageRef.GetUID() != kInvalidUID && db->GetClass(pageRef.GetUID()) == kPageBoss)
				return pageRef.GetUID();
		}
	}

	InterfacePtr<IHierarchy> hier(db, uid, UseDefaultIID());
	Utils<ILayoutUtils> layoutUtils;
	if (hier != nil && layoutUtils.Exists())
	{
		const UID owner = layoutUtils->GetOwnerPageUID(hier);
		if (owner != kInvalidUID && db->GetClass(owner) == kPageBoss)
			return owner;
	}

	return kInvalidUID;
}


UID KESTouchedPages::OutermostFrame(IDataBase* db, UID uid)
{
	UID item = uid;
	for (int k = 0; db != nil && k < 12; ++k)
	{
		InterfacePtr<IHierarchy> inside(db, item, UseDefaultIID());
		const UID holder = (inside != nil) ? inside->GetParentUID() : kInvalidUID;
		if (holder == kInvalidUID || db->GetClass(holder) != kSplineItemBoss)
			break;
		item = holder;
	}
	return item;
}


UID KESTouchedPages::PageOfText(ITextModel* model, TextIndex at)
{
	IDataBase* const db = (model != nil) ? ::GetDataBase(model) : nil;
	if (db == nil || at < 0 || at > model->TotalLength())
		return kInvalidUID;
	InterfacePtr<ITextParcelList> tpl(model->QueryTextParcelList(at));
	InterfacePtr<IParcelList> pl(tpl, UseDefaultIID());
	if (tpl == nil || pl == nil)
		return kInvalidUID;
	ParcelKey key = tpl->GetParcelContaining(at);
	if (!key.IsValid() && at > 0)
		key = tpl->GetParcelContainingLeanLeft(at);
	if (!key.IsValid())
		return kInvalidUID;
	const UID column = pl->GetParcelFrameUID(key);
	return (column != kInvalidUID) ? PageOfItem(db, column) : kInvalidUID;
}


namespace {

/** The DOM's own class of a page item - "Rectangle", "TextFrame", ... - or "" when the DOM gives none.
	THE DOM'S CLASS IS KEPT WITH THE ITEM, NOT READ FROM ITS PATH (2026-12-17, measured on 20 items with
	 a probe): a rectangle plotted into (an open path), rounded, given three
	 points, converted to a triangle or an oval, joined by Pathfinder's Add or made a compound path is still a Rectangle; a
	 polygon given four right angles is still a Polygon, an oval given three points still an Oval. Only its content moves it:
	 an oval made a text frame is a TextFrame. The path's shape named 7 of 15 otherwise ("GraphicLine", "PageItem").
	 ExtendScript's request context, as the probe and KESIndex ask (Python's DOM gives the same names). */
std::string DomClassOf(IDataBase* db, UID uid)
{
	InterfacePtr<IScript> script(db, uid, UseDefaultIID());
	if (script == nil)
		return std::string();
	Utils<IScriptUtils> scriptUtils;
	InterfacePtr<IScriptManager> js(scriptUtils.Exists() ? scriptUtils->QueryScriptManager(kJavaScriptMgrBoss) : nil);
	InterfacePtr<IApplication> app(GetExecutionContextSession()->QueryApplication());
	InterfacePtr<IScriptVersionInfo> versions(app, UseDefaultIID());
	if (js == nil || versions == nil)
		return std::string();
	const ScriptInfo::RequestContext context(js, versions->GetCurrentScriptDOMVersion(), PMLocaleId());
	const ScriptInfo::ObjectScriptElement* const element = script->GetObjectInfo(context);
	if (element == nil)
		return std::string();
	// (Through its base: ObjectScriptElement hides the context's form - KESAllValues' ObjectName.)
	PMString name = static_cast<const ScriptInfo::BaseScriptInfo*>(element)->GetFormattedName(context, kObjectElement);
	name.SetTranslatable(kFalse);
	return name.GetUTF8String().c_str();
}

}	// namespace


std::string KESTouchedPages::DomWord(IDataBase* db, UID uid)
{
	return (db != nil && uid != kInvalidUID && db->IsValidUID(uid)) ? DomClassOf(db, uid) : std::string();
}


std::string KESTouchedPages::ShapeWord(IDataBase* db, UID uid)
{
	if (db == nil || uid == kInvalidUID)
		return std::string();
	const ClassID cls = db->GetClass(uid);
	if (cls != kSplineItemBoss && cls != kGroupItemBoss)
		return std::string();

	const std::string dom = DomClassOf(db, uid);
	if (!dom.empty())
		return dom;

	// What the DOM did not name, guessed from the path as before 2026-12-17.
	const UIDRef ref(db, uid);
	Utils<IPageItemTypeUtils> types;
	if (types.Exists() && types->IsGroup(ref))
		return "Group";
	if (types.Exists() && types->IsTextFrame(ref))
		return "TextFrame";

	// IN THIS ORDER: a rectangle is also a polygon ("a closed path with only line segments" - IPathUtils.h).
	InterfacePtr<IPathGeometry> path(db, uid, UseDefaultIID());
	Utils<IPathUtils> paths;
	if (path != nil && paths.Exists())
	{
		if (paths->IsLine(path))
			return "GraphicLine";
		if (paths->IsRectangle(path))
			return "Rectangle";
		if (paths->IsOval(path))
			return "Oval";
		if (paths->IsPolygon(path))
			return "Polygon";
		// AN OPEN PATH IS A GraphicLine, as the DOM names it, whatever its points (2026-11-02, used for a recording: a line of
		//  three points read "PageItem" - IsLine is a straight one of two).
		if (path->GetNumPaths() > 0 && !path->IsPathClosed(0))
			return "GraphicLine";
	}
	return "PageItem";
}


std::string KESTouchedPages::LabelOf(IDataBase* db, UID uid)
{
	if (db == nil || uid == kInvalidUID)
		return std::string();
	InterfacePtr<IScript> script(db, uid, UseDefaultIID());
	if (script != nil)
	{
		PMString tag = script->GetTag();
		tag.SetTranslatable(kFalse);
		return tag.GetUTF8String();
	}
	// A table's script object is a proxy, and kTableModelBoss has no IID_ISCRIPT: what holds its label answers to IID_ISCRIPTPERSIST (measured 2026-11-01; no header gives its type, and it is an IScriptLabel).
	InterfacePtr<IScriptLabel> label(db, uid, IID_ISCRIPTPERSIST);
	if (label == nil)
		return std::string();
	PMString tag = label->GetTag();
	tag.SetTranslatable(kFalse);
	return tag.GetUTF8String();
}


namespace
{
/* The page item a story's first frame stands in - the frame, up its column to its spline - or kInvalidUID. TEXT ON A PATH
   (2026-11-03, measured with a probe): its frame
   stands kTOPFrameItemBoss > kMultiColumnItemBoss > kTOPSplineItemBoss > the spread layer - the path a person drew and
   labelled is not above it at all; the text's own spline names it (ITOPSplineData::GetMainSplineItemUID). A run_extendscript
   expect= naming the path's label read the path's story as NOT EXPECTED until then. */
UID HolderOfStory(IDataBase* db, UID story)
{
	if (db == nil || story == kInvalidUID)
		return kInvalidUID;
	InterfacePtr<ITextModel> model(db, story, UseDefaultIID());
	InterfacePtr<IFrameList> frames((model != nil) ? model->QueryFrameList() : nil);
	if (frames == nil || frames->GetFrameCount() == 0)
		return kInvalidUID;
	UID at = frames->GetNthFrameUID(0);
	for (int level = 0; level < 4 && at != kInvalidUID; ++level)
	{
		const ClassID cls = db->GetClass(at);
		if (cls == kSplineItemBoss)
			return at;
		if (cls == kTOPSplineItemBoss)
		{
			InterfacePtr<ITOPSplineData> top(db, at, UseDefaultIID());
			const UID path = (top != nil) ? top->GetMainSplineItemUID() : kInvalidUID;
			return (path != kInvalidUID && db->IsValidUID(path)) ? path : kInvalidUID;
		}
		InterfacePtr<IHierarchy> hier(db, at, UseDefaultIID());
		at = (hier != nil) ? hier->GetParentUID() : kInvalidUID;
	}
	return kInvalidUID;
}
}	// anonymous namespace

std::string KESTouchedPages::LabelOfStory(IDataBase* db, UID story)
{
	const UID holder = HolderOfStory(db, story);
	return (holder != kInvalidUID) ? LabelOf(db, holder) : std::string();
}


UID KESTouchedPages::HolderOf(IDataBase* db, UID story)
{
	if (db == nil || story == kInvalidUID || !db->IsValidUID(story))
		return kInvalidUID;
	InterfacePtr<ITextModel> model(db, story, UseDefaultIID());
	return (model != nil) ? HolderOfStory(db, story) : kInvalidUID;
}


std::string KESTouchedPages::NameOf(IDataBase* db, UID uid)
{
	if (db == nil || uid == kInvalidUID || !db->IsValidUID(uid))
		return std::string();
	UID at = uid;
	// A story is named by the page item it starts in - its frame's spline, or the path its text runs on (HolderOfStory). (Until
	// 2026-11-03 a walk that found no kSplineItemBoss in four levels read the name of whatever it had reached.)
	InterfacePtr<ITextModel> model(db, uid, UseDefaultIID());
	if (model != nil)
	{
		at = HolderOfStory(db, uid);
		if (at == kInvalidUID)
			return std::string();
	}
	InterfacePtr<IPageItemName> name(db, at, UseDefaultIID());
	if (name == nil)
		return std::string();
	PMString text = name->GetPageItemName();
	// (InDesign's own names of the states of a button or a field are kept as their keys, and the panels show the words)
	const std::string kept = text.GetUTF8String().c_str();
	if (kept.compare(0, 4, "$$$/") == 0)
	{
		PMString key(kept.c_str(), PMString::kTranslateDuringCall);
		return key.GetUTF8String();
	}
	text.SetTranslatable(kFalse);
	return kept;
}


bool KESTouchedPages::UidFromKey(const std::string& key, UID& out)
{
	if (key.size() < 2 || (key[0] != 'u' && key[0] != 'U'))
		return false;

	char* end = nil;
	const unsigned long value = ::strtoul(key.c_str() + 1, &end, 16);
	if (end == nil || *end != '\0' || value == 0)
		return false;

	out = UID(static_cast<uint32>(value));
	return true;
}


// End, KESTouchedPages.cpp.
