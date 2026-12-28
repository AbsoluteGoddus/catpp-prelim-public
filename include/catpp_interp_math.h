/* Math and stdio declarations used by the interpreter extern router.
 * Keeping the names in a local header lets the AetherC generator see them as
 * declared C symbols while the router implements them in calls.xpp. */
#ifndef CATPP_INTERP_MATH_H
#define CATPP_INTERP_MATH_H

#include <math.h>
#include <stdio.h>

double sin(double x);
double cos(double x);
double tan(double x);
double asin(double x);
double acos(double x);
double atan(double x);
double atan2(double y, double x);
double sinh(double x);
double cosh(double x);
double tanh(double x);
double sqrt(double x);
double pow(double x, double y);
double floor(double x);
double ceil(double x);
double round(double x);
double trunc(double x);
double fabs(double x);
double fmod(double x, double y);
double exp(double x);
double exp2(double x);
double log(double x);
double log10(double x);
double log2(double x);
double hypot(double x, double y);
double fmin(double x, double y);
double fmax(double x, double y);
double copysign(double x, double y);
double cbrt(double x);
int getchar(void);
int putchar(int c);
int fflush(FILE* stream);

#endif
