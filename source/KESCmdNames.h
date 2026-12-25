//========================================================================================
//
//  KESCmdNames.h - the name of an InDesign command boss by its ClassID, for the command log and what reports on commands.
//
//  A Release build cannot give it at run time: IObjectModel::GetIDName answers empty for every id. So the names are a table
//  (rust/kid-tables/src/cmd_names.rs): the 1,963 bosses that carry IID_ICOMMAND in the list of its object model that InDesign 20's
//  Debug build - Adobe's own, for plug-in developers - writes to a file, and the 159 more the SDK 21.0 headers name. A command new
//  since then, or a plug-in's own, is not in it: the caller says its number.
//
//========================================================================================

#pragma once
#ifndef __KESCmdNames_h__
#define __KESCmdNames_h__

#include <string>

namespace KESCmdNames
{
	/** "kInsertTextCmdBoss" for 0x21a; nil for a ClassID the table does not hold. A binary search - safe on any thread. */
	const char* Find(uint32 classID);

	/** A command as a line names it: its boss's name, or "0x" and its number in hex for one the table does not hold. */
	std::string Word(uint32 classID);
}

#endif
