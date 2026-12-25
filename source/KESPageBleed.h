//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - a page with the document's bleed round it, for what draws or compares pages.
//
//  A picture cut at the trim does not say whether a photograph reaches into the bleed, and a comparison cut there does not see it
//  stop short of it. So a page's area runs out to the bleed the document sets (File > Document Setup) - but not over the page beside
//  it: at the spine what lies there is the next page's.
//
//  Main thread. Nothing is written.
//
//========================================================================================

#ifndef __KESPageBleed_h__
#define __KESPageBleed_h__

#include "PMRect.h"
#include "UIDRef.h"

#include <vector>

#include "KESDoor.h"			// KES_API

class IDataBase;

namespace KESPageBleed
{
	/** How far past each edge of a page something reaches, in points. */
	struct Edges
	{
		Edges() : fLeft(0), fTop(0), fRight(0), fBottom(0) {}
		bool None() const { return !(fLeft > 0 || fTop > 0 || fRight > 0 || fBottom > 0); }
		double	fLeft, fTop, fRight, fBottom;
	};

	/** The bleed the document sets, for a page of it as the page itself stands: its inside is the right edge of a left-hand page. */
	KES_API Edges Set(IDataBase* db, const UID& page);

	/** The bleed round a page, in its spread's axes, that is the page's own: none of it lies over another page of the spread.
		@param box OUT the page itself - its trim - in the spread's coordinates; empty where it could not be read. */
	KES_API Edges Round(IDataBase* db, const UID& page, PMRect& box);

	/** A box with its edges put out. */
	inline PMRect Out(const PMRect& box, const Edges& by)
	{
		return PMRect(box.Left() - by.fLeft, box.Top() - by.fTop, box.Right() + by.fRight, box.Bottom() + by.fBottom);
	}

	/** The trim drawn on a picture that goes on past it: a broken line, dark and light by turns so that it shows on a photograph and on
		paper alike, two pixels wide and just outside the page - no pixel of the page is drawn over. */
	enum Line
	{
		kNoLine,
		kDark,
		kLight
	};

	/** A page's box in a picture's pixels: right and bottom are past its last. */
	struct PixelBox
	{
		int		fLeft, fTop, fRight, fBottom;
	};

	/** What the pixel of a picture shows of the lines round these pages. */
	inline Line TrimLine(int x, int y, const std::vector<PixelBox>& pages)
	{
		const int kWide = 2, kDash = 6;
		Line line = kNoLine;
		for (size_t i = 0; i < pages.size(); ++i)
		{
			const PixelBox& p = pages[i];
			const bool across = (x >= p.fLeft && x < p.fRight), down = (y >= p.fTop && y < p.fBottom);
			if (across && down)
				return kNoLine;
			if (line == kNoLine && x >= p.fLeft - kWide && x < p.fRight + kWide && y >= p.fTop - kWide && y < p.fBottom + kWide)
				line = ((((down ? y - p.fTop : x - p.fLeft) + 2 * kDash) / kDash) % 2 == 0) ? kDark : kLight;
		}
		return line;
	}
}

#endif // __KESPageBleed_h__

// End, KESPageBleed.h.
