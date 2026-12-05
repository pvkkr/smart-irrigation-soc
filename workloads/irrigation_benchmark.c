/*
 * ==============================================================================
 * Smart Irrigation & Fertigation Benchmark for gem5 Architectural Simulation
 * ==============================================================================
 * Workload Description:
 *  - Models 64 Agricultural Field Plots across a 500-Acre Farmland.
 *  - Zone 2 Central Brain SoC Workload:
 *      * Core 0 Task: Double-Precision FAO-56 Penman-Monteith Evapotranspiration (ET0).
 *      * Core 1 Task: Soil Moisture Depletion Tracking, NPK Dosing & Valve Timing.
 *  - Configurable for Single-Pass (Cold Startup) or Multi-Cycle (Steady-State).
 *
 * Compilation Command (RISC-V 64-bit Static):
 *   riscv64-linux-gnu-gcc -static -pthread -O2 irrigation_benchmark.c -o irrigation_benchmark -lm
 * ==============================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <pthread.h>

#define NUM_PLOTS 64
#define NUM_CYCLES 10   // 10 consecutive monitoring cycles to capture steady-state multicore behavior

// Structure representing agricultural telemetry & actuation parameters for each plot
typedef struct {
    int   plot_id;
    float soil_moisture;    // Volumetric water content (%)
    float temperature;      // Ambient temperature (°C)
    float humidity;         // Relative humidity (%)
    float solar_radiation;  // Solar irradiance (MJ/m^2/day)
    float nitrogen;         // Soil N level (mg/kg)
    float phosphorus;       // Soil P level (mg/kg)
    float potassium;        // Soil K level (mg/kg)
    
    // Computed outputs
    float et0_water_loss;   // Daily Evapotranspiration (mm/day)
    float water_needed_L;   // Irrigation volume (Liters)
    int   valve_runtime_s;  // Solenoid valve open duration (s)
    float dose_N_ml;        // Urea injection (mL)
    float dose_P_ml;        // Phosphoric acid injection (mL)
    float dose_K_ml;        // Potassium chloride injection (mL)
} FarmPlot;

FarmPlot farm[NUM_PLOTS];

// Core 0 Workload: Floating-Point Evapotranspiration (FAO-56 Penman-Monteith)
void* core0_evapotranspiration_math(void* arg) {
    int cycles = *(int*)arg;
    for (int c = 0; c < cycles; c++) {
        for (int i = 0; i < NUM_PLOTS; i++) {
            float T = farm[i].temperature;
            float Rn = farm[i].solar_radiation;
            float RH = farm[i].humidity;

            // Saturation vapor pressure (es) in kPa: 0.6108 * exp((17.27 * T) / (T + 237.3))
            float es = 0.6108f * expf((17.27f * T) / (T + 237.3f));
            // Actual vapor pressure (ea) in kPa
            float ea = es * (RH / 100.0f);
            // Slope of saturation vapor pressure curve (Delta)
            float delta = (4098.0f * es) / ((T + 237.3f) * (T + 237.3f));
            float gamma = 0.067f; // Psychrometric constant (kPa/°C)
            float u2 = 2.0f;      // Standard wind speed at 2m (m/s)

            // Standard FAO-56 Penman-Monteith Equation
            float num = 0.408f * delta * (Rn - 0.2f) + gamma * (900.0f / (T + 273.0f)) * u2 * (es - ea);
            float den = delta + gamma * (1.0f + 0.34f * u2);
            farm[i].et0_water_loss = num / den;
        }
    }
    return NULL;
}

// Core 1 Workload: Soil Moisture Depletion, NPK Fertigation, & Valve Actuation Timings
void* core1_soil_and_valve_scheduling(void* arg) {
    int cycles = *(int*)arg;
    const float TARGET_N = 45.0f;
    const float TARGET_P = 25.0f;
    const float TARGET_K = 75.0f;

    for (int c = 0; c < cycles; c++) {
        for (int i = 0; i < NUM_PLOTS; i++) {
            // Water balance and deficit calculation
            if (farm[i].soil_moisture < 22.0f) {
                float deficit = 22.0f - farm[i].soil_moisture;
                farm[i].water_needed_L = deficit * 45.0f * (1.0f + farm[i].et0_water_loss * 0.1f);
                farm[i].valve_runtime_s = (int)(farm[i].water_needed_L / 0.5f); // 0.5 L/sec emitter
            } else {
                farm[i].water_needed_L = 0.0f;
                farm[i].valve_runtime_s = 0;
            }

            // NPK Nutrient Deficit & Fertilizer Injection Dosing
            float def_N = TARGET_N - farm[i].nitrogen;
            float def_P = TARGET_P - farm[i].phosphorus;
            float def_K = TARGET_K - farm[i].potassium;

            farm[i].dose_N_ml = (def_N > 0.0f) ? def_N * 2.2f : 0.0f;
            farm[i].dose_P_ml = (def_P > 0.0f) ? def_P * 1.8f : 0.0f;
            farm[i].dose_K_ml = (def_K > 0.0f) ? def_K * 2.6f : 0.0f;
        }
    }
    return NULL;
}

int main(int argc, char** argv) {
    int cycles = NUM_CYCLES;
    if (argc > 1) {
        cycles = atoi(argv[1]);
        if (cycles <= 0) cycles = 1;
    }

    printf("=================================================================\n");
    printf("[SoC WORKLOAD] Smart Irrigation & Fertigation Benchmark\n");
    printf("[SoC WORKLOAD] Farm Configuration: 64 Plots across 500 Acres\n");
    printf("[SoC WORKLOAD] Executing %d Closed-Loop Monitoring Cycle(s)...\n", cycles);
    printf("=================================================================\n");

    // Initialize 64 plots with deterministic sensor telemetry
    for (int i = 0; i < NUM_PLOTS; i++) {
        farm[i].plot_id         = i;
        farm[i].soil_moisture   = 13.5f + (float)(i % 12);
        farm[i].temperature     = 31.0f + (float)(i % 6);
        farm[i].humidity        = 42.0f - (float)(i % 10);
        farm[i].solar_radiation = 18.5f + (float)(i % 5);
        farm[i].nitrogen        = 18.0f + (float)(i % 15);
        farm[i].phosphorus      = 8.0f  + (float)(i % 8);
        farm[i].potassium       = 24.0f + (float)(i % 12);
        farm[i].et0_water_loss  = 0.0f;
        farm[i].water_needed_L  = 0.0f;
        farm[i].valve_runtime_s = 0;
        farm[i].dose_N_ml       = 0.0f;
        farm[i].dose_P_ml       = 0.0f;
        farm[i].dose_K_ml       = 0.0f;
    }

    // Spawn Core 0 and Core 1 parallel pipeline
    pthread_t thread0, thread1;
    pthread_create(&thread0, NULL, core0_evapotranspiration_math, &cycles);
    pthread_create(&thread1, NULL, core1_soil_and_valve_scheduling, &cycles);

    pthread_join(thread0, NULL);
    pthread_join(thread1, NULL);

    printf("\n[SoC BENCHMARK COMPLETED SUCCESSFULLY]\n");
    printf("Sample Plot #0: Moisture=%.1f%% | ET0=%.2f mm/day | Water=%.1f L (Valve: %ds)\n",
           farm[0].soil_moisture, farm[0].et0_water_loss, farm[0].water_needed_L, farm[0].valve_runtime_s);
    printf("                Fertigation Doses: N=%.1f mL | P=%.1f mL | K=%.1f mL\n",
           farm[0].dose_N_ml, farm[0].dose_P_ml, farm[0].dose_K_ml);
    printf("Sample Plot #1: Moisture=%.1f%% | ET0=%.2f mm/day | Water=%.1f L (Valve: %ds)\n",
           farm[1].soil_moisture, farm[1].et0_water_loss, farm[1].water_needed_L, farm[1].valve_runtime_s);
    printf("                Fertigation Doses: N=%.1f mL | P=%.1f mL | K=%.1f mL\n",
           farm[1].dose_N_ml, farm[1].dose_P_ml, farm[1].dose_K_ml);
    printf("=================================================================\n");

    return 0;
}
