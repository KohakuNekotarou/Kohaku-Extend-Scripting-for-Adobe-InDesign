//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign: one code point put at the end of a UTF-8 string. Nothing of InDesign's in it, so that
//  the parts tested outside InDesign take it too.
//
//========================================================================================

#ifndef __KESUtf8_h__
#define __KESUtf8_h__

#include <string>

namespace KESUtf8
{
	/** cp as UTF-8. What a control character or an invisible one is shown as is the caller's to say first. */
	inline void Append(std::string& out, unsigned long cp)
	{
		if (cp < 0x80)
			out += static_cast<char>(cp);
		else if (cp < 0x800)
		{
			out += static_cast<char>(0xC0 | (cp >> 6));
			out += static_cast<char>(0x80 | (cp & 0x3F));
		}
		else if (cp < 0x10000)
		{
			out += static_cast<char>(0xE0 | (cp >> 12));
			out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
			out += static_cast<char>(0x80 | (cp & 0x3F));
		}
		else
		{
			out += static_cast<char>(0xF0 | (cp >> 18));
			out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
			out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
			out += static_cast<char>(0x80 | (cp & 0x3F));
		}
	}
}	// namespace KESUtf8

#endif	// __KESUtf8_h__

// End, KESUtf8.h.
