/* kid_engrave.h - the C entry points of the engraving (rust/kid-formula's engrave, in kohaku_idmcp.lib): a picture's
   darkness turned into lines that follow it, each a closed outline as wide as the picture is dark there.

   The plug-in's KESEngrave.cpp is the one caller.

   THE SETTINGS are a text of formulas (spacing = 2, width = dark * spacing, ...): unit is points in the rulers' unit
   (spacing, follow and reach are written in it) and line_unit points in a stroke weight's (thin and thick).

   THE PICTURE crosses as two grids of width * height floats, rows from the top: how dark each pixel shows on white paper
   and how much of the pixel the picture covers, 0 to 1 each - at most 1600 pixels on a side - and the box the grid
   fills, in pasteboard points (y grows downward). GUIDES cross as paths (kid_curve.h): only their anchors are read, as
   the points of lines the engraving's lines turn to follow near them; null for none. */

#ifndef KID_ENGRAVE_H
#define KID_ENGRAVE_H

#include "kid_curve.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The answer: yes with eight real numbers - spacing, thin, thick, follow, reach, angle, gap, seed (points, degrees) -
   or why not, in words that say what to write instead. */
KidAnswer* kid_engrave_settings(const uint8_t* text, size_t len, double unit, double line_unit);

/* The answer: yes with two whole numbers - how many outlines, how many knots - and after them the outlines, as
   kid_curve answers paths (closed, in pasteboard points); or why not, in words that say what to change (a spacing to
   make it, nothing dark enough to engrave). most_knots is the ceiling on the knots of all the outlines together. */
KidAnswer* kid_engrave(const float* dark, const float* cover, size_t width, size_t height,
                       double left, double top, double right, double bottom,
                       const KidPaths* guides, const uint8_t* text, size_t len,
                       double unit, double line_unit, size_t most_knots);

#ifdef __cplusplus
}
#endif

#endif /* KID_ENGRAVE_H */
