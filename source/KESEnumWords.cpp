//========================================================================================
//
//  KESEnumWords.cpp - see KESEnumWords.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "GUID.h"					// DECLARE_GUID - KESScriptingDefs.h declares its objects' CLSIDs with it
#include "ScriptData.h"
#include "ScriptingDefs.h"			// en_MiterEndJoin ... en_UIGray - InDesign's own members

#include "KESScriptingDefs.h"	// en_KES... - this plug-in's members
#include "KESEnumWords.h"

namespace
{
using KESEnumWords::Word;

// InDesign's own, with the words the methods took before (2026-11-16: the codes as measured - see the header).
const Word kEndJoinWords[] = {
	{ en_MiterEndJoin, "miter" },
	{ en_RoundEndJoin, "round" },
	{ en_BevelEndJoin, "bevel" },
};
const Word kLocationWords[] = {
	{ en_Before, "before" },
	{ en_After, "after" },
};
const Word kColorSpaceWords[] = {
	{ en_RGBcolor, "rgb" },
	{ en_CMYKcolor, "cmyk" },
	{ en_UIGray, "gray" },
};

// This plug-in's, in the order of their Enum blocks in KES.fr.
const Word kShapeNameWords[] = {
	{ en_KESShapeCircle, "circle" },
	{ en_KESShapePolygon, "polygon" },
	{ en_KESShapeStar, "star" },
	{ en_KESShapeRose, "rose" },
	{ en_KESShapeSpirograph, "spirograph" },
	{ en_KESShapeEpitrochoid, "epitrochoid" },
	{ en_KESShapeLissajous, "lissajous" },
	{ en_KESShapeSuperformula, "superformula" },
	{ en_KESShapeSuperellipse, "superellipse" },
	{ en_KESShapeHeart, "heart" },
	{ en_KESShapeButterfly, "butterfly" },
	{ en_KESShapeSpiral, "spiral" },
	{ en_KESShapeLogSpiral, "logspiral" },
	{ en_KESShapeHelix, "helix" },
	{ en_KESShapeGoldenSpiral, "goldenspiral" },
	{ en_KESShapeGoldenRectangle, "goldenrectangle" },
	{ en_KESShapeSunflower, "sunflower" },
	{ en_KESShapeHarmonograph, "harmonograph" },
	{ en_KESShapeMaurer, "maurer" },
	{ en_KESShapeCycloid, "cycloid" },
	{ en_KESShapeWave, "wave" },
	{ en_KESShapeZigzag, "zigzag" },
	{ en_KESShapeGear, "gear" },
	{ en_KESShapeFlower, "flower" },
	{ en_KESShapeHypocycloid, "hypocycloid" },
	{ en_KESShapeEpicycloid, "epicycloid" },
	{ en_KESShapeLemniscate, "lemniscate" },
	{ en_KESShapeKnot, "knot" },
	{ en_KESShapeTeardrop, "teardrop" },
	{ en_KESShapeBlob, "blob" },
	{ en_KESShapeRings, "rings" },
	{ en_KESShapeGuilloche, "guilloche" },
	{ en_KESShapeKoch, "koch" },
	{ en_KESShapeSnowflake, "snowflake" },
	{ en_KESShapeDragon, "dragon" },
	{ en_KESShapeHilbert, "hilbert" },
	{ en_KESShapeSierpinski, "sierpinski" },
	{ en_KESShapeGosper, "gosper" },
	{ en_KESShapeTree, "tree" },
	{ en_KESShapeFern, "fern" },
	{ en_KESShapeCassini, "cassini" },
	{ en_KESShapeMetaballs, "metaballs" },
	{ en_KESShapeContours, "contours" },
};
const Word kItemPartWords[] = {
	{ en_KESItemPartAny, "any" },
	{ en_KESItemPartFill, "fill" },
	{ en_KESItemPartStroke, "stroke" },
};
const Word kTightnessWords[] = {				// KESLineViolations.cpp's words
	{ en_KESTightnessVeryLoose, "veryLoose" },
	{ en_KESTightnessLoose, "loose" },
	{ en_KESTightnessNormal, "normal" },
	{ en_KESTightnessTight, "tight" },
	{ en_KESTightnessVeryTight, "veryTight" },
	{ en_KESTightnessUnknown, "unknown" },
};
const Word kKinsokuWords[] = {				// KESLineViolations.cpp's words
	{ en_KESKinsokuNone, "none" },
	{ en_KESKinsokuPushedIn, "pushedIn" },
	{ en_KESKinsokuPushedOut, "pushedOut" },
	{ en_KESKinsokuHanging, "hanging" },
	{ en_KESKinsokuUnknown, "unknown" },
};
const Word kDestinationStateWords[] = {		// KESXRefState.cpp's words
	{ en_KESDestinationStateOk, "ok" },
	{ en_KESDestinationStateMissing, "missing" },
	{ en_KESDestinationStateHiddenLayer, "hiddenLayer" },
	{ en_KESDestinationStateHiddenCondition, "hiddenCondition" },
	{ en_KESDestinationStateHiddenItem, "hiddenItem" },
	{ en_KESDestinationStateMasterPage, "masterPage" },
	{ en_KESDestinationStatePasteboard, "pasteboard" },
	{ en_KESDestinationStateOverset, "overset" },
	{ en_KESDestinationStateDeleted, "deleted" },
	{ en_KESDestinationStateNote, "note" },
	{ en_KESDestinationStateOtherLocation, "otherLocation" },
	{ en_KESDestinationStateUnknown, "unknown" },
};
const Word kPlugInStateWords[] = {			// KESPlugIns.cpp's words
	{ en_KESPlugInStateLoaded, "loaded" },
	{ en_KESPlugInStateNotForThisProduct, "not for this product" },
	{ en_KESPlugInStateNotForThisFeatureSet, "not for this feature set" },
	{ en_KESPlugInStateFailed, "failed" },
	{ en_KESPlugInStateNotLoaded, "not loaded" },
};
const Word kPlugInImportanceWords[] = {
	{ en_KESPlugInImportanceCritical, "critical" },
	{ en_KESPlugInImportanceDefault, "default" },
	{ en_KESPlugInImportanceIgnore, "ignore" },
};
const Word kSpellingErrorKindWords[] = {		// KESSpelling.cpp's words
	{ en_KESSpellingErrorKindMisspelled, "misspelled" },
	{ en_KESSpellingErrorKindRepeated, "repeated" },
	{ en_KESSpellingErrorKindUncapitalized, "uncapitalized" },
	{ en_KESSpellingErrorKindUncapitalizedSentence, "uncapitalized sentence" },
	{ en_KESSpellingErrorKindUnchecked, "unchecked" },
};
const Word kEpubPageBreakSourceWords[] = {	// KESEpubPrefs.cpp's words
	{ en_KESEpubPageBreakSourceNone, "none" },
	{ en_KESEpubPageBreakSourceIsbn, "isbn" },
	{ en_KESEpubPageBreakSourceOther, "other" },
};
const Word kPlugInKindWords[] = {			// KESPlugInManager.cpp's words (2026-11-25)
	{ en_KESPlugInKindRequired, "required" },
	{ en_KESPlugInKindAdobe, "adobe" },
	{ en_KESPlugInKindOther, "other" },
	{ en_KESPlugInKindThis, "this" },
};

ScriptData Text(const std::string& utf8)
{
	PMString text;
	text.SetUTF8String(utf8);
	text.SetTranslatable(kFalse);
	ScriptData value;
	value.SetPMString(text);
	return value;
}

}	// anonymous namespace

