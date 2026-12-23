//========================================================================================
//
//  KESTypeUnits.cpp - the unit type sizes cross a Python script's DOM in (2026-12-18). See the header.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include <algorithm>
#include <cctype>

#include "KESTypeUnits.h"

namespace
{
	// Points in one of each unit, as InDesign converts them - the numbers of the module indesign's _POINTS_IN (measured on
	// InDesign 21.0.2, 2026-11-17): Q and H are a quarter of a millimetre each, a cicero twelve Didot points.
	struct Unit
	{
		const char* fName;
		double fPoints;
	};
	const Unit kUnits[] = {
		{ "pt", 1.0 },
		{ "q", 18.0 / 25.4 },
		{ "h", 18.0 / 25.4 },
		{ "mm", 72.0 / 25.4 },
		{ "pica", 12.0 },
		{ "cicero", 12.7878751998 },
		{ "didot", 12.7878751998 / 12.0 },
		{ "agate", 72.0 / 14.0 },
	};
	const char* const kNames = "pt, q, h, mm, pica, cicero, didot, agate or as_is";

	std::string Lower(std::string text)
	{
		std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return text;
	}
}

bool KESTypeUnits::Named(const std::string& name, double& pointsPerUnit, std::string& why)
{
	const std::string asked = Lower(name);
	if (asked == "as_is")
	{
		pointsPerUnit = 0.0;
		return true;
	}
	for (const Unit& unit : kUnits)
		if (asked == unit.fName)
		{
			pointsPerUnit = unit.fPoints;
			return true;
		}
	why = std::string("type_units is ") + kNames + " (as_is: as InDesign reads them - in units=, or the text size and typographic units)";
	return false;
}

const char* KESTypeUnits::Names()
{
	return kNames;
}

// End, KESTypeUnits.cpp.
