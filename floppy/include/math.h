#pragma once
/* wasm2c mentions these; the program never calls them. */
#define isnan(x) __builtin_isnan(x)
double floor(double);
float floorf(float);
double ceil(double);
float ceilf(float);
double trunc(double);
float truncf(float);
double nearbyint(double);
float nearbyintf(float);
double sqrt(double);
float sqrtf(float);
double fabs(double);
float fabsf(float);
