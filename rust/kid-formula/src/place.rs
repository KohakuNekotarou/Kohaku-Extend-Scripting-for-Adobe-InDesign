//! Putting an item somewhere, turned: the matrix app.kesPutEach gives an item - its shape as it was (its home matrix:
//! scale, shear and turn kept), turned about a point of it and that point put somewhere else.
//!
//! A spread's frame: y goes down. A turn is counted as rotationAngle counts it - counterclockwise as the page shows it,
//! so 90 degrees takes what pointed right to pointing up the page. A matrix as InDesign holds one:
//! x' = a x + c y + tx, y' = b x + d y + ty.
//!
//! The C++ the plug-in had until 2026-11-24 (KESPlace), moved line for line.

use std::f64::consts::PI;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Matrix {
    pub a: f64,
    pub b: f64,
    pub c: f64,
    pub d: f64,
    pub tx: f64,
    pub ty: f64,
}

impl Default for Matrix {
    fn default() -> Self {
        Matrix { a: 1.0, b: 0.0, c: 0.0, d: 1.0, tx: 0.0, ty: 0.0 }
    }
}

/// `home` turned by `turn` degrees about (home_x, home_y) - a point where home puts the item, its middle - and that
/// point put at (x, y). The item keeps its shape: what home scales, shears and turns stays so, and the turn is added.
pub fn placed(home: &Matrix, home_x: f64, home_y: f64, x: f64, y: f64, turn: f64) -> Matrix {
    // The turn as the page shows it, in a frame whose y goes down: (1, 0) goes to (cos, -sin) - up the page for 90.
    let r = turn * PI / 180.0;
    let (cs, sn) = (r.cos(), r.sin());
    // The rotation R: x' = cs x + sn y, y' = -sn x + cs y. The new matrix takes a point q of the item to
    // R (home(q) - h) + p: its linear part R home, its move R (home's move - h) + p.
    let (mx, my) = (home.tx - home_x, home.ty - home_y);
    Matrix {
        a: cs * home.a + sn * home.b,
        b: -sn * home.a + cs * home.b,
        c: cs * home.c + sn * home.d,
        d: -sn * home.c + cs * home.d,
        tx: cs * mx + sn * my + x,
        ty: -sn * mx + cs * my + y,
    }
}

/// The turn a matrix shows, in degrees as rotationAngle counts them (-180 to 180): where it takes the item's own
/// rightward direction. A matrix that only scales shows none.
pub fn turn_of(m: &Matrix) -> f64 {
    // The item's own rightward direction (1, 0) goes to (a, b); up the page is -y.
    (-m.b).atan2(m.a) * 180.0 / PI
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_matrix_placed() {
        let home = Matrix { a: 2.0, tx: 10.0, ty: 20.0, ..Matrix::default() };
        let there = placed(&home, 10.0, 20.0, 100.0, 200.0, 90.0);
        assert!((there.a).abs() < 1e-12 && (there.b + 2.0).abs() < 1e-12 && (there.tx - 100.0).abs() < 1e-9 && (there.ty - 200.0).abs() < 1e-9);
        assert!((turn_of(&there) - 90.0).abs() < 1e-9);
    }
}
