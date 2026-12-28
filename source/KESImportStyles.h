//========================================================================================
//
//  KESImportStyles.h - document.kesImportStyles(format, from, names[, globalStrategy]) (2026-12-14): the styles named, and
//  only those, loaded from another InDesign document or template - the DOM's importStyles with the choice the Load Styles
//  dialog gives a person.
//
//  THE DOM CANNOT: document.importStyles(format, from, globalStrategy) loads every style of the kind; the list a person ticks
//   in Load Paragraph Styles... is not in it (StyleClashResolutionTypes.h: kLoadSelectively "currently not available through
//   scripting").
//  MEASURED FIRST (2026-11-22, a probe - paragraph styles at the root, the source open):
//   kLoadStyleCmdBoss made as importStyles makes it, with kLoadSelectively and an import status for each of the source's
//   styles, loaded the ones marked and no other, in one undo step; the maps' keys are the styles' untranslated paths
//   (NormalParagraphStyle for [Basic Paragraph]); a style a chosen one is based on comes with it, as in the dialog; the item
//   list is the target's workspace; no style types need setting.
//  A style in a group is marked by the source's own GetFullPath(kFalse), never by a path built here; object styles go through
//   IObjectStylesFacade::LoadObjectStyles with the same three maps; a source that is not open is opened here without a window and closed again.
//  The names a script gives are the XPath tree's (KESStyleName::OfPath): a group's path joined by ":", [Basic
//  Paragraph] in every language.
//
//========================================================================================

#ifndef __KESImportStyles_h__
#define __KESImportStyles_h__

#include <string>

class IScript;
class IScriptRequestData;

namespace KESImportStyles
{
	/** document.kesImportStyles: nothing returned. @return kSuccess, or an error with why in words - nothing loaded then. */
	ErrorCode ImportStyles(IScriptRequestData* data, IScript* script, std::string& why);
}

#endif // __KESImportStyles_h__

// End, KESImportStyles.h.
