//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - what a text draws, whichever kind it is: see KESPicture.h.
//
//  THE TEXT IS READ AND DRAWN BY THE RUST PART (rust/kid-formula, its picture; 2026-11-24): this file hands the question
//   on through rust/include/kid/kid_draw.h. The tolerance is the caller's function, called back once what is drawn has
//   been measured (KESRustPaths.h says how what it throws is kept and thrown on).
//
//========================================================================================

#include "VCPlugInHeaders.h"		// the precompiled header; the offline test supplies a stub of the same name

#include "KESPicture.h"

#include "KESRustPaths.h"
#include "kid/kid_draw.h"

#include <limits>

namespace
{

using KESCurveMath::Paths;

typedef KESRust::Called<KESPicture::Tolerance> CalledTolerance;

double ToleranceAt(void* context, double width, double height)
{
	CalledTolerance* const called = static_cast<CalledTolerance*>(context);
	if (called->thrown)
		return std::numeric_limits<double>::quiet_NaN();
	try
	{
		return called->function(width, height);
	}
	catch (...)
	{
		called->thrown = std::current_exception();
		return std::numeric_limits<double>::quiet_NaN();
	}
}

}	// anonymous namespace

namespace KESPicture
{

bool Draw(const std::string& utf8, const Tolerance& tolerance, size_t mostKnots, std::vector<KESCurveMath::Paths>& levels, std::string& why)
{
	if (levels.empty())
		levels.resize(1);
	CalledTolerance called(tolerance);
	KESRust::Answer answer(::kid_picture_draw(KESRust::Bytes(utf8), utf8.size(), &ToleranceAt, &called, mostKnots, levels.size()));
	called.Rethrow();
	if (!answer.Ok())
	{
		why = answer.Why();
		return false;
	}
	// How many levels, and each level's paths: ADDED to the caller's.
	const long long count = answer.NextInt();
	for (size_t l = 0; l < levels.size() && static_cast<long long>(l) < count; ++l)
		KESRust::TakePaths(answer, levels[l]);
	return true;
}

bool Draw(const std::string& utf8, const Tolerance& tolerance, size_t mostKnots, KESCurveMath::Paths& out, std::string& why,
		  KESCurveMath::Paths* back)
{
	std::vector<Paths> levels((back != nullptr) ? 2 : 1);
	if (!Draw(utf8, tolerance, mostKnots, levels, why))
		return false;
	out.insert(out.end(), levels[0].begin(), levels[0].end());
	if (back != nullptr)
		back->insert(back->end(), levels[1].begin(), levels[1].end());
	return true;
}

}	// namespace KESPicture

// End, KESPicture.cpp.
