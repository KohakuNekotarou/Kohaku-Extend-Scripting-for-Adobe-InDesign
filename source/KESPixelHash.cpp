//========================================================================================
//
//  KESPixelHash.cpp - page.kesPixelHash / page.kesPixelHashGrid: see KESPixelHash.h for why and how it renders.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "AGMImageAccessor.h"
#include "IDataBase.h"
#include "IGeometry.h"
#include "IHierarchy.h"				// the page's spread - whose rulers measure the bounds
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ISpread.h"
#include "ITransformUpdateUtils.h"		// PasteboardZeroPoint - the rulers' zero point on the pasteboard
#include "PersistUtils.h"				// ::GetUIDRef
#include "ScriptData.h"
#include "SpreadID.h"					// kPageBoss
#include "TransformUtils.h"
#include "Utils.h"

#include "KESPixelHash.h"
#include "KESPageRaster.h"
#include "KESScriptingDefs.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
const uint64 kFnvOffset = 14695981039346656037ULL;
const uint64 kFnvPrime = 1099511628211ULL;
const PMReal kDefaultDpi(72.0);
const PMReal kLeastDpi(36.0);
const PMReal kMostDpi(300.0);		// a page at 300 dpi is tens of megabytes of CMYK on this 8 GB machine: no finer
const int32 kDefaultTiles = 8;
const int32 kMostTiles = 64;
const double kMostPartSide = 15552.0;	// points: a page's part (bounds) is no wider or taller than the largest page (216 inches)

std::string Hex(uint64 h)
{
	char text[24] = { 0 };
	std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(h));
	return std::string(text);
}

ScriptData HashText(const std::string& s)
{
	PMString text;
	text.SetUTF8String(s);
	text.SetTranslatable(kFalse);
	ScriptData out;
	out.SetPMString(text);
	return out;
}

/** The area clip (in the page's spread's coordinates) rendered as page.kesInksAt renders it, cut into cols x rows tiles: each
	tile's FNV-1a hash, row by row, and the whole area's. */
bool Render(const UIDRef& page, const PMRect& clip, const PMReal& dpi, int32 cols, int32 rows, std::vector<uint64>& tiles,
			uint64& whole, ErrorCode& error, std::string& why, std::vector<uint8>* means = nil)
{
	KESPageRaster raster;
	if (!raster.Draw(page, clip, dpi, 72.0, KESPageRaster::kToMeasure, error, why))
		return false;
	const int32 width = raster.Width(), height = raster.Height(), bytesPerPixel = raster.PixelBytes();
	tiles.assign(static_cast<size_t>(cols) * static_cast<size_t>(rows), kFnvOffset);
	whole = kFnvOffset;
	const int32 side = KESPixelHash::kMeanSide, inks = std::min<int32>(bytesPerPixel, 4);
	std::vector<uint32> sums, counts;
	if (means != nil)
	{
		sums.assign(tiles.size() * KESPixelHash::kMeanBytes, 0);
		counts.assign(tiles.size() * side * side, 0);
	}
	for (int32 y = 0; y < height; ++y)
	{
		const uint8* line = raster.Row(y);
		const int32 r = static_cast<int32>((static_cast<int64>(y) * rows) / height);
		const int32 cellRow = static_cast<int32>((static_cast<int64>(y) * rows * side) / height) % side;
		for (int32 c = 0; c < cols; ++c)
		{
			const int32 x0 = static_cast<int32>((static_cast<int64>(width) * c) / cols);
			const int32 x1 = static_cast<int32>((static_cast<int64>(width) * (c + 1)) / cols);
			uint64& h = tiles[static_cast<size_t>(r) * static_cast<size_t>(cols) + static_cast<size_t>(c)];
			for (const uint8* p = line + static_cast<size_t>(x0) * bytesPerPixel, *end = line + static_cast<size_t>(x1) * bytesPerPixel; p < end; ++p)
			{
				h ^= *p;
				h *= kFnvPrime;
			}
			for (int32 x = x0; means != nil && x < x1; ++x)
			{
				const size_t cell = (static_cast<size_t>(r) * cols + c) * side * side + cellRow * side + static_cast<size_t>(x - x0) * side / (x1 - x0);
				++counts[cell];
				for (int32 k = 0; k < inks; ++k)
					sums[cell * 4 + k] += line[static_cast<size_t>(x) * bytesPerPixel + k];
			}
		}
		for (const uint8* p = line, *end = line + static_cast<size_t>(width) * bytesPerPixel; p < end; ++p)
		{
			whole ^= *p;
			whole *= kFnvPrime;
		}
	}
	if (means != nil)
	{
		means->assign(sums.size(), 0);
		for (size_t i = 0; i < sums.size(); ++i)
			if (counts[i / 4] > 0)
				(*means)[i] = static_cast<uint8>((sums[i] + counts[i / 4] / 2) / counts[i / 4]);
	}
	return true;
}

