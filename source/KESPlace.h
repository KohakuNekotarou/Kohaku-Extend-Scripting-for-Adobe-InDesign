//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - PUTTING AN ITEM SOMEWHERE, TURNED (2026-11-15): the matrix app.kesPutEach
//  gives an item - its shape as it was (its home matrix: scale, shear and turn kept), turned about a point of it and that
//  point put somewhere else.
//
//  A SPREAD'S FRAME: y goes DOWN. A turn is counted as rotationAngle counts it - counterclockwise as the page shows it, so
//   90 degrees takes what pointed right to pointing up the page.
//  A MATRIX as InDesign's PMMatrix holds one: x' = a x + c y + tx, y' = b x + d y + ty.
//
//  The standard library only - no SDK header - so a test program builds and runs it outside InDesign.
//
//========================================================================================

#pragma once
#ifndef __KESPlace_h__
#define __KESPlace_h__

namespace KESPlace
{
	struct Matrix
	{
		double a = 1.0, b = 0.0, c = 0.0, d = 1.0, tx = 0.0, ty = 0.0;
	};

	/** `home` turned by `turn` degrees about (homeX, homeY) - a point where home puts the item, its middle - and that point
		put at (x, y). The item keeps its shape: what home scales, shears and turns stays so, and the turn is added. */
	Matrix Placed(const Matrix& home, double homeX, double homeY, double x, double y, double turn);

	/** The turn a matrix shows, in degrees as rotationAngle counts them (-180 to 180): where it takes the item's own
		rightward direction. A matrix that only scales shows none. */
	double TurnOf(const Matrix& m);
}

#endif // __KESPlace_h__
