//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - the part of KESVerify the scripting side builds, in KESVerifyShared.cpp: a
//  page's name as a person reads it - the scripting DOM's index names the page of a note with it (KESIndexNotes).
//  (2026-12-22, the KES split's step 2d: declared in KIDMCPVerify.h until then.)
//
//========================================================================================

#ifndef __KESVerifyShared_h__
#define __KESVerifyShared_h__

#include <string>

#include "KESDoor.h"			// KES_API

class IDataBase;
class IDocument;

namespace KESVerify
{
	/** A page as the report names it - "p.iv" (its label, sections counted) or "master A-Master" - or "". */
	KES_API std::string PageName(IDataBase* db, uint32 page);

	/** A page as a person reads it - "p.iv" (its label: sections exist) or "master A-Master" - and its ordinal, 1-based in
		the document, or 0 for a master page. PageName's words, for a caller that holds the document already. */
	KES_API std::string PageWords(IDocument* doc, IDataBase* db, UID page, int32& ordinal);
}

#endif // __KESVerifyShared_h__

// End, KESVerifyShared.h.
