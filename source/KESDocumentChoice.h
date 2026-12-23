//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (model half): which open document a caller meant (2026-12-21, KES split step 2a - the
//  resolver capture has used since 2026-08, moved to the scripting side so that every part asks the same one).
//
//========================================================================================

#ifndef __KESDocumentChoice_h__
#define __KESDocumentChoice_h__

#include <string>

#include "KESDoor.h"			// KES_API

class IDocument;

namespace KESDocumentChoice
{
	/** Which document the caller meant: a 1-based index, a whole name or part of one, or empty for the only one open or
		else the active one. ONE ANSWER FOR EVERY TOOL THAT TAKES A DOCUMENT (capture, twodoc, ruby, text_attributes,
		verify...): a second resolver would sooner or later disagree with this one about a number, a partial name, or
		what to do when nothing is named.
		@param why OUT why not, when it answers nil - including a list of what IS open. */
	KES_API IDocument* Choose(const std::string& wanted, std::string& why);
}

#endif // __KESDocumentChoice_h__
