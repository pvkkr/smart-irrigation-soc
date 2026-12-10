/*
 * ==============================================================================
 * Synchronized Smart Irrigation & Fertigation Benchmark (gem5 / RISC-V RV64)
 * ==============================================================================
 * Hardened revision addressing simulation review findings:
 *  1. Implements the complete FAO-56 formulation (Eqs. 1-8): ET0, Kc*ET0, TAW,
 *     RAW, daily root-zone depletion Dr, irrigation depth I_i, and emitter-based
 *     valve runtime t_irr, using dual-depth moisture sensors (15 cm & 45 cm).
 *  2. Eliminates the POSIX thread data race in v1 (`irrigation_benchmark.c`) by
 *     inserting explicit per-cycle barriers so Core 1 reads updated `et0_water_loss`
 *     only after Core 0 completes all 64 plots for that cycle, then blocks until
 *     Core 1 finishes water-balance & NPK updates before starting the next pass.
 *
 * Cross-Compilation (RISC-V 64-bit Static for gem5 SE):
 *   riscv64-linux-gnu-gcc -static -pthread -O2 -Wall -Wextra \
 *       workloads/irrigation_benchmark_sync.c -o irrigation_benchmark_sync -lm
 * ==============================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <pthread.h>

#define NUM_PLOTS 64
#define NUM_CYCLES 10

/* Portable generation barrier compatible with glibc Linux/gem5 SE & MinGW */
typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t  cond;
    int             count;
    int             trip_count;
    unsigned int    generation;
} sync_barrier_t;

static void sync_barrier_init(sync_barrier_t* b, int trip_count) {
    pthread_mutex_init(&b->mutex, NULL);
    pthread_cond_init(&b->cond, NULL);
    b->count = 0;
    b->trip_count = trip_count;
    b->generation = 0;
}

static void sync_barrier_wait(sync_barrier_t* b) {
    pthread_mutex_lock(&b->mutex);
    unsigned int gen = b->generation;
    if (++b->count >= b->trip_count) {
        b->count = 0;
        b->generation++;
        pthread_cond_broadcast(&b->cond);
    } else {
        while (gen == b->generation) {
            pthread_cond_wait(&b->cond, &b->mutex);
        }
    }
    pthread_mutex_unlock(&b->mutex);
}

static void sync_barrier_destroy(sync_barrier_t* b) {
    pthread_mutex_destroy(&b->mutex);
    pthread_cond_destroy(&b->cond);
}

typedef struct {
    int   plot_id;
    float moisture_15cm;    /* Shallow root-zone capacitive sensor (%) */
    float moisture_45cm;    /* Deep root-zone capacitive sensor (%) */
    float temperature;      /* Ambient temperature (C) */
    float humidity;         /* Relative humidity (%) */
    float solar_radiation;  /* Net solar irradiance Rn (MJ/m^2/day) */
    float nitrogen;         /* Soil N level (mg/kg) */
    float phosphorus;       /* Soil P level (mg/kg) */
    float potassium;        /* Soil K level (mg/kg) */

    /* Agronomic site parameters for Eqs. (4)-(8) */
    float kc;               /* Crop coefficient Kc,i */
    float root_depth_Zr;    /* Effective root depth Zr (m) */
    float theta_fc;         /* Volumetric field capacity (m^3/m^3) */
    float theta_wp;         /* Volumetric wilting point (m^3/m^3) */
    float depletion_p;      /* Allowable depletion fraction p */
    float prev_deficit_mm;  /* Prior daily depletion Dr,i-1 (mm) */
    float eff_rain_mm;      /* Effective rainfall Peff,i (mm) */
    float plot_area_m2;     /* Irrigated management-zone area Ai (m^2) */
    float q_emitter_lph;    /* Drip emitter flow rate (L/h) */
    int   n_emitters;       /* Active emitters in plot N_emitters */

    /* Computed outputs */
    float et0_water_loss;   /* Reference ET0 (mm/day) [Eqs. 1-3] */
    float etc_mm_day;       /* Crop ETc,i = Kc,i * ET0 (mm/day) [Eq. 4] */
    float taw_mm;           /* Total Available Water (mm) [Eq. 5] */
    float raw_mm;           /* Readily Available Water (mm) [Eq. 6] */
    float deficit_mm;       /* Updated root-zone deficit Dr,i (mm) [Eq. 7] */
    float water_needed_L;   /* Dispatch volume I_i * A_i (Liters) */
    int   valve_runtime_s;  /* Latching valve duration t_irr,i (s) [Eq. 8] */
    float dose_N_ml;        /* Urea injection (mL) */
    float dose_P_ml;        /* Phosphoric acid injection (mL) */
    float dose_K_ml;        /* Potassium chloride injection (mL) */
} FarmPlot;

