/* kid_bend.h - the C entry points of a shape bent along a line (rust/kid-formula's curve, in kohaku_kes.lib).

   The plug-in's KESBend.cpp is the one caller, and its header says what each question is. Paths cross as kid_curve.h says. */

#ifndef KID_BEND_H
#define KID_BEND_H

#include "kid_curve.h"

#ifdef __cplusplus
extern "C" {
#endif

/* How a shape is bent, and what the bent item remembers of it. */
typedef struct KidBend
{
	/* the box the shape is taken to fill; y grows downward */
	double   left, top, right, bottom;
	double   level;		/* what of the box lies on the line: 0 its bottom, 1 its top */
	double   offset;	/* how far along the line the box begins */
	double   twist;		/* half turns about the line on its whole length */
	/* what the item remembers besides (kid_bend does not read it) */
	double   matrix[6];	/* from the item's own coordinates to those the box is in */
	double   grown[3];	/* what making the item larger did to its paths since it was first bent: p is grown[0] p + (grown[1], grown[2]) */
	double   like[10];	/* of the bent paths as the item held them (kid_bend_taken): their middle, and eight sums */
	uint64_t frame;		/* and how many knots each path has, and which are closed */
	uint64_t token;		/* the line's own mark */
	uint32_t line;		/* the line's number in its document */
	uint32_t own;		/* the item's */
	int32_t  stretch;	/* 1: the box made as wide as the line is long */
	int32_t  flip;		/* 1: the line followed from its end */
} KidBend;

/* The answer: yes or why not, and the paths made. scale: how many times as large the shape is since its box was taken. */
KidAnswer* kid_bend(const KidPaths* paths, const KidPaths* line, const KidBend* how, double scale, double tolerance, size_t most_knots);
/* The bent paths as the item holds them, noted in `what`. The answer: yes. */
KidAnswer* kid_bend_taken(KidBend* what, const KidPaths* written);
/* The answer: yes when the paths are still those kid_bend_taken noted, as they were or all made larger or smaller evenly - which
   is then put into what->grown, and they are noted as they are now. No when one of them was changed otherwise. */
KidAnswer* kid_bend_same(KidBend* what, const KidPaths* now);
/* The answer: text 0, for a label. */
KidAnswer* kid_bend_keep(const KidBend* what, const KidPaths* flat);
/* The answer: yes with the shape as it was, `what` filled in - no when the text is none that kid_bend_keep wrote. */
KidAnswer* kid_bend_kept(const uint8_t* text, size_t size, KidBend* what);

#ifdef __cplusplus
}
#endif

#endif /* KID_BEND_H */
