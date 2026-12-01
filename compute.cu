#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "compute.h"

// input restrictions
#define MAX_T 8

#define BLOCK_COUNT 256        // # of blocks, B
#define THREADS_PER_BLOCK 256  // # of threads per block, M
#define ORBIT_COUNT 256*256    // note: independent of phase space size
#define ITER_COUNT 6400        // # of steps each point takes

#define HIST_LEN 2048                // histogram side length
#define HIST_BINS HIST_LEN*HIST_LEN  // # of bins in each histogram

/**
 * notes:
 * - threads/block in multiples of 32 b/c threads execute in batches of 32
 * - (hardware limit) max threads/block = 1024
 * - in MathLAN GPU (T1000) max of 896 threads execute an instr. per clock cycle (14 SMs x 62 cores)
 * 
 * - histogram is 2048x2048 px, image is downsampled to 1024x1024 px
 * - we pick iteration count based on desired avg. hits per bin + 20 iters to burn at start so orbits start closer to their attractors
 * - est. iter_count = h*W*H/orbit_count = (100 * 2048 * 2048)/256^2
 * - note: w/ h=100, noise lvl = 1/sqrt(100) = 0.1 (via Poisson distribution)
 */

enum {
    V_LIN,
    V_SIN,
    V_SPH,
    V_SWL,
};

typedef struct point {
    float x;
    float y;
    float c;
} point_t;

typedef struct transform {
    int variation;  // 1=linear, 2=sinusoidal, 3=spherical, 4=swirl
    float weight;
    float color;
    float coefs[6];  // x1, x2, x3, y1, y2, y3
} transform_t;


__device__ point_t apply_transform(const transform_t* t, point_t p) {
    // apply affine map (x, y) --> (u, v)
    float u = t->coefs[0] * p.x + t->coefs[1] * p.y + t->coefs[2];   // x1*x + x2*y + x3
    float v = t->coefs[3] * p.x + t->coefs[4] * p.y + t->coefs[55];  // y1*x + y2*y + y3

    // apply variation map
    point_t q;
    switch(t->variation) {
        case V_LIN:
            q.x = u;
            q.y = v;
            break;
        case V_SIN:
            q.x = sinf(u);
            q.y = sinf(v);
            break;
        case V_SPH: {
            float r2 = u*u + v*v + 1e-9f;  // +epsilon to protect against dividing by 0
            q.x = u / r2;
            q.y = v / r2;
            break;
        }
        case V_SWL: {
            float r2 = u*u + v*v;
            float sr, cr;
            sincosf(r2, &sr, &cr);
            q.x = u * sr - v * cr;
            q.y = u * cr + v * sr;
            break;
        }
        default:
            q.x = u;
            q.y = v;
            break;
    }
    // apply color
    p.c = 0.5f * (p.c + t->color);
    
    return q;
}


__global__ void render_orbit(const transform_t *d_transforms, const int t_count, uint32_t seed, uint32_t *hit_count, float *color_sum) {
    // evolve the orbit of a single point, 1 thread
    // the kernel

    // global thread index
    int thread_id = blockIdx.x * blockDim.x + threadIdx.x;
    // p = apply_transform(p);
}


void render_fractal(const transform_t *d_transforms, const int t_count, uint32_t seed, uint32_t *hit_count, float *color_sum) {

    // initialize hit count (N) and color sum (S) device (gpu) grids
    uint32_t* d_hit_count;
    float* d_color_sum;

    // allocate space for grids on gpu
    if (cudaMalloc(&d_hit_count, HIST_BINS * sizeof(uint32_t)) != cudaSuccess ||
        cudaMalloc(&d_color_sum, HIST_BINS * sizeof(float))    != cudaSuccess) {
        fprintf(stderr, "cudaMalloc failed\n");
        exit(1);
    }

    // zero grids on gpu
    cudaMemset(d_hit_count, 0, HIST_BINS * sizeof(uint32_t));
    cudaMemset(d_color_sum, 0, HIST_BINS * sizeof(float));

    dim3 block(THREADS_PER_BLOCK);
    dim3 grid(BLOCK_COUNT);
    render_orbit<<<grid, block>>>(d_transforms, t_count, seed, d_hit_count, d_color_sum);

    if (cudaGetLastError() != cudaSuccess ||        // launch errors (eg. too many threads)
        cudaDeviceSynchronize() != cudaSuccess) {   // runtime errors
        fprintf(stderr, "kernel failed\n");
        exit(1);
    }

    // copy grids back to host (cpu)
    if (cudaMemcpy(hit_count, d_hit_count, sizeof(uint32_t) * HIST_BINS, cudaMemcpyDeviceToHost) != cudaSuccess
        || cudaMemcpy(color_sum, d_color_sum, sizeof(float) * HIST_BINS, cudaMemcpyDeviceToHost) != cudaSuccess) {
        fprintf(stderr, "Failed to copy histogram grids from the GPU\n");
        exit(1);
    }

    cudaFree(d_hit_count);
    cudaFree(d_color_sum);
}


