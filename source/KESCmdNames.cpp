//========================================================================================
//
//  KESCmdNames.cpp - a command boss's name by its ClassID (KESCmdNames.h: why a table, and where it comes from).
//
//  THE TABLE AND ITS SEARCH ARE THE RUST PART'S (rust/kid-tables): the generator KESCmdNames.h names writes the
//   table there (rust/kid-tables/src/cmd_names.rs). This file hands the question on through
//   rust/include/kid/kid_tables.h. A name it returns stands for as long as the program runs.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESCmdNames.h"
#include "kid/kid_tables.h"


/* Find
*/
const char* KESCmdNames::Find(uint32 classID)
{
	return ::kid_cmd_name(classID);
}

// End, KESCmdNames.cpp.
