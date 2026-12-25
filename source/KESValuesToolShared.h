//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - the part of the values tool (KIDMCPValuesTool.h) the scripting side builds, in
//  KESValuesToolShared.cpp: a story an edit left damaged, composed before it is read; and the task start's values -
//  app.kesTaskChanges() reads them. (2026-12-22, the KES split's step 2d: these were declared in KIDMCPValuesTool.h, which the
//  scripting side's files included for them.)
//
//========================================================================================

#ifndef __KESValuesToolShared_h__
#define __KESValuesToolShared_h__

#include <map>
#include <string>
#include <vector>

#include "KESDoor.h"			// KES_API

class IDataBase;
class IDocument;
namespace KESReach { struct Same; }

namespace KESValuesTool
{
	/** (2026-11-17) Each story of the document an edit left damaged, composed - what this file's reads do before their seal, so a
		read does not compose them and run commands in the middle. The document index (KESIndex) reads the same way. */
	KES_API void ComposeWhatEditsLeftDamaged(IDocument* doc);

}

#endif // __KESValuesToolShared_h__

// End, KESValuesToolShared.h.