/** [y1, x1, y2, x2] where geometricBounds measures (script units, the rulers' coordinates) into the page's spread's coordinates -
	the way page.kesInksAt takes its point. */
bool BoundsInSpread(IScriptRequestData* data, IScript* script, const ScriptData& given, const UIDRef& page, IGeometry* pageGeometry,
					PMRect& clip, std::string& why)
{
	ScriptListData list;
	if (given.GetList(list) != kSuccess || list.size() != 4)
	{
		why = "bounds is [y1, x1, y2, x2] where geometricBounds measures - an item's geometricBounds as it is";
		return false;
	}
	PMReal v[4];
	for (size_t i = 0; i < 4; ++i)
	{
		// GetUnit TAKES Infinity FOR A NUMBER (NaN it refuses): an area there took InDesign down inside the snapshot (measured
		//  2026-12-13, page.kesInksAt([Infinity, 5]) - an access violation under SnapshotUtilsEx's drawing).
		if (list[i].GetUnit(&v[i], (i % 2 == 0) ? ScriptData::kYCoordinate : ScriptData::kXCoordinate, script, data->GetRequestContext()) != kSuccess
			|| !std::isfinite(::ToDouble(v[i])))
		{
			why = "bounds' four are numbers in the script's units (app.scriptPreferences.measurementUnit, or the rulers'), or strings "
				  "with a unit (\"75mm\")";
			return false;
		}
	}
	PMRect box = pageGeometry->GetStrokeBoundingBox();
	::TransformInnerRectToPasteboard(pageGeometry, &box);
	InterfacePtr<IHierarchy> pageHier(page, UseDefaultIID());
	InterfacePtr<ISpread> spread(page.GetDataBase(), (pageHier != nil) ? pageHier->GetSpreadUID() : kInvalidUID, UseDefaultIID());
	Utils<ITransformUpdateUtils> rulers;
	if (spread == nil || !rulers.Exists())
	{
		why = "this page's spread, or InDesign's rulers, could not be had";
		return false;
	}
	const PBPMPoint zero = rulers->PasteboardZeroPoint(spread, PBPMPoint((box.Left() + box.Right()) / 2, (box.Top() + box.Bottom()) / 2));
	PMPoint a(zero.X() + v[1], zero.Y() + v[0]), b(zero.X() + v[3], zero.Y() + v[2]);
	::TransformPasteboardPointToInner(pageGeometry, &a);
	::TransformInnerPointToSpread(pageGeometry, &a);
	::TransformPasteboardPointToInner(pageGeometry, &b);
	::TransformInnerPointToSpread(pageGeometry, &b);
	clip = PMRect(std::min(a.X(), b.X()), std::min(a.Y(), b.Y()), std::max(a.X(), b.X()), std::max(a.Y(), b.Y()));
	if (!(clip.Width() > 0 && clip.Height() > 0))		// ("inside": what is no number is refused too)
	{
		why = "bounds has no area - [y1, x1, y2, x2] with y2 below y1 and x2 right of x1";
		return false;
	}
	// (a part as large as the largest page there is, and no larger: bounds of a billion points would be drawn - a TIFF in tiles,
	//  with no end)
	if (!(::ToDouble(clip.Width()) <= kMostPartSide && ::ToDouble(clip.Height()) <= kMostPartSide))
	{
		why = "bounds is a part of a page: 15552 points a side at the most, the largest page InDesign has";
		return false;
	}
	return true;
}

/** An optional whole number between least and most; def when it is not given. */
bool Whole(IScriptRequestData* data, const ScriptID& id, int32 least, int32 most, int32 def, int32& out, const char* what, std::string& why)
{
	out = def;
	ScriptData given;
	if (data->ExtractRequestData(id, given) != kSuccess)
		return true;
	if (given.GetInt32(&out) != kSuccess || out < least || out > most)
	{
		char text[160] = { 0 };
		std::snprintf(text, sizeof(text), "%s is a whole number from %d to %d", what, static_cast<int>(least), static_cast<int>(most));
		why = text;
		return false;
	}
	return true;
}
}	// anonymous namespace


