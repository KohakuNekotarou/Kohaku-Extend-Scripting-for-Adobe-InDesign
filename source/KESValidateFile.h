//========================================================================================
//
//  KESValidateFile.h - a file checked against InDesign's own IDML schema, without opening it (2026-12-23)
//
//  InDesign opens a broken IDML and leaves out what it does not understand; app.kesCheckFile says what it left out by having
//  InDesign read the file. This one reads the file itself: every element, attribute and value held against the schema InDesign
//  writes of its own format (app.generateIDMLSchema), and every name of a style, a story or a colour looked up in the file. It
//  says where - the part of the package, the line - and what was wanted. An IDML, a snippet (IDMS), an InCopy story (ICML), an
//  assignment (ICMA) and InCopy's packages (ICAP, IDAP), told apart by what is in them and not by their names.
//
//  THE SCHEMA IS THIS INDESIGN'S: asked of it at the first check - it holds the scripting of the plug-ins that are loaded, and
//   differs from version to version - written into a folder of its own under %TEMP%, read, the folder taken away, and what was
//   read kept until InDesign ends.
//  THE CHECKING IS RUST'S (rust/kid-idml over rust/kid-rng, through rust/include/kid/kid_idml.h): the file is somebody else's
//   bytes. No document is opened and none is changed.
//
//========================================================================================

#pragma once
#ifndef __KESValidateFile_h__
#define __KESValidateFile_h__

#include <string>

class IScript;
class IScriptRequestData;

namespace KESValidateFile
{
	/** app.kesValidateFile(file, [includeHarmless]): the lines, each a place and what is wrong there; the harmless ones after
		them, marked, when the second argument is true. Main thread. */
	ErrorCode Validate(IScriptRequestData* data, IScript* script, std::string& why);

	/** The schema given back. At shutdown. */
	void Shutdown();
}

#endif // __KESValidateFile_h__

// End, KESValidateFile.h.
