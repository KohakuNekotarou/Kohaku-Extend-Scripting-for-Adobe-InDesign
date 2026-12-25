//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - putting an item somewhere, turned (KESPlace.h says what and why).
//
//  THE ARITHMETIC IS THE RUST PART'S (rust/kid-formula, its place; 2026-11-24): this file hands every question on
//   through rust/include/kid/kid_draw.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"		// the precompiled header; the offline test supplies a stub of the same name

#include "KESPlace.h"

#include "kid/kid_draw.h"

namespace
{

/** A matrix as the six numbers the Rust part takes. */
struct Six
{
	double	numbers[6];
	explicit Six(const KESPlace::Matrix& m)
	{
		numbers[0] = m.a;
		numbers[1] = m.b;
		numbers[2] = m.c;
		numbers[3] = m.d;
		numbers[4] = m.tx;
		numbers[5] = m.ty;
	}
};

}	// anonymous namespace

KESPlace::Matrix KESPlace::Placed(const Matrix& home, double homeX, double homeY, double x, double y, double turn)
{
	const Six six(home);
	double placed[6] = { home.a, home.b, home.c, home.d, home.tx, home.ty };
	::kid_place_placed(six.numbers, homeX, homeY, x, y, turn, placed);
	Matrix out;
	out.a = placed[0];
	out.b = placed[1];
	out.c = placed[2];
	out.d = placed[3];
	out.tx = placed[4];
	out.ty = placed[5];
	return out;
}

double KESPlace::TurnOf(const Matrix& m)
{
	const Six six(m);
	return ::kid_place_turn_of(six.numbers);
}

// End, KESPlace.cpp.
