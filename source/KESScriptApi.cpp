//========================================================================================
//
//  KESScriptApi.cpp
//
//  What the ExtendScript engine has and lacks, measured on 2026-08-29 against
//  InDesign 21.0.2.2 by running probes through run_extendscript (typeof for the globals).
//  Nothing in it was copied from documentation.
//
//  THE TABLE ITSELF AND ITS SEARCH ARE THE RUST PART'S (rust/kid-tables, its script_api; 2026-11-24): an entry is
//   added or reworded THERE. This file hands the questions on through rust/include/kid/kid_tables.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include <string>

#include "KESScriptApi.h"
#include "KESRust.h"
#include "kid/kid_tables.h"


/* Find
*/
int KESScriptApi::Find(const std::string& query, std::string& rows)
{
	KESRust::Answer answer(::kid_scriptapi_find(KESRust::Bytes(query), query.size()));
	if (!answer.Ok())
	{
		// (Said, not silence: "no row" must not be read as "the language has no such thing".)
		rows += "  note      (the table of the language could not be searched: " + answer.Why() + ")\n";
		return 0;
	}
	rows += answer.Text(0);
	return answer.NextInt32();
}


/* Count
*/
int KESScriptApi::Count()
{
	return ::kid_scriptapi_count();
}


/* MeasuredOn
*/
const char* KESScriptApi::MeasuredOn()
{
	return ::kid_scriptapi_measured_on();
}

// End, KESScriptApi.cpp.