// Constant tables, each its words and their count: set before any code runs, in any order of the files.
#define KES_ENUM_TABLE(words) { words, sizeof(words) / sizeof(words[0]) }
const KESEnumWords::Table KESEnumWords::kEndJoin = KES_ENUM_TABLE(kEndJoinWords);
const KESEnumWords::Table KESEnumWords::kLocation = KES_ENUM_TABLE(kLocationWords);
const KESEnumWords::Table KESEnumWords::kColorSpace = KES_ENUM_TABLE(kColorSpaceWords);
const KESEnumWords::Table KESEnumWords::kShapeName = KES_ENUM_TABLE(kShapeNameWords);
const KESEnumWords::Table KESEnumWords::kItemPart = KES_ENUM_TABLE(kItemPartWords);
const KESEnumWords::Table KESEnumWords::kTightness = KES_ENUM_TABLE(kTightnessWords);
const KESEnumWords::Table KESEnumWords::kKinsoku = KES_ENUM_TABLE(kKinsokuWords);
const KESEnumWords::Table KESEnumWords::kDestinationState = KES_ENUM_TABLE(kDestinationStateWords);
const KESEnumWords::Table KESEnumWords::kPlugInState = KES_ENUM_TABLE(kPlugInStateWords);
const KESEnumWords::Table KESEnumWords::kPlugInImportance = KES_ENUM_TABLE(kPlugInImportanceWords);
const KESEnumWords::Table KESEnumWords::kSpellingErrorKind = KES_ENUM_TABLE(kSpellingErrorKindWords);
const KESEnumWords::Table KESEnumWords::kEpubPageBreakSource = KES_ENUM_TABLE(kEpubPageBreakSourceWords);
const KESEnumWords::Table KESEnumWords::kPlugInKind = KES_ENUM_TABLE(kPlugInKindWords);
#undef KES_ENUM_TABLE

const char* const KESEnumWords::kNotAMember = "another enumeration's member";


/* AsWord
*/
void KESEnumWords::AsWord(ScriptData& value, const Table& table)
{
	if (value.GetType() != ScriptData::s_enumeration)
		return;
	ScriptID member;
	if (value.GetEnumeration(&member) != kSuccess)
		return;
	std::string word = KESEnumWords::kNotAMember;
	for (size_t i = 0; i < table.fCount; ++i)
		if (table.fWords[i].fID == member.Get())
		{
			word = table.fWords[i].fWord;
			break;
		}
	value = Text(word);
}


/* EnumOf
*/
ScriptData KESEnumWords::EnumOf(const Table& table, const std::string& word)
{
	for (size_t i = 0; i < table.fCount; ++i)
		if (word == table.fWords[i].fWord)
			return ScriptData(ScriptID(table.fWords[i].fID));
	return Text(word);
}

// End, KESEnumWords.cpp.
