//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESOwnWork.cpp - see KESOwnWork.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// General includes:
#include "IDThreading.h"			// IDThreading::ThreadLocal - the two rasterisation counts
#include <atomic>

// Project includes:
#include "KESOwnWork.h"

namespace
{
	// kFalse for every thread until a rasteriser raises it; nested raises are counted so that a rasterisation inside a
	//  rasterisation lowers it only when the outermost one ends.
	IDThreading::ThreadLocal<int32> tl_OwnRasterising(0);
	IDThreading::ThreadLocal<int32> tl_RasterForFile(0);

	std::atomic<int> gOwnCopies(0);
	std::atomic<int> gHousekeeping(0);
}

KESOwnWork::OwnRasterisation::OwnRasterisation()		{ tl_OwnRasterising.Set(tl_OwnRasterising.Get() + 1); }
KESOwnWork::OwnRasterisation::~OwnRasterisation()	{ tl_OwnRasterising.Set(tl_OwnRasterising.Get() - 1); }
bool16 KESOwnWork::IsOwnRasterisation()				{ return tl_OwnRasterising.Get() > 0 ? kTrue : kFalse; }

KESOwnWork::RasterForFile::RasterForFile()			{ tl_RasterForFile.Set(tl_RasterForFile.Get() + 1); }
KESOwnWork::RasterForFile::~RasterForFile()			{ tl_RasterForFile.Set(tl_RasterForFile.Get() - 1); }
bool16 KESOwnWork::IsRasterForFile()					{ return tl_RasterForFile.Get() > 0 ? kTrue : kFalse; }

KESOwnWork::OwnCopy::OwnCopy()						{ ++gOwnCopies; }
KESOwnWork::OwnCopy::~OwnCopy()						{ --gOwnCopies; }
bool16 KESOwnWork::IsOwnCopy()						{ return gOwnCopies.load() > 0 ? kTrue : kFalse; }

KESOwnWork::Housekeeping::Housekeeping()				{ ++gHousekeeping; }
KESOwnWork::Housekeeping::~Housekeeping()			{ --gHousekeeping; }
bool16 KESOwnWork::IsHousekeeping()					{ return gHousekeeping.load() > 0 ? kTrue : kFalse; }

// End, KESOwnWork.cpp.
