/* OpenPlanet Engine - deterministic math for the synchronized simulation (see PortMath.h).
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Algorithms and coefficients: fdlibm 5.3 (k_sin.c, k_cos.c, e_rem_pio2.c,
 * s_atan.c, e_atan2.c) as found in FreeBSD msun and musl:
 *
 *   Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
 *   Developed at SunSoft, a Sun Microsystems, Inc. business.
 *   Permission to use, copy, modify, and distribute this
 *   software is freely granted, provided that this notice
 *   is preserved.
 *
 * Re-implemented in portable C++ (no union punning, no libm calls except the
 * correctly rounded sqrt). Arguments beyond 2^19*pi/2 are reduced with fmod
 * (exact) first, which is deterministic but not the mathematically exact
 * reduction (the engine never passes such angles). */
#include <PortMath.h>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace {

inline uint64_t Bits(double d) { uint64_t u; memcpy(&u, &d, 8); return u; }
inline uint32_t High(double d) { return (uint32_t) (Bits(d) >> 32); }
inline uint32_t Low(double d) { return (uint32_t) Bits(d); }

/* sin(x+y) for |x| <= pi/4, y tail of x */
double KernelSin(double x, double y, int iy)
	{
	const double
		S1 = -1.66666666666666324348e-01,
		S2 =  8.33333333332248946124e-03,
		S3 = -1.98412698298579493134e-04,
		S4 =  2.75573137070700676789e-06,
		S5 = -2.50507602534068634195e-08,
		S6 =  1.58969099521155010221e-10;
	double z = x*x, w = z*z;
	double r = S2 + z*(S3 + z*S4) + z*w*(S5 + z*S6);
	double v = z*x;
	if (iy == 0) return x + v*(S1 + z*r);
	return x - ((z*(0.5*y - v*r) - y) - v*S1);
	}

/* cos(x+y) for |x| <= pi/4 */
double KernelCos(double x, double y)
	{
	const double
		C1 =  4.16666666666666019037e-02,
		C2 = -1.38888888888741095749e-03,
		C3 =  2.48015872894767294178e-05,
		C4 = -2.75573143513906633035e-07,
		C5 =  2.08757232129817482790e-09,
		C6 = -1.13596475577881948265e-11;
	double z = x*x, w = z*z;
	double r = z*(C1 + z*(C2 + z*C3)) + w*w*(C4 + z*(C5 + z*C6));
	double hz = 0.5*z;
	w = 1.0 - hz;
	return w + (((1.0 - w) - hz) + (z*r - x*y));
	}

/* x = n*pi/2 + y[0] + y[1], |y[0]+y[1]| <= ~pi/4; returns n (mod 4 is enough) */
int RemPio2(double x, double *y)
	{
	const double
		toint   = 6755399441055744.0, /* 1.5 * 2^52 */
		invpio2 = 6.36619772367581382433e-01,
		pio2_1  = 1.57079632673412561417e+00,
		pio2_1t = 6.07710050650619224932e-11,
		pio2_2  = 6.07710050630396597660e-11,
		pio2_2t = 2.02226624879595063154e-21,
		pio2_3  = 2.02226624871116645580e-21,
		pio2_3t = 8.47842766036889956997e-32,
		pio4    = 7.85398163397448278999e-01,
		twopi   = 6.28318530717958623200e+00; /* double nearest 2*pi */
	/* very large arguments: deterministic pre-reduction (fmod is exact in IEEE) */
	if ((High(x) & 0x7fffffff) >= 0x41200000) /* |x| >= 2^19 */
		x = std::fmod(x, twopi);
	uint32_t ix = High(x) & 0x7fffffff;
	double fn = (x*invpio2 + toint) - toint;
	int n = (int) fn;
	double r = x - fn*pio2_1;
	double w = fn*pio2_1t;
	if (r - w < -pio4) { n--; fn -= 1.0; r = x - fn*pio2_1; w = fn*pio2_1t; }
	else if (r - w > pio4) { n++; fn += 1.0; r = x - fn*pio2_1; w = fn*pio2_1t; }
	y[0] = r - w;
	int ex = (int) (ix >> 20);
	int ey = (int) ((High(y[0]) >> 20) & 0x7ff);
	if (ex - ey > 16)
		{
		double t = r;
		w = fn*pio2_2;
		r = t - w;
		w = fn*pio2_2t - ((t - r) - w);
		y[0] = r - w;
		ey = (int) ((High(y[0]) >> 20) & 0x7ff);
		if (ex - ey > 49)
			{
			t = r;
			w = fn*pio2_3;
			r = t - w;
			w = fn*pio2_3t - ((t - r) - w);
			y[0] = r - w;
			}
		}
	y[1] = (r - y[0]) - w;
	return n;
	}

}

double PortSin(double x)
	{
	uint32_t ix = High(x) & 0x7fffffff;
	if (ix <= 0x3fe921fb) /* |x| ~<= pi/4 */
		{
		if (ix < 0x3e500000) return x; /* |x| < 2^-26 */
		return KernelSin(x, 0.0, 0);
		}
	if (ix >= 0x7ff00000) return x - x; /* NaN, inf */
	double y[2];
	switch (RemPio2(x, y) & 3)
		{
		case 0: return  KernelSin(y[0], y[1], 1);
		case 1: return  KernelCos(y[0], y[1]);
		case 2: return -KernelSin(y[0], y[1], 1);
		default: return -KernelCos(y[0], y[1]);
		}
	}

