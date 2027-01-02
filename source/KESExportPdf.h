//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - a PDF exported with settings of its own: document / book.kesExportPDF.
//
//  exportFile takes its settings from app.pdfExportPreferences or from a preset, and a preset leaves its values in those
//  preferences, where the person's next export starts from. Here the settings are given with the call: a preset of the call's own
//  carries them, what no preset holds is set beside it, and everything is put back once the file is written.
//
//========================================================================================

#pragma once
#ifndef __KESExportPdf_h__
#define __KESExportPdf_h__

#include "OMTypes.h"			// ScriptID

#include <string>

#include "KESDoor.h"			// KES_API

class IScript;
class IScriptRequestData;

namespace KESExportPdf
{
	/** document / book.kesExportPDF(to, [settings], [preset], [interactive], [with layers], [without layers], [condition set]): the file written. What is refused is said in why, and
		nothing is exported. */
	ErrorCode Export(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why);

	/** The names of the settings the kesExportPDF now running was given, "pageRange, bleedTop"; "" when none runs. InDesign drops a
		name it does not know before the method is called: one that is missing here was misspelt. Main thread. */
	KES_API std::string SettingsNow();
}

#endif // __KESExportPdf_h__

// End, KESExportPdf.h.
