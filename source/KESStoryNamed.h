//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESStoryNamed.h - which story an id names, one check for every tool and script name that takes one
//
//========================================================================================

#pragma once
#ifndef __KESStoryNamed_h__
#define __KESStoryNamed_h__

#include <string>
#include <vector>

#include "UIDRef.h"
#include "KESDoor.h"			// KES_API

class IDocument;

namespace KESStoryNamed
{
	/** The document asked for: named as capture, sql and values name one (KESDocumentChoice), or - wanted empty - the
		ACTIVE one. nil when there is none (why says so). */
	KES_API IDocument* Document(std::string& why, const std::string& wanted = std::string());

	/** The story an id names - "u109" (hex, as a snippet writes Self) or 265 (a script's story.id) - in the document's
		USER-ACCESSIBLE list only: an id outside it is refused before anything touches it, since the XML backing store is one
		such and exporting it crashes InDesign. (2026-10-28 - one check, so the tools cannot come to accept different ids.)
		@param document IN as Document's wanted.
		@return false when the id is refused (why says so). */
	KES_API bool Find(const std::string& storyId, UIDRef& found, std::string& why, const std::string& document = std::string());

	/** The ids of the document's user-accessible stories, as Find takes them ("u109") - the list Find checks an id against.
		(2026-11-03, for text_focus pin's find with no story, which looks in each.)
		@return false when there is no active document or no list (why says so). */
	bool Ids(std::vector<std::string>& ids, std::string& why, const std::string& document = std::string());
}

#endif // __KESStoryNamed_h__

// End, KESStoryNamed.h.
