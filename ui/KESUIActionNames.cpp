//========================================================================================
//
//  KESUIActionNames.cpp - see KESUIActionNames.h. No state in this file: both plug-ins may compile it.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "PMString.h"

#include <cctype>
#include <string>

// Project includes:
#include "KESUIActionNames.h"


/** An action's name as a person would see it on the menu.

	TRANSLATED, AND THAT IS A DECISION RATHER THAN A DEFAULT. IActionManager::GetActionName
	hands back the REGISTERED name, which is neither translated nor what appears on screen:
	measured 2026-08-29, action 268 came back as "&About Shuksan..." - Shuksan being InDesign's
	development code name. => An untranslated name cannot be matched against what the user is
	looking at, in ANY locale, so it is useless for the one job this column has.
	Through the DOM (which this file used until 2026-08-29) the same action read its name in the UI's language ("About InDesign..." in English).

	Translate() MUST COME BEFORE SetTranslatable(kFalse), and getting that backwards fails
	SILENTLY - PMString.h:687, and measured on this project in another file: asking a string that
	has been told not to translate to translate does nothing and reports success.

	THE AMPERSAND IS THE KEYBOARD ACCELERATOR ("Cu&t"), which Windows consumes when it draws the
	menu, so it is not part of what anybody sees. It is stripped here rather than left for every
	reader to explain to themselves.
	A DOUBLED "&&" IS A LITERAL AMPERSAND by the same convention, so it collapses to one rather
	than vanishing.

	MATCHING IS STILL BY ID, NEVER BY NAME - the tools' descriptions say so, and translation is
	exactly why. This column is for a person (or a model) to CONFIRM which item was meant.
*/
std::string KESUIActionNames::WithoutMnemonics(const std::string& raw)
{
	std::string out;
	out.reserve(raw.size());

	for (size_t i = 0; i < raw.size(); ++i)
	{
		if (raw[i] != '&')
		{
			out += raw[i];
			continue;
		}
		if (i + 1 < raw.size() && raw[i + 1] == '&')
		{
			out += '&';					// "&&" is one real ampersand
			++i;
		}
		// a lone '&' marks the next character as the accelerator: drop it
	}

	return out;
}


std::string KESUIActionNames::DisplayName(PMString name)
{
	name.Translate();					// first - see above
	name.SetTranslatable(kFalse);
	return WithoutMnemonics(name.GetUTF8String());
}


/** An action's name, as DisplayName shows it, with a mark when it is a STRING KEY the string table handed back instead of
	words (2026-10-17 - the open proposal from another plug-in's tier switch of 10-14). The shape: "0x", hex digits, then a name ending
	"Key", no blank - "0x1EA600kOtherRowMenuKey", or "0x...InternalPopupMenuNameKey".
	WHY: on 2026-10-14 a new key of another plug-in whose length and character sum matched a key of a table that is not translated came
	 back as one of InDesign's internal names. The menu showed it to a person,
	 this listing printed it as if it were a name, and nothing said that a key is not a name. The resource was right; only
	 reading the words found it. */
std::string KESUIActionNames::ShownName(PMString raw)
{
	std::string shown = DisplayName(raw);
	if (shown.size() < 8 || shown.compare(0, 2, "0x") != 0 || shown.find(' ') != std::string::npos
		|| shown.compare(shown.size() - 3, 3, "Key") != 0)
		return shown;
	size_t i = 2;
	while (i < shown.size() && ((shown[i] >= '0' && shown[i] <= '9') || (shown[i] >= 'a' && shown[i] <= 'f')
								|| (shown[i] >= 'A' && shown[i] <= 'F')))
		++i;
	if (i < 4)
		return shown;
	return shown + "  [UNTRANSLATED KEY - the string table gave the key back, not words: a key missing from the "
				   "plug-in's tables, or one that collides with another table's (same length and character sum)]";
}


/** A name without the accelerator a Japanese UI shows after it: "Layer(&L)" reads "Layer(L)" once the & is gone, and
	"Export(&E)..." "Export(E)..." - the "(L)" is no part of the name (app.kesPlugInDetails' lists, 2026-11-25). */
std::string KESUIActionNames::WithoutTrailingAccelerator(std::string s)
{
	const bool dots = s.size() > 3 && s.compare(s.size() - 3, 3, "...") == 0;
	if (dots)
		s.erase(s.size() - 3);
	const size_t n = s.size();
	if (n >= 4 && s[n - 1] == ')' && s[n - 3] == '(' && ::isalnum(static_cast<unsigned char>(s[n - 2])))
		s.erase(n - 3);
	return dots ? s + "..." : s;
}

// End, KESUIActionNames.cpp.
