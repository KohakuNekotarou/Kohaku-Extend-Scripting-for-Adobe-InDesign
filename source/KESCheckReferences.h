//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - the references, contents, lists of figures and index of a book (or of one
//  document) against its text: what no longer agrees, and made to agree.
//
//  A line of a contents that says another page than its heading stands on prints as it is: InDesign tells of none of it, and asked
//  by script it is a hundred lines written anew each time - the contents' styles and theirs, the topics and their markers, the
//  pages of every chapter. The questions are the scripting DOM's own, so they are asked there: a script of this plug-in's, run in
//  an engine of its own name, that is handed the book.
//
//========================================================================================

#pragma once
#ifndef __KESCheckReferences_h__
#define __KESCheckReferences_h__

#include <string>

class IScriptRequestData;
class IScript;

namespace KESCheckReferences
{
	/** book.kesCheckReferences() / document.kesCheckReferences() -> [[kind, document, page, what, now, should], ...]. Changes
		nothing; a book's chapters that are not open are opened with no window and closed again. */
	ErrorCode Check(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why);

	/** book.kesUpdateReferences() / document.kesUpdateReferences() -> [[done, kind, document, page, what, was, now], ...]. A
		book's chapters are to be open: nothing is saved here, and what it changes is one undo step of each document. */
	ErrorCode Update(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why);
}

#endif // __KESCheckReferences_h__

// End, KESCheckReferences.h.
