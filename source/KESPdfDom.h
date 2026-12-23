//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - what a script asks of a file's own bytes:
//
//    app.kesPDFPageCount(file)                   how many pages a PDF has, read from its structure
//    app.kesPDFPageBoxes(file, page)             one page's boxes and rotation, as the file states them
//    app.kesPDFSourcePages(file)                 the InDesign pages each page of an exported PDF was made from
//    app.kesInflate(file, to[, at][, length])    a zlib stream standing in a file, inflated into another file
//
//  The reading is KESPdfRead's, which knows nothing of InDesign; this is the half that takes a script's arguments
//  and says in words what it refuses. Neither call touches a document, so both work with none open and inside a trial.
//
//========================================================================================

#ifndef __KESPdfDom_h__
#define __KESPdfDom_h__

#include "IPMUnknown.h"
#include "OMTypes.h"			// ScriptID

#include <string>

class IScript;
class IScriptRequestData;

namespace KESPdfDom
{
	/** app.kesPDFPageCount(file). A file that is not there, is no PDF, or whose structure cannot be followed to the end
		is refused with why - there is no second way of counting behind this one. */
	ErrorCode PageCount(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why);

	/** app.kesPDFPageBoxes(file, page): [mediaBox, cropBox, trimBox, bleedBox, artBox, rotation, userUnit] - a box is its
		four numbers, or an empty array for one the page does not state. */
	ErrorCode PageBoxes(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why);

	/** app.kesPDFSourcePages(file): one [[page ids], DocumentID, OriginalDocumentID] for every page of the PDF. */
	ErrorCode SourcePages(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why);

	/** app.kesInflate(file, to[, at][, length]): the number of bytes written. Nothing is written unless the whole
		stream is right (its header, every block, its checksum). */
	ErrorCode Inflate(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why);
}

#endif // __KESPdfDom_h__

// End, KESPdfDom.h.
