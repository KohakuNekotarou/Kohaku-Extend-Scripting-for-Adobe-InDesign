/* kid_draw.h - the C entry points of what draws with a formula and its paths (rust/kid-formula, in kohaku_kes.lib):
   a shape turned in space, a shape pushed back to a solid, an item put somewhere, a picture grown by rules, and
   what a text draws.

   The plug-in's KESTurn.cpp, KESSolid.cpp, KESPlace.cpp, KESGrow.cpp and KESPicture.cpp are the callers, and their
   headers say what each question is.

   PATHS AND LINES OF STRAIGHT PIECES cross as kid_curve.h says.
   A POSE is six numbers: spin, tip, roll, scale, depth, distance.   A LIGHT is three: x, y, z.
   A MATRIX is six: a, b, c, d, tx, ty. */

#ifndef KID_DRAW_H
#define KID_DRAW_H

#include "kid_curve.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The answer: yes or why not, and the paths (none on a "no"). */
KidAnswer* kid_turn(const KidPaths* flat, double middle_x, double middle_y, const double pose[6], double tolerance, size_t most_knots);
/* Where one place is seen, written through seen_x and seen_y, and how far it stands toward the eye through to_eye (which
   may be NULL): 1 when it is seen. The three are left as they were when the place is at the eye or behind it. */
int32_t kid_turn_see(const double pose[6], double middle_x, double middle_y, double x, double y, double depth, double* seen_x, double* seen_y, double* to_eye);
void    kid_turn_point(const double pose[6], double x, double y, double z, double out[3]);

/* The answer: yes or why not; on a yes the whole numbers are how many parts and then, for each part, 1 when it is the
   face and its paths - the real numbers each part's shade, how far it stands toward the eye, and its paths' numbers. */
KidAnswer* kid_solid(const KidPaths* flat, double middle_x, double middle_y, const double pose[6], double thick, const double light[3], double tolerance,
                     size_t most_parts);
double     kid_solid_tint(double shade, double dark, double lit);

void       kid_place_placed(const double home[6], double home_x, double home_y, double x, double y, double turn, double out[6]);
double     kid_place_turn_of(const double matrix[6]);

int32_t    kid_grow_is_rules(const uint8_t* utf8, size_t size);
/* The answer: yes or why not; whole numbers 0 and 1 are the fold and (1 or 0) the mirror - either way - and the lines
   grown follow them (none on a "no"). */
KidAnswer* kid_grow(const uint8_t* utf8, size_t size, size_t most_points);

/* How near a fit keeps to its curve, for a picture width by height: called back as kid_curve.h says of such functions. */
typedef double (*KidDrawTolerance)(void* context, double width, double height);
/* The answer: yes or why not; on a yes the whole numbers are how many levels and each level's paths, one after another. */
KidAnswer* kid_picture_draw(const uint8_t* utf8, size_t size, KidDrawTolerance tolerance, void* context, size_t most_knots, size_t levels);

#ifdef __cplusplus
}
#endif

#endif /* KID_DRAW_H */
