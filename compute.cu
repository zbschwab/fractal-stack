#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "compute.h"
#include "util.h"

// input restrictions
#define MAX_T 8  // max # of transforms that can be randomly selected from

#define BLOCK_COUNT 256        // # of blocks, B
#define THREADS_PER_BLOCK 256  // # of threads per block, M
#define ORBIT_COUNT (BLOCK_COUNT * THREADS_PER_BLOCK)   // note: independent of phase space size
#define ITER_MAX 6400          // # of steps each point takes
#define PROBE_ITER_MAX (ITER_MAX / 100)  // # of iters the initial probing render takes
#define WARMUP_ITERS 20        // discard first n steps to give points time to settle near attractors

#define HIST_LEN 2048                // histogram side length
#define HIST_BINS (HIST_LEN * HIST_LEN)  // # of bins in each histogram
#define PROBE_POINTS (THREADS_PER_BLOCK * PROBE_ITER_MAX)

// viewing window dimensions (which part of the phase plane is covered by the histogram)
#define X_MIN (-2.0f)
#define X_MAX (2.0f)
#define Y_MIN (-2.0f)
#define Y_MAX (2.0f)

#define X_SCALE (HIST_LEN / (X_MAX - X_MIN))
#define Y_SCALE (HIST_LEN / (Y_MAX - Y_MIN))

