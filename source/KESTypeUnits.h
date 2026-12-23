//========================================================================================
//
//  KESTypeUnits.h - the unit type sizes cross a Python script's DOM in (2026-12-18)
//
//  units= of run_python and read_python (KESPythonLang::ScriptUnits) sets the script's measurementUnit, and InDesign reads
//  and writes every length in it - type sizes too: under mm, pointSize = 12 was 12 mm (34 pt). Type has units of its own in
//  every language's typesetting - points and picas, Q and H in Japanese, Didot points and ciceros in continental Europe - so
//  a call's type sizes take a unit of their own: type_units=, or, when the call names none, the default app.kesTypeUnits
//  (KIDMCPTypeUnitsCall). Here are the units' names and sizes, which a script's own "13Q" is read by too. The conversion is KES's
//  (KESDomRequest::TypeUnits), not InDesign's: Q and H work on an InDesign without Japanese features, which refuses them.
//
//  Which properties are type sizes was measured, not assumed.
//
//========================================================================================

#pragma once
#ifndef __KESTypeUnits_h__
#define __KESTypeUnits_h__

#include <string>

#include "KESDoor.h"			// KES_API

namespace KESTypeUnits
{
	/** Points in one of the unit named - pt, q, h, mm, pica, cicero, didot, agate (as InDesign converts them: the same numbers
		as the module indesign's _POINTS_IN) - or 0 for as_is: the numbers as InDesign gives them (in units=, or the text size
		and typographic units). False, and why, for another name. Upper case is taken as lower. */
	KES_API bool Named(const std::string& name, double& pointsPerUnit, std::string& why);

	/** Those names, as a sentence lists them: "pt, q, ... or as_is". */
	KES_API const char* Names();
}

#endif // __KESTypeUnits_h__

// End, KESTypeUnits.h.