static FarmPlot farm[NUM_PLOTS];
static sync_barrier_t barrier_et0_ready;
static sync_barrier_t barrier_cycle_done;

typedef struct {
    int cycles;
} worker_arg_t;

static void compute_et0_step(void) {
    const float gamma = 0.067f;
    const float u2 = 2.0f;
    const float G = 0.2f; /* Shallow exposed drip-bed soil heat flux */

    for (int i = 0; i < NUM_PLOTS; i++) {
        float T = farm[i].temperature;
        float Rn = farm[i].solar_radiation;
        float RH = farm[i].humidity;

        float es = 0.6108f * expf((17.27f * T) / (T + 237.3f));
        float ea = es * (RH / 100.0f);
        float delta = (4098.0f * es) / ((T + 237.3f) * (T + 237.3f));

        float num = 0.408f * delta * (Rn - G) + gamma * (900.0f / (T + 273.0f)) * u2 * (es - ea);
        float den = delta + gamma * (1.0f + 0.34f * u2);
        farm[i].et0_water_loss = num / den;
    }
}

static void compute_water_and_npk_step(void) {
    const float TARGET_N = 45.0f;
    const float TARGET_P = 25.0f;
    const float TARGET_K = 75.0f;

    for (int i = 0; i < NUM_PLOTS; i++) {
        float etc = farm[i].kc * farm[i].et0_water_loss;                          /* Eq. (4) */
        float taw = 1000.0f * (farm[i].theta_fc - farm[i].theta_wp) * farm[i].root_depth_Zr; /* Eq. (5) */
        float raw = farm[i].depletion_p * taw;                                    /* Eq. (6) */
        float dr = farm[i].prev_deficit_mm + etc - farm[i].eff_rain_mm;           /* Eq. (7) */
        if (dr < 0.0f) dr = 0.0f;

        farm[i].etc_mm_day = etc;
        farm[i].taw_mm = taw;
        farm[i].raw_mm = raw;
        farm[i].deficit_mm = dr;

        if (dr > raw) {
            float depth_mm = dr;
            float vol_l = depth_mm * farm[i].plot_area_m2; /* 1 mm * 1 m^2 = 1 L */
            float runtime_f = 3600.0f * (depth_mm * farm[i].plot_area_m2) /
                              (farm[i].q_emitter_lph * (float)farm[i].n_emitters); /* Eq. (8) */
            farm[i].water_needed_L = vol_l;
            farm[i].valve_runtime_s = (int)(runtime_f + 0.5f);
            farm[i].prev_deficit_mm = 0.0f;
        } else {
            farm[i].water_needed_L = 0.0f;
            farm[i].valve_runtime_s = 0;
            farm[i].prev_deficit_mm = dr;
        }

        float def_N = TARGET_N - farm[i].nitrogen;
        float def_P = TARGET_P - farm[i].phosphorus;
        float def_K = TARGET_K - farm[i].potassium;

        farm[i].dose_N_ml = (def_N > 0.0f) ? def_N * 2.2f : 0.0f;
        farm[i].dose_P_ml = (def_P > 0.0f) ? def_P * 1.8f : 0.0f;
        farm[i].dose_K_ml = (def_K > 0.0f) ? def_K * 2.6f : 0.0f;
    }
}

static void* core0_worker(void* arg) {
    int cycles = ((worker_arg_t*)arg)->cycles;
    for (int c = 0; c < cycles; c++) {
        compute_et0_step();
        sync_barrier_wait(&barrier_et0_ready);
        sync_barrier_wait(&barrier_cycle_done);
    }
    return NULL;
}

static void* core1_worker(void* arg) {
    int cycles = ((worker_arg_t*)arg)->cycles;
    for (int c = 0; c < cycles; c++) {
        sync_barrier_wait(&barrier_et0_ready);
        compute_water_and_npk_step();
        sync_barrier_wait(&barrier_cycle_done);
    }
    return NULL;
}