/**
 * notes:
 * - threads/block in multiples of 32 b/c threads execute in batches of 32
 * - (hardware limit) max threads/block = 1024
 * - in MathLAN GPU (T1000) max of 896 threads execute an instr. per clock cycle (14 SMs x 62 cores)
 * 
 * - histogram is 2048x2048 px, (image is downsampled to 1024x1024 px) <-- not yet, maybe later
 * - we pick iteration count based on desired avg. hits per bin + 20 iters to burn at start so orbits start closer to their attractors
 * - est. iter_max = h*W*H/orbit_count = (100 * 2048 * 2048)/256^2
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

transform_t transforms[MAX_T] = {0};
int t_count = 0;

__device__ point_t apply_transform(const transform_t* t, point_t p) {
    // apply affine map (x, y) --> (u, v)
    float u = t->coefs[0] * p.x + t->coefs[1] * p.y + t->coefs[2];   // x1*x + x2*y + x3
    float v = t->coefs[3] * p.x + t->coefs[4] * p.y + t->coefs[5];  // y1*x + y2*y + y3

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
    q.c = 0.5f * (p.c + t->color);
    
    return q;
}

// find window for fractal render by rendering some points for 10% of full-run iters and using point density to identify and center attractors
// we store points on continuous plane and use them to set image window bounds instead of converting them to histogram bins (like render_orbit does)
// credit: flam3_estimate_bounding_box() in flam3.c from flam3 project (the og fractal flame rendering program) @ https://github.com/scottdraves/flam3/blob/master/flam3.c
__global__ void render_probe(const transform_t *d_transforms, const int t_count, uint32_t seed, float *xs, float *ys) {
    // get weights for each transform
    float weights[MAX_T];
    float total_weight = 0;
    for (int i = 0; i < t_count; i++) {
        weights[i] = d_transforms[i].weight;
        total_weight += weights[i];
    }
    
    // marsaglia's xorshift algorithm to randomly select a transformation
    uint32_t xorshift_state = (seed + blockIdx.x) * (uint32_t)1024 + threadIdx.x;
    if (xorshift_state == 0) xorshift_state = 1;

    // initialize point at center of grid
    point_t p = {0.0f, 0.0f, 0.5f};
    
    // evolve orbit for set # of steps
    for (int i = 0; i < PROBE_ITER_MAX+WARMUP_ITERS; i++) {
        // generate new PRNG w/ xorshift
        xorshift_state ^= xorshift_state << 13;
        xorshift_state ^= xorshift_state >> 17;
        xorshift_state ^= xorshift_state << 5;

        // randomly select a (weighted) transformation
        // uint32_t has 32 bits of precision, float only holds 24, so preserve value by 
        // dropping least-signficant 8 bits and normalizing to [0,1)
        float rand = (xorshift_state >> 8) * (1.0f / 16777216.0f);
        rand = rand * total_weight;  // norm to weight sum

        // randomly select a transformation
        float remaining = total_weight;
        int j;
        for (j = 0; j < t_count-1; j++) {
            remaining -= weights[j];
            if (rand >= remaining) { break; }  // select transform
        }

        // evolve coordinates on phase plane
        p = apply_transform(&d_transforms[j], p);

        // discard first few steps of orbit
        if (i < WARMUP_ITERS) continue;

        // store point on continuous plane
        int k = threadIdx.x * PROBE_ITER_MAX + (i - WARMUP_ITERS);
        xs[k] = p.x;
        ys[k] = p.y;
    }
}

// credit: https://www.geeksforgeeks.org/c/comparator-function-of-qsort-in-c/
int cmp_float(const void* a, const void* b) {
    float x = *(const float*)a;
    float y = *(const float*)b;
    return (x > y) - (x < y);
}

void set_window(float *xs, float *ys, float *x_min, float *y_min, float *scale) {
    // sort coordinate arrays and get 0.5%-95.5% range of fractal (to ignore outliers)
    qsort(xs, PROBE_POINTS, sizeof(float), cmp_float);
    qsort(ys, PROBE_POINTS, sizeof(float), cmp_float);

    // outlier threshold: 0.5%
    float frac_x_min = xs[PROBE_POINTS/200];  // index 0.5% of the way into arr
    float frac_x_max = xs[PROBE_POINTS - 1 - PROBE_POINTS/200];  // index 95.5% of the way into arr
    float frac_y_min = ys[PROBE_POINTS/200];  
    float frac_y_max = ys[PROBE_POINTS - 1 - PROBE_POINTS/200];

    // calculate window (square, centered, 5% padding). no padding = 1.0 multiplier.
    float range = 1.05 * fmax(frac_x_max - frac_x_min, frac_y_max - frac_y_min);  // add some padding to capture fractal whisps
    if (range <= 0) { range = 1.0f; }  // attractor collapsed to point
    *x_min = 0.5f * (frac_x_min + frac_x_max - range);
    *y_min = 0.5f * (frac_y_min + frac_y_max - range);
    *scale = HIST_LEN / range;
    
}

// credit for xorshift PRNG algorithm: https://www.alanzucconi.com/2026/08/15/xorshift-generators/#3-marsaglias-xorshift
// credit for idea to use marsaglia's xorshift in this content (but incorrect implementation): https://github.com/tripplyons/cuda-fractal-renderer/blob/main/src/cuda_fractal_renderer/kernel.cu
__global__ void render_orbit(const transform_t *d_transforms, const int t_count, uint32_t seed, uint32_t *hit_count, uint32_t *color_sum, float x_min, float y_min, float scale) {
    // evolve the orbit of a single point, 1 thread

    // get weights for each transform
    float weights[MAX_T];
    float total_weight = 0;
    for (int i = 0; i < t_count; i++) {
        weights[i] = d_transforms[i].weight;
        total_weight += weights[i];
    }
    
    // marsaglia's xorshift algorithm to randomly select a transformation
    uint32_t xorshift_state = (seed + blockIdx.x) * (uint32_t)1024 + threadIdx.x;
    if (xorshift_state == 0) xorshift_state = 1;

    // initialize point at center of grid
    point_t p = {0.0f, 0.0f, 0.5f};
    
    // evolve orbit for set # of steps
    for (int i = 0; i < ITER_MAX+WARMUP_ITERS; i++) {
        // generate new PRNG w/ xorshift
        xorshift_state ^= xorshift_state << 13;
        xorshift_state ^= xorshift_state >> 17;
        xorshift_state ^= xorshift_state << 5;

        // randomly select a (weighted) transformation
        // uint32_t has 32 bits of precision, float only holds 24, so preserve value by 
        // dropping least-signficant 8 bits and normalizing to [0,1)
        float rand = (xorshift_state >> 8) * (1.0f / 16777216.0f);
        rand = rand * total_weight;  // norm to weight sum

        // randomly select a transformation
        float remaining = total_weight;
        int j;
        for (j = 0; j < t_count-1; j++) {
            remaining -= weights[j];
            if (rand >= remaining) { break; }  // select transform
        }

        // evolve coordinates on phase plane
        p = apply_transform(&d_transforms[j], p);

        // discard first few steps of orbit
        if (i < WARMUP_ITERS) continue;

        // convert point on continuous plane to discrete histogram bin
        int col = (int)floorf((p.x - x_min) * scale);
        int row = (int)floorf((p.y - y_min) * scale);

        // atomically update histogram grids if point is in bounds
        if ((col >= 0 && col < HIST_LEN) && (row >= 0 && row < HIST_LEN)) {
            atomicAdd(&hit_count[row * HIST_LEN + col], 1);
            atomicAdd(&color_sum[row * HIST_LEN + col], (uint32_t)(p.c * DMAP_COLOR_SCALE + 0.5f));
        }
    }
}


void render_fractal(const transform_t *d_transforms, uint32_t seed, uint32_t *hit_count, uint32_t *color_sum) {

    // initialize hit count (N) and color sum (S) device (gpu) grids
    uint32_t* d_hit_count;
    uint32_t* d_color_sum;

    // initialize pilot render plane
    float* xs = (float*)malloc(PROBE_POINTS * sizeof(float));
    float* ys = (float*)malloc(PROBE_POINTS * sizeof(float));
    float* d_xs;
    float* d_ys;

    // allocate space for grids on gpu, space for a block of pilot orbits
    if (cudaMalloc(&d_hit_count, HIST_BINS * sizeof(uint32_t)) != cudaSuccess ||
        cudaMalloc(&d_color_sum, HIST_BINS * sizeof(uint32_t)) != cudaSuccess ||
        cudaMalloc(&d_xs, PROBE_POINTS * sizeof(float)) != cudaSuccess ||
        cudaMalloc(&d_ys, PROBE_POINTS * sizeof(float)) != cudaSuccess) {
        fprintf(stderr, "cudaMalloc failed\n");
        exit(1);
    }

    // zero grids on gpu
    cudaMemset(d_hit_count, 0, HIST_BINS * sizeof(uint32_t));
    cudaMemset(d_color_sum, 0, HIST_BINS * sizeof(uint32_t));
    cudaMemset(d_xs, 0, PROBE_POINTS * sizeof(float));
    cudaMemset(d_ys, 0, PROBE_POINTS * sizeof(float));

    // launch probe fractal render kernel to search for state space attractors
    dim3 block(THREADS_PER_BLOCK);
    render_probe<<<1, block>>>(d_transforms, t_count, seed, d_xs, d_ys);

    cudaError_t err = cudaGetLastError();
    if (err == cudaSuccess) err = cudaDeviceSynchronize();
    if (err != cudaSuccess) {
        fprintf(stderr, "kernel failed: %s\n", cudaGetErrorString(err));
        exit(1);
    }

    // copy probe point coordinates back to host (cpu) and set window
    if (cudaMemcpy(xs, d_xs, PROBE_POINTS * sizeof(float), cudaMemcpyDeviceToHost) != cudaSuccess
        || cudaMemcpy(ys, d_ys, PROBE_POINTS * sizeof(float), cudaMemcpyDeviceToHost) != cudaSuccess) {
        fprintf(stderr, "Failed to copy probe point coordinates from the GPU\n");
        exit(1);
    }

    float x_min, y_min, scale;
    set_window(xs, ys, &x_min, &y_min, &scale);

    // launch full-fractal render kernel
    dim3 grid(BLOCK_COUNT);
    render_orbit<<<grid, block>>>(d_transforms, t_count, seed, d_hit_count, d_color_sum, x_min, y_min, scale);

    err = cudaGetLastError();
    if (err == cudaSuccess) err = cudaDeviceSynchronize();
    if (err != cudaSuccess) {
        fprintf(stderr, "kernel failed: %s\n", cudaGetErrorString(err));
        exit(1);
    }

    // copy grids back to host (cpu)
    if (cudaMemcpy(hit_count, d_hit_count, sizeof(uint32_t) * HIST_BINS, cudaMemcpyDeviceToHost) != cudaSuccess
        || cudaMemcpy(color_sum, d_color_sum, sizeof(uint32_t) * HIST_BINS, cudaMemcpyDeviceToHost) != cudaSuccess) {
        fprintf(stderr, "Failed to copy histogram grids from the GPU\n");
        exit(1);
    }

    cudaFree(d_hit_count);
    cudaFree(d_color_sum);
    cudaFree(d_xs);
    cudaFree(d_ys);
}


// updates global transforms arr + # of transforms (global int)
int read_render_config(const char* filename) {
    // credit: sudoku lab starter code (written by Charlie Curtsinger) for input file reading
    // try to open render config input file
    FILE* fp = fopen(filename, "r");
    if (fp == NULL) {
        fprintf(stderr, "Failed to open render config file %s.\n", filename);
        perror(NULL);
        return 1;
    }

    // jump to user table input in config file and read in params
    char line[128];
    int n = 0;

    // advance to header row, then skip separator line
    while (fgets(line, sizeof(line), fp) && (line[0] != '|')) {}
    fgets(line, sizeof(line), fp);

    // read in table of params
    while (fgets(line, sizeof(line), fp)) {
        // tokenize row info
        char *tok = strtok(line, "|");
        if (line[0] != '|' || !tok) break;  // table ended

        if (n >= MAX_T) { 
            fprintf(stderr, "too many transforms\n"); 
            fclose(fp); 
            return 1; 
        }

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

    // update global number of transforms
    t_count = n;

    // read in the variation associated with each transform
    int id;
    char var[16];
    while (fgets(line, sizeof(line), fp)) {
        if ((sscanf(line, " T%d affine --> %15s", &id, var) == 2)
            && id >= 1 && id <= n) {  // check that we only have Ts with read params
                int v = V_LIN;
                if (!strcmp(var, "linear")) { v = V_LIN; }
                else if (!strcmp(var, "sinusoidal")) { v = V_SIN; }
                else if (!strcmp(var, "spherical")) { v = V_SPH; }
                else if (!strcmp(var, "swirl")) { v = V_SWL; }

                transforms[id-1].variation = v;
        }
    }

    fclose(fp);
    return 0;
}


int compute_fractal(const char* render_cfg, char* dmap_out) {

    if (read_render_config(render_cfg) != 0) {
        fprintf(stderr, "Failed to parse render config file %s in compute.cu.\n", render_cfg);
        perror(NULL);
        return 1;
    }

    // copy transforms onto gpu
    transform_t *d_transforms;
    cudaMalloc(&d_transforms, t_count * sizeof(transform_t));
    cudaMemcpy(d_transforms, transforms, t_count * sizeof(transform_t), cudaMemcpyHostToDevice);

    // generate seed
    static uint32_t layer = 0;
    uint32_t seed = (uint32_t)time(NULL) + BLOCK_COUNT * layer++;
    // printf("%d", seed);  // TEMP

    // initialize hit count (N) and color sum (S) grids
    uint32_t *hit_count = (uint32_t*)malloc(HIST_BINS * sizeof(uint32_t));
    uint32_t *color_sum = (uint32_t*)malloc(HIST_BINS * sizeof(uint32_t));

    render_fractal(d_transforms, seed, hit_count, color_sum);

    // write to .dmap
    write_dmap(dmap_out, HIST_LEN, HIST_LEN, hit_count, color_sum);

    free(hit_count);
    free(color_sum);
    
    return 0;
}