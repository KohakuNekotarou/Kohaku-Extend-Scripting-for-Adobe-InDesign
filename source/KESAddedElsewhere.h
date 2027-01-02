//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (model half): an item added to one page of a spread that stands on another,
//  and a parent's item that override() put off its parent's place.
//
//  A NEW DOCUMENT'S RULERS BEGIN AT THE SPREAD'S TOP LEFT: page.textFrames.add() of a right page, given bounds counted from that page's
//   own corner, puts the frame on the left page, and nothing says so. What is counted here is said in the answer of the call.
//  override(page) stands off by the page's masterPageTransform's translation, the other way (KESMasterOverride.h) - what a new document has as
//   soon as a script gives it another page size.
//
//========================================================================================

#ifndef __KESAddedElsewhere_h__
#define __KESAddedElsewhere_h__

#include <string>

#include "KESDoor.h"

class IScript;

namespace KESAddedElsewhere
{
	/** Whether anyone counts (a Since lives). Nothing is asked of InDesign for it otherwise: a request after a script's last change keeps
		InDesign from taking that change back when the script fails (UndoModes.SCRIPT_REQUEST). Main thread. */
	bool Counting();

	/** One item was added through a page's collection. page: that page; item: what was made. Main thread. */
	void Added(IScript* page, IScript* item);

	/** A parent's item was overridden onto a page by the DOM's override(). page: that page; item: what was made. Main thread. */
	void Overridden(IScript* page, IScript* item);

	/** The items added since this was made that stand on another page of the spread than the one asked, where the document's rulers do not
		begin at each page. Main thread; nested, each counts its own. */
	class Since
	{
	public:
		KES_API Since();
		KES_API ~Since();
		KES_API size_t Count() const;
		/** The first of them: "TextFrame 472 of page 3 stands on page 2". */
		KES_API std::string First() const;
		/** The items override() put off their parent's place since this was made, and the first of them: "id 408 on page 2, by 55.28 pt across, 0 pt down". */
		KES_API size_t Shifted() const;
		KES_API std::string FirstShifted() const;
	private:
		Since* const fOuter;
		size_t fCount;
		std::string fFirst;
		size_t fShifted;
		std::string fFirstShifted;
		friend void Added(IScript*, IScript*);
		friend void Overridden(IScript*, IScript*);
		Since(const Since&);
		Since& operator=(const Since&);
	};
}

#endif // __KESAddedElsewhere_h__