double PortCos(double x)
	{
	uint32_t ix = High(x) & 0x7fffffff;
	if (ix <= 0x3fe921fb)
		{
		if (ix < 0x3e46a09e) return 1.0; /* |x| < 2^-27*sqrt(2) */
		return KernelCos(x, 0.0);
		}
	if (ix >= 0x7ff00000) return x - x;
	double y[2];
	switch (RemPio2(x, y) & 3)
		{
		case 0: return  KernelCos(y[0], y[1]);
		case 1: return -KernelSin(y[0], y[1], 1);
		case 2: return -KernelCos(y[0], y[1]);
		default: return  KernelSin(y[0], y[1], 1);
		}
	}

double PortAtan(double x)
	{
	static const double atanhi[] = {
		4.63647609000806093515e-01, 7.85398163397448278999e-01,
		9.82793723247329054082e-01, 1.57079632679489655800e+00 };
	static const double atanlo[] = {
		2.26987774529616870924e-17, 3.06161699786838301793e-17,
		1.39033110312309984516e-17, 6.12323399573676603587e-17 };
	static const double aT[] = {
		 3.33333333333329318027e-01, -1.99999999998764832476e-01,
		 1.42857142725034663711e-01, -1.11111104054623557880e-01,
		 9.09088713343650656196e-02, -7.69187620504482999495e-02,
		 6.66107313738753120669e-02, -5.83357013379057348645e-02,
		 4.97687799461593236017e-02, -3.65315727442169155270e-02,
		 1.62858201153657823623e-02 };
	uint32_t hx = High(x), ix = hx & 0x7fffffff;
	bool fNeg = (hx >> 31) != 0;
	int id;
	if (ix >= 0x44100000) /* |x| >= 2^66 */
		{
		if (ix > 0x7ff00000 || (ix == 0x7ff00000 && Low(x) != 0)) return x + x; /* NaN */
		return fNeg ? -atanhi[3] - atanlo[3] : atanhi[3] + atanlo[3];
		}
	if (ix < 0x3fdc0000) /* |x| < 0.4375 */
		{
		if (ix < 0x3e400000) return x; /* |x| < 2^-27 */
		id = -1;
		}
	else
		{
		x = std::fabs(x);
		if (ix < 0x3ff30000) /* |x| < 1.1875 */
			{
			if (ix < 0x3fe60000) { id = 0; x = (2.0*x - 1.0)/(2.0 + x); } /* 7/16 <= |x| < 11/16 */
			else { id = 1; x = (x - 1.0)/(x + 1.0); } /* 11/16 <= |x| < 19/16 */
			}
		else
			{
			if (ix < 0x40038000) { id = 2; x = (x - 1.5)/(1.0 + 1.5*x); } /* |x| < 2.4375 */
			else { id = 3; x = -1.0/x; }
			}
		}
	double z = x*x, w = z*z;
	double s1 = z*(aT[0] + w*(aT[2] + w*(aT[4] + w*(aT[6] + w*(aT[8] + w*aT[10])))));
	double s2 = w*(aT[1] + w*(aT[3] + w*(aT[5] + w*(aT[7] + w*aT[9]))));
	if (id < 0) return x - x*(s1 + s2);
	z = atanhi[id] - ((x*(s1 + s2) - atanlo[id]) - x);
	return fNeg ? -z : z;
	}

double PortAtan2(double y, double x)
	{
	const double pi = 3.1415926535897931160e+00, pi_lo = 1.2246467991473531772e-16,
		pi_o_2 = 1.5707963267948965580e+00, pi_o_4 = 7.8539816339744827900e-01;
	if (x != x || y != y) return x + y;
	if (x == 1.0) return PortAtan(y);
	uint32_t hx = High(x), hy = High(y), ix = hx & 0x7fffffff, iy = hy & 0x7fffffff;
	int m = (int) (((hy >> 31) & 1) | ((hx >> 30) & 2));
	if (y == 0.0)
		{
		switch (m)
			{
			case 0: case 1: return y;
			case 2: return pi;
			default: return -pi;
			}
		}
	if (x == 0.0) return (m & 1) ? -pi_o_2 : pi_o_2;
	if (ix == 0x7ff00000)
		{
		if (iy == 0x7ff00000)
			{
			switch (m)
				{
				case 0: return pi_o_4;
				case 1: return -pi_o_4;
				case 2: return 3.0*pi_o_4;
				default: return -3.0*pi_o_4;
				}
			}
		switch (m)
			{
			case 0: return 0.0;
			case 1: return -0.0;
			case 2: return pi;
			default: return -pi;
			}
		}
	if (iy == 0x7ff00000) return (m & 1) ? -pi_o_2 : pi_o_2;
	double z;
	int k = (int) ((iy >> 20) - (ix >> 20));
	if (k > 60) { z = pi_o_2 + 0.5*pi_lo; m &= 1; } /* |y/x| > 2^60 */
	else if ((hx >> 31) && k < -60) z = 0.0; /* |y|/x < -2^-60 */
	else z = PortAtan(std::fabs(y/x));
	switch (m)
		{
		case 0: return z;
		case 1: return -z;
		case 2: return pi - (z - pi_lo);
		default: return (z - pi_lo) - pi;
		}
	}

double PortSqrt(double x)
	{
	return std::sqrt(x);
	}

double PortPow15(double x)
	{
	return x*std::sqrt(x);
	}
