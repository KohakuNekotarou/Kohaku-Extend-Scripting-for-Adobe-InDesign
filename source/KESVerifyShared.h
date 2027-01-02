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
#include <vector>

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

	/** What an automatic page number shows on a page, its section's prefix and style with it. The page's name, but for two cases:
		"#" on a page of a hidden spread, the pages after it numbered as though it were not there; and a chapter a book started on
		the next odd or even page with no blank page before it, which prints on from the chapter before. */
	KES_API std::string PrintedName(IDocument* doc, UID page);

	/** A page that prints another number than its name. */
	struct PrintedPage
	{
		int32		fIndex;			///< in the document, from 0
		std::string	fName;			///< what the Pages panel, a contents, an index and a cross-reference call it
		std::string	fPrinted;		///< PrintedName
		bool		fHidden;		///< on a hidden spread: in no print and no PDF
	};

	/** The pages of a document that print another number than their name, in page order. */
	KES_API void PrintedApart(IDocument* doc, std::vector<PrintedPage>& out);

	/** Those of them on hidden spreads, in words: "p.3, p.7-9" - "" for none. */
	KES_API std::string HiddenWords(const std::vector<PrintedPage>& apart);

	/** And the others, as they print: "p.4-6 print as 3-5" - "" for none. own, when given: their own numbers alone, "4-6". */
	KES_API std::string RenumberedWords(const std::vector<PrintedPage>& apart, std::string* own = nullptr);
}

#endif // __KESVerifyShared_h__

// End, KESVerifyShared.h.
