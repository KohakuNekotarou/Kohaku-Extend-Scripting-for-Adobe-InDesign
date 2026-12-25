//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - a part of a page drawn into memory, for this plug-in's own reading: hashed
//  (KESPixelHash), compared with the same page of a clone, put in a picture (KESPageLooks).
//
//  Composed first, as print and export compose first; the marks of KMCP left out (KESOwnWork::OwnRasterisation); the document's
//  modified state as it was; what does not print left out. Main thread.
//
//========================================================================================

#ifndef __KESPageRaster_h__
#define __KESPageRaster_h__

#include "AGMImageAccessor.h"
#include "K2SmartPtr.h"
#include "PMReal.h"
#include "PMRect.h"
#include "SnapshotUtilsEx.h"
#include "UIDRef.h"

#include <string>

#include "KESPageBleed.h"			// Edges

class IGeometry;

class KESPageRaster
{
public:
	enum Purpose
	{
		kToMeasure,			///< CMYK, overprint simulated and the proofing on, no anti-aliasing, the paper drawn: numbers that do not depend on what else the spread holds
		kToCompare,			///< the same with no page drawn - no paper, and none of the thin lines InDesign draws at a page's trim and its bleed, which are no part of how it looks
		kToLookAt			///< RGB, anti-aliased, on white: the picture a person is shown
	};

	KESPageRaster();
	~KESPageRaster();

	/** Draws the area, in the page's spread's coordinates.
		@param least IN the resolution it may be drawn at instead where there is no memory for dpi; dpi itself: never coarser.
		@return false with why - and the error a script is given - when it could not be, or does not fit in memory. */
	bool Draw(const UIDRef& page, const PMRect& area, const PMReal& dpi, const PMReal& least, Purpose purpose, ErrorCode& error, std::string& why);

	int32 Width() const { return fWidth; }
	int32 Height() const { return fHeight; }
	int32 PixelBytes() const { return fPixelBytes; }		///< 4 (C, M, Y, K) to measure, 3 (R, G, B) to look at
	size_t RowBytes() const { return fRowBytes; }
	const uint8* Row(int32 y) const { return fBase + static_cast<size_t>(y) * fRowBytes; }

	/** A page's own box in its spread's coordinates.
		@param out IN how far past its edges the box reaches, as the page itself stands; nil: not at all. */
	static PMRect PageInSpread(IGeometry* page, const KESPageBleed::Edges* out = nil);

private:
	KESPageRaster(const KESPageRaster&);
	KESPageRaster& operator=(const KESPageRaster&);

	// (They go down in reverse order: the pixels before the snapshot they are of, and that before what it was drawn with.)
	VPAttrMap							fAttributes;
	K2::scoped_ptr<SnapshotUtilsEx>		fSnapshot;
	K2::scoped_ptr<AGMImageAccessor>	fPixels;
	const uint8*						fBase;
	int32								fWidth, fHeight, fPixelBytes;
	size_t								fRowBytes;
};

#endif // __KESPageRaster_h__

// End, KESPageRaster.h.
