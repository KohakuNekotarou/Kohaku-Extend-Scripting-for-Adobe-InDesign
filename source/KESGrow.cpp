//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - a picture grown by rules: see KESGrow.h.
//
//  THE RULES ARE READ AND GROWN BY THE RUST PART (rust/kid-formula, its grow; 2026-11-24): this file hands every question
//   on through rust/include/kid/kid_draw.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"		// the precompiled header; the offline test supplies a stub of the same name

#include "KESGrow.h"

#include "KESRustPaths.h"
#include "kid/kid_draw.h"

namespace KESGrow
{

bool IsRules(const std::string& utf8)
{
	return ::kid_grow_is_rules(KESRust::Bytes(utf8), utf8.size()) != 0;
}

bool Grow(const std::string& utf8, size_t mostPoints, KESCurveMath::Polylines& out, int& fold, bool& mirror, std::string& why)
{
	fold = 1;
	mirror = false;
	KESRust::Answer answer(::kid_grow(KESRust::Bytes(utf8), utf8.size(), mostPoints));
	// The fold and the mirror the rules' values give come first, whether the picture grew or not; then its lines.
	if (answer.Ints() >= 2)
	{
		fold = answer.NextInt32();
		mirror = answer.NextFlag();
	}
	KESRust::TakeLines(answer, out);
	if (answer.Ok())
		return true;
	why = answer.Why();
	return false;
}

}	// namespace KESGrow

// End, KESGrow.cpp.