int main(int argc, char** argv) {
    int cycles = NUM_CYCLES;
    int threads = 2;

    if (argc > 1) {
        cycles = atoi(argv[1]);
        if (cycles <= 0) cycles = 1;
    }
    if (argc > 2) {
        threads = atoi(argv[2]);
        if (threads != 1 && threads != 2) threads = 2;
    }

    for (int i = 0; i < NUM_PLOTS; i++) {
        float theta_fc = 0.28f;
        float theta_wp = 0.13f;
        float m15 = 13.5f + (float)(i % 12);
        float m45 = m15 + 2.0f;
        float vwc_avg = 0.01f * (0.6f * m15 + 0.4f * m45);

        farm[i].plot_id = i;
        farm[i].moisture_15cm = m15;
        farm[i].moisture_45cm = m45;
        farm[i].temperature = 31.0f + (float)(i % 6);
        farm[i].humidity = 42.0f - (float)(i % 10);
        farm[i].solar_radiation = 18.5f + (float)(i % 5);
        farm[i].nitrogen = 18.0f + (float)(i % 15);
        farm[i].phosphorus = 8.0f + (float)(i % 8);
        farm[i].potassium = 24.0f + (float)(i % 12);

        farm[i].kc = 1.05f;
        farm[i].root_depth_Zr = 0.50f;
        farm[i].theta_fc = theta_fc;
        farm[i].theta_wp = theta_wp;
        farm[i].depletion_p = 0.50f;
        farm[i].prev_deficit_mm = 1000.0f * (theta_fc - vwc_avg) * farm[i].root_depth_Zr;
        if (farm[i].prev_deficit_mm < 0.0f) farm[i].prev_deficit_mm = 0.0f;
        farm[i].eff_rain_mm = (i % 5 == 0) ? 1.5f : 0.0f;
        farm[i].plot_area_m2 = 80.0f;
        farm[i].q_emitter_lph = 4.0f;
        farm[i].n_emitters = 120;

        farm[i].et0_water_loss = 0.0f;
        farm[i].etc_mm_day = 0.0f;
        farm[i].taw_mm = 0.0f;
        farm[i].raw_mm = 0.0f;
        farm[i].deficit_mm = 0.0f;
        farm[i].water_needed_L = 0.0f;
        farm[i].valve_runtime_s = 0;
        farm[i].dose_N_ml = 0.0f;
        farm[i].dose_P_ml = 0.0f;
        farm[i].dose_K_ml = 0.0f;
    }

    printf("[SoC WORKLOAD SYNC] 64 Plots | cycles=%d | mode=%d-thread\n", cycles, threads);

    if (threads == 1) {
        for (int c = 0; c < cycles; c++) {
            compute_et0_step();
            compute_water_and_npk_step();
        }
    } else {
        worker_arg_t arg = { cycles };
        sync_barrier_init(&barrier_et0_ready, 2);
        sync_barrier_init(&barrier_cycle_done, 2);

        pthread_t t0, t1;
        pthread_create(&t0, NULL, core0_worker, &arg);
        pthread_create(&t1, NULL, core1_worker, &arg);
        pthread_join(t0, NULL);
        pthread_join(t1, NULL);

        sync_barrier_destroy(&barrier_et0_ready);
        sync_barrier_destroy(&barrier_cycle_done);
    }

    printf("Plot #0: M15=%.1f%% M45=%.1f%% | ET0=%.2f mm/day | ETc=%.2f | TAW=%.1f RAW=%.1f | Water=%.1f L (Valve: %ds)\n",
           farm[0].moisture_15cm, farm[0].moisture_45cm, farm[0].et0_water_loss,
           farm[0].etc_mm_day, farm[0].taw_mm, farm[0].raw_mm,
           farm[0].water_needed_L, farm[0].valve_runtime_s);
    printf("Plot #1: M15=%.1f%% M45=%.1f%% | ET0=%.2f mm/day | ETc=%.2f | TAW=%.1f RAW=%.1f | Water=%.1f L (Valve: %ds)\n",
           farm[1].moisture_15cm, farm[1].moisture_45cm, farm[1].et0_water_loss,
           farm[1].etc_mm_day, farm[1].taw_mm, farm[1].raw_mm,
           farm[1].water_needed_L, farm[1].valve_runtime_s);

    return 0;
}