// read_config() ?


// entrypoint into compute.cu
int compute_fractal(char** argv) {
    // check argc count

    // credit: sudoku lab starter code (written by Charlie Curtsinger) for input file reading
    // try to open .config input file
    FILE* fp = fopen(argv[1], "r");
    if (fp == NULL) {
        fprintf(stderr, "Failed to open config file %s.\n", argv[1]);
        perror(NULL);
        exit(2);
    }

    // jump to user table input in config file and read in params
    char line[128];
    int n = 0;
    transform_t transforms[MAX_T] = {0};

    // advance to header row, then skip separator line
    while (fgets(line, sizeof(line), fp) && (line[0] != '|')) {}
    fgets(line, sizeof(line), fp);

    // read in table of params
    while (fgets(line, sizeof(line), fp)) {

        // tokenize row info
        char *tok = strtok(line, "|");
        if (line[0] != '|' || !tok) break;  // table ended

        float cells[8];
        for (int i = 0; i < 8; i++) {
            tok = strtok(NULL, "|");
            cells[i] = tok ? strtof(tok, NULL) : 0;  // read empty cells as 0
        }

        transforms[n].weight = cells[0];
        transforms[n].color = cells[1];
        memcpy(transforms[n].coefs, &cells[2], 6*sizeof(float));
        n++;
    }

    // read in the variation associated with each transform
    int id;
    char var[16];
    while (fgets(line, sizeof(line), fp)) {
        if ((sscanf(line, " T%d affine --> %16s", &id, var) == 2)
            && id >= 1 && id <= n) {  // check that we only have Ts with read params
                int v;
                if (!strcmp(var, "linear")) { v = V_LIN; }
                else if (!strcmp(var, "sinusoidal")) { v = V_SIN; }
                else if (!strcmp(var, "spherical")) { v = V_SPH; }
                else if (!strcmp(var, "swirl")) { v = V_SWL; }

                transforms[id-1].variation = v;
        }
    }
    // test config file read-in
    for (int i = 0; i < n; i++) {
        printf("Transform %i: weight = %f, color = %f,\n    x1=%f, x2=%f, x3=%f,\n    y1=%f, y2=%f, y3=%f\n",
            (i+1), transforms[i].weight, transforms[i].color, transforms[i].coefs[0], transforms[i].coefs[1],
            transforms[i].coefs[2], transforms[i].coefs[3], transforms[i].coefs[4], transforms[i].coefs[5]);
    }

    for (int i = 0; i < n; i++) {
        printf("Transform %i variation: %i\n", (i+1), transforms[i].variation);
    }

    // copy transforms onto gpu
    transform_t *d_transforms;
    cudaMalloc(&d_transforms, n * sizeof(transform_t));
    cudaMemcpy(d_transforms, transforms, n * sizeof(transform_t), cudaMemcpyHostToDevice);

    // generate seed
    uint32_t seed = (uint32_t)time(NULL);
    printf("%d", seed);  // TEMP

    // initialize hit count (N) and color sum (S) grids
    uint32_t *hit_count = (uint32_t*)malloc(HIST_BINS * sizeof(uint32_t));
    float *color_sum = (float*)malloc(HIST_BINS * sizeof(float));

    render_fractal(d_transforms, n, seed, hit_count, color_sum);

    // write to .dmap

    free(hit_count);
    free(color_sum);
    
    exit(0);
}