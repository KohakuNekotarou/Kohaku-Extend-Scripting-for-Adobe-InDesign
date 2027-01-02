//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - the text a script holds. See KESKeptText.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IScript.h"
#include "ITextModel.h"
#include "ITextScriptUtils.h"

// General includes:
#include "ErrorUtils.h"
#include "PersistUtils.h"		// GetDataBase
#include "RangeData.h"
#include "ScriptInfo.h"
#include "ScriptingDefs.h"
#include "Utils.h"

#include <algorithm>
#include <unordered_map>
#include <vector>

// Project includes:
#include "KESKeptText.h"
#include "KESWire.h"

namespace
{
	const size_t kMostKept = 20000;

	struct Kept
	{
		IScript*	object;			// a reference held here
		IDataBase*	db;				// compared only: which document it is of
		ScriptID	type;			// the class it was answered as
		TextIndex	from, to;		// where it stood when it was kept
		bool		wasEmpty;		// no character of its own from the first: an insertion point, an empty cell's text
	};
	std::unordered_map<long long, Kept> gKept;
	long long gLast = 0;
	int gUnkept = 0;
	bool gWrittenAfter = false;		// a request that may have changed a document came after them

	// The classes whose objects are a range of characters. (A TextColumn is a place, whatever text stands in it.)
	ScriptID TypeOf(const std::string& className)
	{
		static const struct { const char* name; ScriptID type; } kTypes[] =
		{
			{ "Text", c_Text }, { "Character", c_Character }, { "Word", c_Word }, { "Line", c_Line }, { "Paragraph", c_Paragraph },
			{ "TextStyleRange", c_TextStyleRange }, { "InsertionPoint", c_InsertionPoint }
		};
		for (const auto& one : kTypes)
			if (className == one.name)
				return one.type;
		return ScriptID();
	}

	// Where a text object stands now: false when its story is gone.
	bool RangeOf(const ScriptInfo::RequestContext& context, IScript* object, TextIndex& from, TextIndex& to)
	{
		if (object->HasBeenDeleted(context))
			return false;
		const RangeData range = Utils<ITextScriptUtils>()->GetScriptTextRange(object);
		from = range.Start(nil);
		to = range.End();
		return true;
	}

	Kept* Of(long long number)
	{
		const std::unordered_map<long long, Kept>::iterator found = gKept.find(number);
		return (found != gKept.end()) ? &found->second : nullptr;
	}
}

long long KESKeptText::Keep(IScript* object, const std::string& className)
{
	const ScriptID type = TypeOf(className);
	if (object == nil || type == ScriptID() || !Utils<ITextScriptUtils>())
		return 0;
	InterfacePtr<ITextModel> model(Utils<ITextScriptUtils>()->QueryTextModel(object));
	if (model == nil)
		return 0;
	if (gKept.size() >= kMostKept)
	{
		++gUnkept;
		return 0;
	}
	Kept one;
	const RangeData range = Utils<ITextScriptUtils>()->GetScriptTextRange(object);
	one.from = range.Start(nil);
	one.to = range.End();
	one.wasEmpty = one.from == one.to;
	one.type = type;
	one.db = ::GetDataBase(model);
	one.object = object;
	object->AddRef();
	gKept[++gLast] = one;
	return gLast;
}

KESKeptText::State KESKeptText::Find(const ScriptInfo::RequestContext& context, long long number, IScript*& out)
{
	out = nil;
	Kept* const one = Of(number);
	if (one == nullptr)
		return kUnknown;
	TextIndex from = 0, to = 0;
	if (!RangeOf(context, one->object, from, to) || (from == to && !one->wasEmpty))
		return kGone;
	// An object whose text was deleted and brought back - an Undo - came back an InsertionPoint of those characters.
	const ScriptInfo::ObjectScriptElement* const itsClass = one->object->GetObjectInfo(context);
	if (itsClass != nil && itsClass->GetScriptID() != one->type)
		one->object->SetObjectType(one->type, context);
	out = one->object;
	out->AddRef();
	return kStands;
}

bool KESKeptText::Moved(const ScriptInfo::RequestContext& context, long long number)
{
	const Kept* const one = Of(number);
	TextIndex from = 0, to = 0;
	return one != nullptr && RangeOf(context, one->object, from, to) && (from != one->from || to != one->to);
}

