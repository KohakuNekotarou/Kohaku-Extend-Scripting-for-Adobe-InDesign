//========================================================================================
//
//  KESExportPdf.cpp - see KESExportPdf.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IExtendScriptUtils.h"		// RunScriptInEngine
#include "IScript.h"
#include "IScriptInfoManager.h"		// a setting's name
#include "IScriptRequestData.h"
#include "IScriptUtils.h"

#include "ErrorUtils.h"
#include "ScriptData.h"
#include "ScriptingDefs.h"			// p_Arguments - what a script reads as arguments[n]
#include "Utils.h"

#include "KESExportPdf.h"
#include "KESImageExport.h"			// FileToWrite, WideOf
#include "KESScriptingDefs.h"
#include "KESWriteSafely.h"			// MakeBeside - whether a file may be written there

#include <windows.h>

namespace
{
/** The script: arguments[0] the document or the book, [1] the File, [2] the settings (0: none), [3] the preset or its name (0: none),
	[4] whether the PDF is an interactive one. */
const char* const kScript =
R"KJS((function (HOLDER, TO, GIVEN, PRESET, INTERACTIVE) {
var NAME = "kesExportPDF";
var prefs = INTERACTIVE ? app.interactivePDFExportPreferences : app.pdfExportPreferences;
var others = INTERACTIVE ? app.pdfExportPreferences : app.interactivePDFExportPreferences;
// What no preset holds begins from here, not from what the last export left.
var OWN = { pageRange: PageRange.ALL_PAGES, viewPDF: false, useSecurity: false, preserveInDesignEditingCapabilities: false, exportHiddenSpread: false };
// (Into a variable first: what "return from[k]" itself throws for a name the object does not have goes past the try.)
function read(from, k) { try { var v = from[k]; return v; } catch (e) { return undefined; } }
function same(a, b) {
	if (typeof a == "number" && typeof b == "number") return Math.abs(a - b) < 0.01;
	return a == b || String(a) == String(b);
}
// Twice: one setting may wait for another (a profile for its colour conversion).
function put(into, values) {
	var faults = {};
	for (var turn = 0; turn < 2; turn++) {
		faults = {};
		for (var k in values) {
			if (!(k in into)) continue;
			try { if (!same(read(into, k), values[k])) into[k] = values[k]; }
			catch (e) { faults[k] = e.message; }
		}
	}
	return faults;
}
function check(into, values, faults) {
	for (var k in faults) throw new Error("nothing was exported: " + k + " = " + String(values[k]) + ": " + faults[k]);
	for (var k in values) {
		if (!(k in into)) continue;
		var now = read(into, k);
		if (typeof values[k] == "string" || now === undefined || typeof now != typeof values[k] || same(now, values[k])) continue;
		throw new Error("nothing was exported: InDesign does not take " + k + " = " + String(values[k]) + " beside the other settings, it stays " + String(now));
	}
}
var settings = GIVEN ? GIVEN : {}, any = false;
for (var k in settings) {
	any = true;
	if (k in prefs) continue;
	if (k in others) throw new Error(k + (INTERACTIVE ? " is a setting of a PDF for print: leave the last argument out" : " is a setting of an interactive PDF: give true as the last argument"));
	throw new Error(k + " is no setting of app." + (INTERACTIVE ? "interactivePDFExportPreferences" : "pdfExportPreferences"));
}
if (GIVEN && !any) throw new Error("the settings hold no name InDesign knows: give them by the names of app." + (INTERACTIVE ? "interactivePDFExportPreferences" : "pdfExportPreferences"));
if (PRESET && PRESET.constructor.name != "PDFExportPreset") {
	var called = String(PRESET);
	PRESET = app.pdfExportPresets.itemByName(called);
	if (!PRESET.isValid) throw new Error("no PDF export preset is named \"" + called + "\"; there are: " + app.pdfExportPresets.everyItem().name.join("; "));
}
// InDesign writes every page when asked for one the document has not.
if (typeof settings.pageRange == "string" && HOLDER.constructor.name == "Document") {
	var asked = settings.pageRange.split(",");
	for (var a = 0; a < asked.length; a++) {
		var ends = /^\s*(\d+)\s*(?:-\s*(\d+)\s*)?$/.exec(asked[a]);
		for (var b = 1; ends && b < 3; b++)
			if (ends[b] && !HOLDER.pages.itemByName(ends[b]).isValid)
				throw new Error("nothing was exported: there is no page " + ends[b] + "; the pages: " + HOLDER.pages.everyItem().name.join(", "));
	}
}
var was = {}, all = prefs.properties, temp = null;
for (var k in all) if (k != "parent") was[k] = all[k];
try {
	put(prefs, OWN);
	if (INTERACTIVE) {
		check(prefs, settings, put(prefs, settings));
		HOLDER.exportFile(ExportFormat.INTERACTIVE_PDF, TO, false);
	} else {
		var left = app.pdfExportPresets.itemByName(NAME);
		if (left.isValid) left.remove();
		temp = PRESET ? PRESET.duplicate() : app.pdfExportPresets.add();
		temp.name = NAME;
		var faults = put(temp, settings), apart = {};
		check(temp, settings, faults);
		for (var k in settings) if (!(k in temp)) apart[k] = settings[k];
		check(prefs, apart, put(prefs, apart));
		HOLDER.exportFile(ExportFormat.PDF_TYPE, TO, false, temp);
	}
} finally {
	if (temp) temp.remove();
	put(prefs, was);
}
})(arguments[0], arguments[1], arguments[2], arguments[3], arguments[4])
)KJS";

