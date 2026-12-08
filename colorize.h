#ifndef COLORIZE_H
#define COLORIZE_H

#include <stdint.h>

// cpp so we can call it in compute.cu
#ifdef __cplusplus
extern "C" {
#endif

int colorize_fractal(char** argv);

#ifdef __cplusplus
}
#endif

#endif