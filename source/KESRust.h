//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - HOW THE C++ READS AN ANSWER OF THE RUST PARTS (2026-11-24).
//
//  The parts of the plug-in that touch nothing of the SDK and nothing of Windows - readers of somebody else's bytes,
//  arithmetic - are written in Rust (rust/, linked as kohaku_idmcp.lib). Each keeps its C++ header, and its .cpp hands
//  every question on through C entry points (rust/include/kid/*.h). The small ones share one answer, rust/include/kid/kid.h:
//  a "yes" or a "no" with its reason, and three lists - whole numbers, real numbers, texts - whose meaning the
//  question's own declaration states. This header is that answer held from C++: given back when the holder goes, and
//  read with bounds, so that a list shorter than expected reads as zeros and empty texts rather than past its end.
//
//  NOTHING OF THE SDK, and all of it inline: the offline tests of the parts include it as it is.
//  (The PDF and SVG readers came first and have answers of their own: KESPdfRead.cpp, KESSvg.cpp.)
//
//  THE HOLDER ITSELF IS rust/include/kid/kid.hpp SINCE 2026-11-25 (namespace KidRust): another Kohaku plug-in reads the
//   same answer the same way. This header takes its names into KESRust - by using-declarations, not a
//   namespace alias, because KESRustPaths.h and KESRustStory.h open the namespace again.
//
//========================================================================================

#pragma once
#ifndef __KESRust_h__
#define __KESRust_h__

#include "kid/kid.hpp"

namespace KESRust
{
	using KidRust::Bytes;
	using KidRust::Answer;
	using KidRust::Strings;
}

#endif // __KESRust_h__

// End, KESRust.h.
