//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - XPath 3.1 asked of a document (2026-12-09): document.kesXPath is asked here, and the
//  MCP tool xpath (KIDMCPXPathTool).
//
//  THE TREE IS ANOTHER PLUG-IN'S (Find: XPath), BY THE SAME NAMES - document > spread > page > item > image, pasteboard;
//   story > paragraph > span > run - so an expression written for one is read the same by the other. It is built from the
//   document index's tables (KESIndex: the DOM's values, read again when the document moved and checked against the DOM -
//   what sql reads) and the styles named as Find/Change names them (their untranslated paths, read here through the SDK).
//   The tree and the evaluation are rust/kid-xpath's (Kohaku XSLT's kx): this file reads the tables, hands them over, waits.
//  WHAT THE INDEX'S SQL IS NOT GOOD AT: order and nesting - a heading straight after a heading, the pictures inside groups.
//  MAIN THREAD (the index reads the DOM). The evaluation runs on its own thread; the main thread waits for it a slice at a
//   time, answering what is sent to it between two slices, and stops it at its time limit.
//
//========================================================================================

#ifndef __KESXPath_h__
#define __KESXPath_h__

#include <cstddef>
#include <string>
#include <vector>

#include "KESDoor.h"			// KES_API

class IDocument;

namespace KESXPath
{
	/** What an expression found, for a script (document.kesXPath - KESIndexDom). */
	struct Found
	{
		std::vector<std::string>	fTargets;			///< its first nodes: "t story start end", "o id" or "-" (kid_xpath.h)
		size_t						fNodes = 0;			///< how many nodes it found
		size_t						fPlaceless = 0;		///< of them, how many are none of the document's (never handed)
		std::vector<std::string>	fValues;			///< the values kept
		size_t						fValueCount = 0;	///< how many values it gave
	};

	/** The expression asked of doc, waited for (seconds its time): at most most nodes handed. @return false when why says why. */
	bool Find(IDocument* doc, const std::string& expression, int seconds, size_t most, Found& found, std::string& why);

	/** The expression asked of doc and its answer as text - or as one JSON object (rust/kid-xpath's words, kid_xpath_answer and
		kid_xpath_answer_json say their members): at most most nodes listed, and seconds its time.
		@param readAgain OUT the index's tables read from the DOM for it (the document changed since), by name.
		@return false when why says why. */
	KES_API bool Answer(IDocument* doc, const std::string& expression, int seconds, size_t most, bool json, std::string& answer,
				std::string& readAgain, std::string& why);
}

#endif // __KESXPath_h__

// End, KESXPath.h.
