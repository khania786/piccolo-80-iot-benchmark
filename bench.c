/*
 * Benchmark for Piccolo-80 on a PC.
 * Measures: key setup time, single-block encryption time, CTR throughput for
 * different message sizes, and RAM used by the cipher context.
 * Output: printed table + results_pc.csv  (used by plot_results.py)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "piccolo.h"

#ifdef _WIN32
  #include <windows.h>
  static double now_sec(void)
  {
      LARGE_INTEGER f, c;
      QueryPerformanceFrequency(&f);
      QueryPerformanceCounter(&c);
      return (double)c.QuadPart / (double)f.QuadPart;
  }
#else
  #include <time.h>
  static double now_sec(void)
  {
      struct timespec t;
      clock_gettime(CLOCK_MONOTONIC, &t);
      return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
  }
#endif

#define RUNS 7

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}
static double median(double *v, int n)
{
    qsort(v, n, sizeof(double), cmp_double);
    return v[n / 2];
}

/* volatile sink so the compiler cannot delete the work */
static volatile uint8_t sink;

int main(void)
{
    const uint8_t key[10] = {0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99};
    piccolo_ctx ctx;
    FILE *csv;
    int run, s;
    double t0, t1;
    double times[RUNS];

    piccolo_set_key(&ctx, key);

    printf("=== Piccolo-80 benchmark (PC) ===\n");
    printf("RAM used by cipher context : %u bytes\n", (unsigned)sizeof(piccolo_ctx));

    csv = fopen("results_pc.csv", "w");
    if (!csv) { printf("Cannot create results_pc.csv\n"); return 1; }
    fprintf(csv, "metric,value,unit\n");
    fprintf(csv, "ram_context,%u,bytes\n", (unsigned)sizeof(piccolo_ctx));

    /* ---- 1) key setup time ---- */
    {
        const long N = 300000;
        uint8_t k[10];
        memcpy(k, key, 10);
        for (run = 0; run < RUNS; run++) {
            long i;
            t0 = now_sec();
            for (i = 0; i < N; i++) {
                k[0] = (uint8_t)i;               /* change key each time */
                piccolo_set_key(&ctx, k);
                sink ^= (uint8_t)(ctx.rk[0]);
            }
            t1 = now_sec();
            times[run] = (t1 - t0) / N * 1e9;     /* ns per key setup */
        }
        printf("Key setup                  : %.1f ns\n", median(times, RUNS));
        fprintf(csv, "key_setup,%.2f,ns\n", median(times, RUNS));
        piccolo_set_key(&ctx, key);
    }

    /* ---- 2) single block encryption ---- */
    {
        const long N = 2000000;
        double per_run[RUNS];
        for (run = 0; run < RUNS; run++) {
            uint8_t b[8] = {1,2,3,4,5,6,7,8};
            long i;
            t0 = now_sec();
            for (i = 0; i < N; i++)
                piccolo_encrypt_block(&ctx, b, b);   /* chained: output feeds next input */
            t1 = now_sec();
            sink ^= b[0];
            per_run[run] = (t1 - t0) / N * 1e9;      /* ns per block */
            times[run] = per_run[run];
            fprintf(csv, "block_run%d,%.2f,ns\n", run + 1, per_run[run]);
        }
        {
            double med = median(times, RUNS);
            printf("Encrypt one 8-byte block   : %.1f ns  (%.2f MB/s)\n",
                   med, 8.0 / med * 1e9 / 1e6);
            fprintf(csv, "block_time,%.2f,ns\n", med);
            fprintf(csv, "block_throughput,%.3f,MB/s\n", 8.0 / med * 1e9 / 1e6);
        }
    }

    /* ---- 3) CTR throughput vs message size (typical sensor packets are small) ---- */
    {
        const int sizes[] = {8, 16, 32, 64, 128, 256, 1024, 65536};
        const int nsz = (int)(sizeof(sizes) / sizeof(sizes[0]));
        uint8_t *buf = (uint8_t *)malloc(65536);
        if (!buf) return 1;
        memset(buf, 0xAB, 65536);

        printf("\nCTR mode throughput by message size:\n");
        printf("  size(bytes)   time/msg(ns)   throughput(MB/s)\n");
        for (s = 0; s < nsz; s++) {
            int size = sizes[s];
            long N = 40000000L / (size + 64);          /* roughly equal total work */
            if (N < 200) N = 200;
            for (run = 0; run < RUNS; run++) {
                long i;
                t0 = now_sec();
                for (i = 0; i < N; i++)
                    piccolo_ctr_crypt(&ctx, 0x12345678u, (uint32_t)i, buf, buf, (size_t)size);
                t1 = now_sec();
                sink ^= buf[0];
                times[run] = (t1 - t0) / N * 1e9;
            }
            {
                double med = median(times, RUNS);
                double mbps = (double)size / med * 1e9 / 1e6;
                printf("  %-12d  %-13.1f  %.2f\n", size, med, mbps);
                fprintf(csv, "ctr_%d_time,%.2f,ns\n", size, med);
                fprintf(csv, "ctr_%d_throughput,%.3f,MB/s\n", size, mbps);
            }
        }
        free(buf);
    }

    fclose(csv);
    printf("\nSaved results_pc.csv\n");
    return 0;
}
