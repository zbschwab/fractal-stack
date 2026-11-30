#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>

#include "compute.h"

int compute_fractal(char** argv);

int main(int argc, char** argv) {
    if (compute_fractal(argv) != 0) {
        exit(1);
    }

    exit(0);
}