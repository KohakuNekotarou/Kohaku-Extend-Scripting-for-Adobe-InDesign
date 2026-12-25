//========================================================================================
//
//  KESCmdNames.cpp - a command boss's name by its ClassID (KESCmdNames.h: why a table, and where it comes from).
//
//  The table and its search are the Rust part's (rust/kid-tables/src/cmd_names.rs, names.rs): this file hands the question on through
//  rust/include/kid/kid_tables.h. A name it returns stands for as long as the program runs.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESCmdNames.h"
#include "kid/kid_tables.h"

#include <cstdio>


/* Find
*/
const char* KESCmdNames::Find(uint32 classID)
{
	return ::kid_cmd_name(classID);
}

/* Word
*/
std::string KESCmdNames::Word(uint32 classID)
{
	const char* const name = Find(classID);
	if (name != nil)
		return name;
	char hex[16];
	std::snprintf(hex, sizeof(hex), "0x%x", static_cast<unsigned int>(classID));
	return hex;
}

// End, KESCmdNames.cpp.