ErrorCode KESPixelHash::Hash(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	const UIDRef page = ::GetUIDRef(script);
	IDataBase* const db = page.GetDataBase();
	InterfacePtr<IGeometry> pageGeometry(page, UseDefaultIID());
	if (db == nil || pageGeometry == nil || db->GetClass(page.GetUID()) != kPageBoss)
	{
		why = "kesPixelHash and kesPixelHashGrid are a page's (document.pages[n])";
		return kInvalidParameterError;
	}
	const bool grid = (methodID.Get() == e_KESPixelHashGrid);

	PMReal dpi = kDefaultDpi;
	{
		ScriptData given;
		if (data->ExtractRequestData(p_KESPixelDpi, given) == kSuccess)
		{
			if (given.GetPMReal(&dpi) != kSuccess || !(dpi >= kLeastDpi && dpi <= kMostDpi))		// ("inside": what is no number is neither under 36 nor over 300)
			{
				why = "dpi is a number from 36 to 300 (72 when it is left out)";
				return kInvalidParameterError;
			}
		}
	}
	int32 cols = 1, rows = 1;
	if (grid && (!Whole(data, p_KESGridCols, 1, kMostTiles, kDefaultTiles, cols, "cols", why)
				 || !Whole(data, p_KESGridRows, 1, kMostTiles, kDefaultTiles, rows, "rows", why)))
		return kInvalidParameterError;

	PMRect clip = KESPageRaster::PageInSpread(pageGeometry);
	if (!grid)
	{
		ScriptData given;
		if (data->ExtractRequestData(p_KESPixelBounds, given) == kSuccess && !BoundsInSpread(data, script, given, page, pageGeometry, clip, why))
			return kInvalidParameterError;
	}

	std::vector<uint64> tiles;
	uint64 whole = kFnvOffset;
	ErrorCode error = kSuccess;
	if (!Render(page, clip, dpi, cols, rows, tiles, whole, error, why))
		return error;
	if (grid)
	{
		ScriptListData list;
		for (size_t i = 0; i < tiles.size(); ++i)
			list.push_back(HashText(Hex(tiles[i])));
		data->AppendReturnData(script, methodID, ScriptData(list));
	}
	else
		data->AppendReturnData(script, methodID, HashText(Hex(whole)));
	return kSuccess;
}


bool KESPixelHash::PageTiles(const UIDRef& page, int32 cols, int32 rows, const PMReal& dpi, std::vector<uint64>& tiles, std::string& why, std::vector<uint8>* means)
{
	InterfacePtr<IGeometry> pageGeometry(page, UseDefaultIID());
	if (pageGeometry == nil || cols < 1 || rows < 1)
	{
		why = "not a page";
		return false;
	}
	uint64 whole = kFnvOffset;
	ErrorCode error = kSuccess;
	return Render(page, KESPageRaster::PageInSpread(pageGeometry), dpi, cols, rows, tiles, whole, error, why, means);
}


/* PageArea
*/
bool KESPixelHash::PageArea(IScriptRequestData* data, IScript* script, const ScriptData* given, const UIDRef& page, UID& spread,
							   PMRect& area, std::string& why)
{
	InterfacePtr<IGeometry> pageGeometry(page, UseDefaultIID());
	InterfacePtr<IHierarchy> pageHier(page, UseDefaultIID());
	IDataBase* const db = page.GetDataBase();
	if (pageGeometry == nil || pageHier == nil || db == nil || db->GetClass(page.GetUID()) != kPageBoss)
	{
		why = "an area is a page's - document.pages[n]";
		return false;
	}
	spread = pageHier->GetSpreadUID();
	area = KESPageRaster::PageInSpread(pageGeometry);
	if (given != nil && !BoundsInSpread(data, script, *given, page, pageGeometry, area, why))
		return false;
	return spread != kInvalidUID;
}


/* RowBytes
*/
size_t KESPixelHash::RowBytes(const AGMImageAccessor& pixels, int32 width, int32 bytes)
{
	size_t row = pixels.GetRowBytes();
	const size_t least = (width > 0 && bytes > 0) ? static_cast<size_t>(width) * static_cast<size_t>(bytes) : 0;
	while (row < least)
		row += 65536;
	return row;
}

// End, KESPixelHash.cpp.
