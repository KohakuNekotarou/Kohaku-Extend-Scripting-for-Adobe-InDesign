//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESStoryNamed.cpp - see the header
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IActiveContext.h"
#include "IDataBase.h"
#include "IDocument.h"
#include "ISession.h"
#include "IStoryList.h"			// GetUserAccessibleStoryCount / GetNthUserAccessibleStoryUID

// General includes:
#include "UIDRef.h"

#include <cstdlib>
#include <sstream>

// Project includes:
#include "KESDocumentChoice.h"	// Choose - a document the caller named (document=)
#include "KESStoryNamed.h"

namespace
{

/** A document's name as a person reads it - the answer's head says which document it read. */
std::string DocumentNameOf(IDocument* doc)
{
	PMString name;
	doc->GetName(name);
	name.SetTranslatable(kFalse);
	return name.GetUTF8String();
}


/** The story list of one document, or nil.
	FETCHED FROM THE DATABASE ROOT, which is where it lives - another plug-in's code takes it the
	 same way. */
IStoryList* QueryStoryList(IDocument* doc)
{
	IDataBase* const db = ::GetDataBase(doc);
	if (db == nil)
		return nil;

	InterfacePtr<IStoryList> list(db, db->GetRootUID(), UseDefaultIID());
	if (list == nil)
		return nil;

	list->AddRef();				// the caller takes ownership, as the name says
	return list;
}


/** "u109" (or "109") to a UID value.
	HEX, BECAUSE THAT IS HOW THE SNIPPET WRITES Self. The listing prints what the XML will call
	 the same story, so the two line up without the caller converting anything.
	@param text IN the id as printed.
	@param valueOut OUT the number.
	@return false when it is not an id at all.
*/
bool ParseStoryId(const std::string& text, uint32& valueOut)
{
	// u109 IS HEX, AND 265 IS WHAT A SCRIPT'S story.id SAYS (2026-11-01, used for real: story=297, the id a script had just answered, was read as hex 0x297 - and refused, or it would have named another story).
	std::string digits = text;
	const bool hex = !digits.empty() && (digits[0] == 'u' || digits[0] == 'U');
	if (hex)
		digits.erase(0, 1);

	if (digits.empty())
		return false;

	char*             end   = nil;
	const unsigned long value = ::strtoul(digits.c_str(), &end, hex ? 16 : 10);
	if (end == nil || *end != 0 || value == 0)
		return false;

	valueOut = static_cast<uint32>(value);
	return true;
}

}	// anonymous namespace


/** The document this works on.
	THE ACTIVE ONE, ASKED THROUGH IActiveContext. GetNthDoc(0) is the first document in the LIST
	 and has nothing to do with the one in front; this plug-in has already undone a change in the
	 wrong document by confusing the two.
*/
IDocument* KESStoryNamed::Document(std::string& why, const std::string& wanted)
{
	// document= (2026-12-02): the document the caller named - a name, part of one, or its number from 1, read as capture,
	//  sql and values read it. With two open, the front one is not always the one a script meant.
	if (!wanted.empty())
	{
		return KESDocumentChoice::Choose(wanted, why);
	}

	ISession* const       session = GetExecutionContextSession();
	IActiveContext* const active  = (session != nil) ? session->GetActiveContext() : nil;
	IDocument* const      doc     = (active != nil) ? active->GetContextDocument() : nil;

	if (doc == nil)
		why = "no document is active, so there are no stories to read. Open one, or click into "
			  "the document you mean - with several open, this works on the ACTIVE one.";

	return doc;
}


/* Find
   One check for every tool that takes a story id (2026-10-28).
*/
bool KESStoryNamed::Find(const std::string& storyId, UIDRef& found, std::string& out, const std::string& document)
{
	found = UIDRef(nil, kInvalidUID);
	uint32 value = 0;
	if (!ParseStoryId(storyId, value))
	{
		out = "\"" + storyId + "\" is not a story id. They look like \"u109\" - hex, the way the "
			  "snippet writes Self - or 265, a script's story.id; this tool with no story at all lists the ones that exist.";
		return false;
	}
	std::string why;
	IDocument* doc = Document(why, document);
	if (doc == nil)
	{
		out = why;
		return false;
	}
	InterfacePtr<IStoryList> stories(QueryStoryList(doc));
	if (stories == nil)
	{
		out = "this document has no story list, so the id cannot be checked - and an unchecked id is not read";
		return false;
	}
	// CHECKED AGAINST THE LIST RATHER THAN TRUSTED: a UIDRef can be built from any number, and handing an arbitrary one to the
	// snippet exporter is how the backing store gets exported by accident - the case that crashes InDesign.
	const int32 count = stories->GetUserAccessibleStoryCount();
	for (int32 i = 0; i < count; ++i)
	{
		const UIDRef ref = stories->GetNthUserAccessibleStoryUID(i);
		if (static_cast<uint32>(ref.GetUID().Get()) == value)
		{
			found = ref;
			return true;
		}
	}
	std::ostringstream bad;
	bad << "there is no user-accessible story " << storyId << " in \"" << DocumentNameOf(doc) << "\". This tool with no story at all "
		   "lists the " << count << " there are. [!] An id that exists in the document but not in that list is refused on "
		   "purpose: the XML backing store is one such, and exporting it crashes InDesign.";
	out = bad.str();
	return false;
}


bool KESStoryNamed::Ids(std::vector<std::string>& ids, std::string& why, const std::string& document)
{
	ids.clear();
	IDocument* doc = Document(why, document);
	if (doc == nil)
		return false;
	InterfacePtr<IStoryList> stories(QueryStoryList(doc));
	if (stories == nil)
	{
		why = "this document has no story list.";
		return false;
	}
	const int32 count = stories->GetUserAccessibleStoryCount();
	for (int32 i = 0; i < count; ++i)
	{
		std::ostringstream id;
		id << "u" << std::hex << static_cast<uint32>(stories->GetNthUserAccessibleStoryUID(i).GetUID().Get());
		ids.push_back(id.str());
	}
	return true;
}

// End, KESStoryNamed.cpp.