bool KESKeptText::Same(const ScriptInfo::RequestContext& context, long long one, long long other)
{
	const Kept* const a = Of(one);
	const Kept* const b = Of(other);
	TextIndex from = 0, to = 0, otherFrom = 0, otherTo = 0;
	if (a == nullptr || b == nullptr || !(a->type == b->type) || !RangeOf(context, a->object, from, to) || !RangeOf(context, b->object, otherFrom, otherTo)
		|| from != otherFrom || to != otherTo)
		return false;
	InterfacePtr<ITextModel> itsModel(Utils<ITextScriptUtils>()->QueryTextModel(a->object));
	InterfacePtr<ITextModel> otherModel(Utils<ITextScriptUtils>()->QueryTextModel(b->object));
	return itsModel != nil && otherModel != nil && ::GetUIDRef(itsModel) == ::GetUIDRef(otherModel);
}

void KESKeptText::LetGo(long long number)
{
	const std::unordered_map<long long, Kept>::iterator found = gKept.find(number);
	if (found == gKept.end())
		return;
	IScript* const object = found->second.object;
	gKept.erase(found);
	object->Release();
}

void KESKeptText::LetGo(const KESWire& answer)
{
	if (answer.kind == KESWire::kObject && answer.i != 0)
		LetGo(answer.i);
	for (const KESWire& one : answer.items)
		LetGo(one);
}

void KESKeptText::Forget(IDataBase* closing)
{
	std::vector<IScript*> going;
	for (std::unordered_map<long long, Kept>::iterator one = gKept.begin(); one != gKept.end(); )
	{
		if (closing != nil && one->second.db != closing)
		{
			++one;
			continue;
		}
		going.push_back(one->second.object);
		one = gKept.erase(one);
	}
	for (IScript* const object : going)
		object->Release();
}

void KESKeptText::NoteWrite()
{
	gWrittenAfter = gUnkept > 0;
}

int KESKeptText::TakeUnkept()
{
	const int was = gWrittenAfter ? gUnkept : 0;
	gUnkept = 0;
	gWrittenAfter = false;
	return was;
}

bool KESKeptText::Written::Writes(const std::string& operation, const std::string& member, const KESWire& given)
{
	if (operation == "call")
		return member.compare(0, 6, "change") == 0;
	return member == "contents" || (member == "properties" && std::find(given.names.begin(), given.names.end(), "contents") != given.names.end());
}

KESKeptText::Written::Written(const ScriptInfo::RequestContext& context, long long number)
	: fContext(context), fNumber(0), fModel(nil), fFrom(0), fLength(0), fThread(0)
{
	const Kept* const one = Of(number);
	TextIndex from = 0, to = 0;
	if (one == nullptr || !RangeOf(context, one->object, from, to))
		return;
	fModel = Utils<ITextScriptUtils>()->QueryTextModel(one->object);
	if (fModel == nil)
		return;
	fNumber = number;
	fFrom = from;
	fLength = to - from;
	fModel->GetStoryThreadSpan(from, nil, &fThread);
}

KESKeptText::Written::~Written()
{
	if (fModel != nil)
		fModel->Release();
}

void KESKeptText::Written::Done()
{
	Kept* const one = Of(fNumber);
	TextIndex from = 0, to = 0;
	if (fModel == nil || one == nullptr || !RangeOf(fContext, one->object, from, to))
		return;
	// (The thread's own length, not the story's: a table written over takes its cells' text out of the story as well.)
	int32 thread = 0;
	fModel->GetStoryThreadSpan(fFrom, nil, &thread);
	const int32 length = std::max<int32>(0, fLength + thread - fThread);
	one->wasEmpty = length == 0;
	if (from == fFrom && to - from == length)
		return;
	const RangeData range = (length > 0) ? RangeData(fFrom, fFrom + length) : RangeData(fFrom, RangeData::kLeanForward);
	IScript* const covering = Utils<ITextScriptUtils>()->QueryTextObject(fContext, fModel, range, one->type);
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	if (covering == nil)
		return;
	one->object->Release();
	one->object = covering;
}

// End, KESKeptText.cpp.
