//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - a part of a page drawn into memory: see KESPageRaster.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "ColorMgmtID.h"				// kCMSProofingEnabled
#include "EyeDropperToolID.h"			// kDoNotDrawPageFillAndStroke
#include "IDataBase.h"					// SaveRestoreModifiedState
#include "IGeometry.h"
#include "IGlobalRecompose.h"
#include "IShape.h"						// kPreviewMode
#include "ShuksanID.h"					// kMemoryFullError
#include "TransformUtils.h"

#include "KESOwnWork.h"					// OwnRasterisation
#include "KESPageRaster.h"
#include "KESPixelHash.h"				// RowBytes

#include <algorithm>
#include <new>


KESPageRaster::KESPageRaster() : fBase(nil), fWidth(0), fHeight(0), fPixelBytes(0), fRowBytes(0)
{
}


KESPageRaster::~KESPageRaster()
{
}


bool KESPageRaster::Draw(const UIDRef& page, const PMRect& area, const PMReal& dpi, const PMReal& least, Purpose purpose, ErrorCode& error, std::string& why)
{
	fPixels.reset();
	fSnapshot.reset();
	fAttributes.clear();
	fBase = nil;
	fWidth = fHeight = fPixelBytes = 0;
	fRowBytes = 0;

	IDataBase* const db = page.GetDataBase();
	if (db == nil)
	{
		why = "not a page";
		error = kFailure;
		return false;
	}
	// Rendering can compose a story that waited, and composing marks the document modified: kept as it was on the way in.
	IDataBase::SaveRestoreModifiedState keepModified(db);
	// COMPOSED FIRST (2026-11-07, measured with the Page Looks demo): a story that waits for composition is drawn as it waits - a
	//  new frame's text hashed alike twice, then 7 of 64 tiles differed once its frame list was composed, and none after a full
	//  document.recompose(). So a page was "changed" by its own composing. Print and export compose first; so does this - what is
	//  damaged only (KIDMCPDirtyWatch's WaitForComposition, the same call), which costs nothing on a page already composed.
	{
		InterfacePtr<IGlobalRecompose> recompose(db, db->GetRootUID(), UseDefaultIID());
		if (recompose != nil)
			recompose->ForceRecompositionToComplete();
	}
	const bool look = (purpose == kToLookAt);
	fSnapshot.reset(new (std::nothrow) SnapshotUtilsEx(area, PMMatrix(), page, 1.0, 1.0, dpi, least, 0.0,
													   look ? SnapshotUtilsEx::kCsRGB : SnapshotUtilsEx::kCsCMYK, kFalse, kTrue /*simulateOverprint*/));
	if (fSnapshot.get() == nil)
	{
		why = "no memory for the raster - ask for a lower dpi or a smaller area";
		error = kMemoryFullError;
		return false;
	}
	// BOTH, THE OVERPRINT AND THE PROOFING: with one alone the numbers of a placed picture change when something transparent comes
	//  to stand anywhere on the spread.
	fAttributes[ClassID(kCMSProofingEnabled)] = 1.0;
	if (purpose == kToLookAt || purpose == kToCompare)
		fAttributes[ClassID(kDoNotDrawPageFillAndStroke)] = 1.0;		// (as KESImageExport draws: no grey line round the page)
	ErrorCode drew = kFailure;
	{
		KESOwnWork::OwnRasterisation own;		// KMCP's marks are not drawn into this raster
		drew = fSnapshot->Draw(IShape::kPreviewMode, kFalse /*proxies*/, 0.0 /*greeking off*/, look ? kTrue : kFalse /*anti-aliasing*/,
							   SnapshotUtils::kXPHigh, nil, &fAttributes, kFalse /*non-printing items left out*/);
	}
	if (drew == kSuccess)
		fPixels.reset(fSnapshot->CreateAGMImageAccessor());
	const uint8* const base = (fPixels.get() != nil) ? fPixels->GetBaseAddr() : nil;
	if (base == nil)
	{
		why = "InDesign could not render the page there";
		error = (drew != kSuccess) ? drew : kFailure;
		return false;
	}
	const Int32Rect bounds = fPixels->GetBounds();
	const int32 width = bounds.right - bounds.left, height = bounds.bottom - bounds.top;
	const int32 pixelBytes = static_cast<int32>(fPixels->GetBitsPerPixel()) / 8;
	const size_t rowBytes = KESPixelHash::RowBytes(*fPixels, width, pixelBytes);		// (not GetRowBytes as it is: a wide page's row is past its 16 bits)
	if (width <= 0 || height <= 0 || rowBytes == 0 || pixelBytes <= 0)
	{
		why = "InDesign's raster was empty";
		error = kFailure;
		return false;
	}
	fBase = base;
	fWidth = width;
	fHeight = height;
	fPixelBytes = pixelBytes;
	fRowBytes = rowBytes;
	return true;
}


PMRect KESPageRaster::PageInSpread(IGeometry* page, const KESPageBleed::Edges* out)
{
	const PMRect inner = (out != nil) ? KESPageBleed::Out(page->GetStrokeBoundingBox(), *out) : page->GetStrokeBoundingBox();
	// (all four corners: two of them are the box of a page that stands straight, not of one that is turned)
	PMPoint corners[4] = { PMPoint(inner.Left(), inner.Top()), PMPoint(inner.Right(), inner.Top()), PMPoint(inner.Right(), inner.Bottom()),
						   PMPoint(inner.Left(), inner.Bottom()) };
	for (int i = 0; i < 4; ++i)
		::TransformInnerPointToSpread(page, &corners[i]);
	PMRect box(corners[0].X(), corners[0].Y(), corners[0].X(), corners[0].Y());
	for (int i = 1; i < 4; ++i)
		box = PMRect(std::min(box.Left(), corners[i].X()), std::min(box.Top(), corners[i].Y()), std::max(box.Right(), corners[i].X()),
					 std::max(box.Bottom(), corners[i].Y()));
	return box;
}

// End, KESPageRaster.cpp.
