//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESDoor.h - what the scripting extension (KES) hands to Kohaku MCP for Adobe InDesign: KES_API on a function, and the stamp
//
//  Every function of KES's that the MCP side calls is marked KES_API: exported from KES's .pln, imported by the other. While
//  both sides are one .pln the mark is empty. The headers that carry it are the door headers, buildproj/door-headers.txt;
//  the MCP side includes no other header of KES's.
//
//  The two are built from one checkout and match exactly or not at all, so before its first call the MCP side looks in KES's
//  module for a function whose NAME carries the stamp's number (GetProcAddress of KES_DOOR_NAME). None: another KES, and
//  nothing of it is called. A door header changed in anything but a comment: the number goes up.
//
//========================================================================================

#pragma once
#ifndef __KESDoor_h__
#define __KESDoor_h__

#if defined(KES_DOOR_EXPORTS)
#define KES_API __declspec(dllexport)
#elif defined(KES_DOOR_IMPORTS)
#define KES_API __declspec(dllimport)
#else
#define KES_API
#endif

#define KES_DOOR_STAMP 29

#define KES_DOOR_JOINED(a, b) a##b
#define KES_DOOR_JOIN(a, b) KES_DOOR_JOINED(a, b)
#define KES_DOOR_QUOTED(a) #a
#define KES_DOOR_QUOTE(a) KES_DOOR_QUOTED(a)
#define KES_DOOR_FUNCTION KES_DOOR_JOIN(KESDoor_, KES_DOOR_STAMP)
#define KES_DOOR_NAME KES_DOOR_QUOTE(KES_DOOR_FUNCTION)

/** The stamp: there under this name, or another KES. Both halves of KES export it. @return the number. */
extern "C" KES_API int KES_DOOR_FUNCTION();

/** The version of the KES that was found, for ping's words (asked off the main thread). Its name never changes. */
extern "C" KES_API const char* KESVersion();

/** The commit this half of KES was built from: git's short hash, "+dirty" when tracked files differed from it, "unknown" without
	git. Each half exports its own; ping reads both by this name (KIDMCPBuildStamp.cpp). */
extern "C" KES_API const char* KESCommit();

#endif // __KESDoor_h__

// End, KESDoor.h.