/** The settings of the export now running (SettingsNow). */
std::string gSettings;

/** Holds them, while it stands. */
class Named
{
public:
	Named(const ScriptData& settings, const RequestContext& context)
	{
		ScriptRecordData record;
		InterfacePtr<IScriptInfoManager> info(Utils<IScriptUtils>()->QueryScriptInfoManager(context));
		if (info == nil || settings.GetRecord(record) != kSuccess)
			return;
		for (const ScriptIDValuePair& one : record)
			gSettings += (gSettings.empty() ? "" : ", ") + std::string(info->FindPropertyName(one.Key(), kPropertyElement).GetUTF8String());
	}
	~Named() { std::string().swap(gSettings); }

	Named(const Named&) = delete;
	Named& operator=(const Named&) = delete;
};

/** An argument as the script takes it: 0 when it was left out. */
ScriptData Given(IScriptRequestData* data, const ScriptID& key)
{
	ScriptData given;
	if (data->ExtractRequestData(key, given) == kSuccess && !given.IsEmpty())
		return given;
	return ScriptData(static_cast<int16>(0), kTrue);
}

}	// anonymous namespace


ErrorCode KESExportPdf::Export(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	Utils<IExtendScriptUtils> utils;
	if (!utils.Exists())
	{
		why = "the ExtendScript utilities could not be reached";
		return kFailure;
	}
	IDFile file;
	std::string path;
	if (!KESImageExport::FileToWrite(data, file, path, why))
		return kInvalidParameterError;
	// Asked as every file of this plug-in is: the file made beside it goes again, and InDesign writes the PDF itself.
	std::wstring beside;
	if (!KESWriteSafely::MakeBeside(KESImageExport::WideOf(file), beside, why))
	{
		why = "the PDF was not written - " + why + " " + path;
		return kFailure;
	}
	::DeleteFileW(beside.c_str());

	const ScriptData settings = Given(data, ScriptID(p_KESPDFSettings));
	const ScriptData preset = Given(data, ScriptID(p_KESPDFPreset));
	ScriptData asked;
	bool16 interactive = kFalse;
	if (data->ExtractRequestData(ScriptID(p_KESInteractive), asked) == kSuccess && !asked.IsEmpty())
		asked.GetBoolean(&interactive);
	ScriptData named;
	if (interactive && data->ExtractRequestData(ScriptID(p_KESPDFPreset), named) == kSuccess && !named.IsEmpty())
	{
		why = "a preset is for a PDF for print: an interactive one takes settings alone";
		return kInvalidParameterError;
	}
	ScriptListData given;
	given.push_back(ScriptData(script));
	given.push_back(ScriptData(file));
	given.push_back(settings);
	given.push_back(preset);
	given.push_back(ScriptData(static_cast<int16>(interactive ? 1 : 0), kTrue));
	ScriptRecordData arguments;
	arguments.push_back(ScriptIDValuePair(ScriptID(p_Arguments), ScriptData(given)));

	PMString text;
	text.SetTranslatable(kFalse);
	text.SetUTF8String(kScript);
	ScriptData job, result;
	job.SetPMString(text);
	// (An engine of its own: the caller's may be Python's or UXP's, and "main" is emptied at a script's end.)
	PMString engine("KohakuExtendScriptingExportPDF"), undoName("Export PDF"), errorString;
	engine.SetTranslatable(kFalse);
	undoName.SetTranslatable(kFalse);
	const Named running(settings, data->GetRequestContext());
	const ErrorCode ran = utils->RunScriptInEngine(engine, job, arguments, result, errorString, kFalse /*showErrorAlert*/,
												   kFalse /*invokeDebugger*/, RunScriptParams::kUndoEntireScript, undoName);
	if (ran != kSuccess || !errorString.IsEmpty())
	{
		errorString.SetTranslatable(kFalse);
		why = errorString.GetUTF8String().c_str();
		const std::string before = "Uncaught JavaScript exception: ";
		if (why.compare(0, before.size(), before) == 0)
			why.erase(0, before.size());
		if (why.empty())
			why = "error " + std::to_string(ran);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		return kFailure;
	}
	data->AppendReturnData(script, methodID, ScriptData(file));
	return kSuccess;
}

std::string KESExportPdf::SettingsNow()
{
	return gSettings;
}

// End, KESExportPdf.cpp.
