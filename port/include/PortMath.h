/* OpenPlanet Engine - deterministic math for the synchronized simulation.
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * Network games run in lockstep: every client must compute bit-identical
 * results. sin/cos/atan2/pow of the C library differ between platforms
 * (macOS libm, glibc, mingw/msvcrt) in the last bit, and the engine truncates
 * such results to int (Sin(30,100) = 49 or 50). These functions use only
 * IEEE-754 double +, -, *, / and sqrt (exactly rounded everywhere; the build
 * forbids FMA contraction and x87 excess precision), so they give the same
 * bits on every platform. Accuracy is within 1 ulp of the exact result
 * (fdlibm algorithms, see port/src/PortMath.cpp and LICENSES/THIRD_PARTY.md).
 * Pure C++ header without system includes. */
#pragma once

double PortSin(double x);
double PortCos(double x);
double PortAtan(double x);
double PortAtan2(double y, double x);
double PortSqrt(double x); /* IEEE sqrt (correctly rounded) */
double PortPow15(double x); /* x^1.5 as x*sqrt(x) (C4RankSystem) */
