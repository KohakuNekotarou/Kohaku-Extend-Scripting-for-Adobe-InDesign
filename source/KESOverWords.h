//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - what stands over the words of a text frame.
//
//  Overlapping is no fault: a caption's ground lies under its caption, a picture beside a column takes in the frame's empty
//  corner. What is asked here is narrower - an item drawn ABOVE a frame, in the place where LINES of that frame stand: one
//  that paints (a fill, a JPEG - other pictures can be seen through) hides them, and one that is text with no ground of its
//  own sets words on words.
//  Text that wraps round the item has moved away and is not under it.
//
//  A parent page's words - a folio, a running head - are asked of each page that shows them: there the page's own items lie above
//  them, an open line that crosses them too.
//
//  Read as the text is composed now; nothing is composed. Main thread. KESSpatial.cpp holds it: an item's shape is read there.
//
//========================================================================================

#pragma once
#ifndef __KESOverWords_h__
#define __KESOverWords_h__

#include <vector>

#include "UIDRef.h"

#include "KESDoor.h"			// KES_API

class IDataBase;

namespace KESOverWords
{
	struct Over
	{
		UID		fItem;			///< what stands above
		UID		fFrame;			///< the text frame below it
		int32	fLines;			///< how many of the frame's lines it reaches
		bool	fWords;			///< it is text with no ground: words on words. false: what it paints hides them
		UID		fPage;			///< the page they meet on, when the frame is a parent page's - kInvalidUID otherwise
	};

	/** Every such pair on the document's spreads, then on its parent spreads. Left out: what is hidden, set not to print or on such
		a layer, and as a ground what is see-through (an opacity or a blend mode of its own, a fill that overprints) - made so to be read through. */
	KES_API void Read(IDataBase* db, std::vector<Over>& out);
}

#endif // __KESOverWords_h__
