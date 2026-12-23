//========================================================================================
//
//  KESDom.h
//
//  What this InDesign's scripting DOM actually contains - asked of InDesign itself, not
//  remembered from a manual. A Python script's help() reads it (KESDomRequest, "help").
//
//  WHY IT IS ASKED, WHEN A SCRIPT CAN ALREADY TRY THE NAME
//
//  Because trying is how the wrong conclusion gets reached. A script that names a property
//  InDesign does not have comes back as an error, and an error is genuinely ambiguous: the name
//  might be wrong, or the feature might not exist. This can say "there is no such property on
//  Story, and here are the three whose names contain what you asked for" - which is an answer,
//  where the exception was only a symptom. And what is in the DOM is true of THIS machine, THIS
//  version, and THIS client: it changes when a plug-in is installed, and no text shipped inside
//  this one could stay right about it.
//
//  WHAT ABSENCE HERE DOES NOT MEAN. The scripting DOM is a fraction of what InDesign can do;
//  the C++ SDK reaches enormously further. "Not in the DOM" means "a script cannot write it",
//  never "InDesign cannot do it".
//
//  WHOSE DOM. A RequestContext carries the CLIENT, and the DOM is not the same for all of
//  them: an element a plug-in publishes with kNotSupported for one client is invisible there and
//  present elsewhere. So the context is threaded in from the caller rather than invented here,
//  and every answer states which client and DOM version it was read from. Without that line,
//  "not found" would be a claim with a silent qualifier attached.
//
//  AND THE CALLER MAY ASK FOR ANOTHER CLIENT (2026-10-26). IDML is written and read through
//  script managers of its own (INXCoreID.h: kINXExpandedExport/ImportScriptManagerBoss, "INX
//  Expanded (Alt)"), and their DOM has objects the ExtendScript one does not: the text of a story
//  goes out as ParagraphStyleRange / CharacterStyleRange, which TextScriptID.h calls "for use in
//  INX-Alt only". Whether a property reaches an IDML file is a question about THAT DOM, and the
//  ExtendScript one cannot even be asked it. The context for those clients is built from the
//  manager itself (RequestContext.h's public constructor).
//
//  WHERE IT MAY RUN
//
//  Main thread only. This touches the object model, which another thread may not (Programming
//  Guide vol 1, "Multithreading", Rule 3).
//
//========================================================================================

#ifndef __KESDom_h__
#define __KESDom_h__

#include "RequestContext.h"		// ScriptInfo::RequestContext - by value in the signature below

#include <string>

#include "KESDoor.h"			// KES_API

/** Scripting DOM reporting. Free functions: there is one DOM per context, and nothing to own.
*/
namespace KESDom
{
	/** Answers one question about the DOM - a Python script's help(), the MCP tool dom.

		object alone lists an object; find alone searches the whole DOM; both together list the
		members of one object that match find (since 2026-09-02). The caller rejects a call that
		supplies neither - a default here would answer a question nobody asked.

		@param context IN the ExtendScript context the caller runs under. Whose DOM is read: an
		       element published with kNotSupported for one client is not there for another.
		@param object IN the name of a scripting object ("Story", "Document"). Reports what can
		       be called ON it, INCLUDING what it inherits, because that is what a caller can
		       actually write.
		@param find IN a fragment of a name, matched without regard to case across objects,
		       properties, methods and enumerations. Reports where each hit is DECLARED, without
		       inheritance - the same name inherited by ninety subclasses is ninety rows that say
		       one thing.
		@param client IN whose DOM to read instead: empty or "extendscript" for context itself;
		       "idml" / "idml-import" for what an IDML file is written from / read into; "inx" /
		       "inx-import" for traditional INX. Anything else is refused with the list.
		@param out OUT the report, or the reason there is none.
		@return kTrue when there is an answer. kFalse marks the result as an error, which is
		        what "no object by that name" is: it ran, and the caller needs to try something
		        else.
	*/
	KES_API bool Describe(const ScriptInfo::RequestContext& context,
				  const std::string& object,
				  const std::string& find,
				  const std::string& client,
				  std::string& out);
}

#endif // __KESDom_h__
