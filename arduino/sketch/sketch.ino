/*
 * Piccolo-80 on an IoT board (Arduino Uno / ESP32) - for Wokwi or real hardware.
 * 1) checks the cipher against the official test vector
 * 2) benchmarks key setup, one block, and a 32-byte CTR message
 * 3) simulates a sensor: encrypt reading -> print on the "wire" -> decrypt like a receiver
 * Open the Serial Monitor at 115200 baud.
 */
#include <Arduino.h>
#include <stdint.h>
#include <string.h>

#ifdef __AVR__
  #include <avr/pgmspace.h>
  const uint8_t SBOX[16] PROGMEM = {0xe,0x4,0xb,0x2,0x3,0x8,0x0,0x9,0x1,0xa,0x7,0xf,0x6,0xc,0x5,0xd};
  #define SB(i) pgm_read_byte(&SBOX[(i)])
  #define BENCH_BLOCKS 300
  #define BOARD "Arduino Uno (AVR 16 MHz)"
#else
  const uint8_t SBOX[16] = {0xe,0x4,0xb,0x2,0x3,0x8,0x0,0x9,0x1,0xa,0x7,0xf,0x6,0xc,0x5,0xd};
  #define SB(i) SBOX[(i)]
  #define BENCH_BLOCKS 20000
  #define BOARD "ESP32"
#endif

#define ROUNDS 25

typedef struct { uint16_t wk[4]; uint16_t rk[2 * ROUNDS]; } piccolo_ctx;   // 108 bytes

static uint8_t mul2(uint8_t x) { x <<= 1; if (x & 0x10) x ^= 0x13; return x & 0x0f; }
static uint8_t mul3(uint8_t x) { return mul2(x) ^ x; }

static uint16_t piccolo_F(uint16_t x)
{
    uint8_t a = SB((x >> 12) & 0xf), b = SB((x >> 8) & 0xf), c = SB((x >> 4) & 0xf), d = SB(x & 0xf);
    uint8_t t0 = mul2(a) ^ mul3(b) ^ c ^ d;
    uint8_t t1 = a ^ mul2(b) ^ mul3(c) ^ d;
    uint8_t t2 = a ^ b ^ mul2(c) ^ mul3(d);
    uint8_t t3 = mul3(a) ^ b ^ c ^ mul2(d);
    return (uint16_t)((SB(t0) << 12) | (SB(t1) << 8) | (SB(t2) << 4) | SB(t3));
}

static void RP(uint16_t x[4])
{
    uint8_t b[8], n[8];
    for (int i = 0; i < 4; i++) { b[2*i] = x[i] >> 8; b[2*i+1] = x[i] & 0xff; }
    n[0]=b[2]; n[1]=b[7]; n[2]=b[4]; n[3]=b[1]; n[4]=b[6]; n[5]=b[3]; n[6]=b[0]; n[7]=b[5];
    for (int i = 0; i < 4; i++) x[i] = (uint16_t)((n[2*i] << 8) | n[2*i+1]);
}

void piccolo_set_key(piccolo_ctx *ctx, const uint8_t key[10])
{
    uint16_t k[5];
    for (int i = 0; i < 5; i++) k[i] = (uint16_t)((key[2*i] << 8) | key[2*i+1]);
    ctx->wk[0] = (k[0] & 0xff00) | (k[1] & 0x00ff);
    ctx->wk[1] = (k[1] & 0xff00) | (k[0] & 0x00ff);
    ctx->wk[2] = (k[4] & 0xff00) | (k[3] & 0x00ff);
    ctx->wk[3] = (k[3] & 0xff00) | (k[4] & 0x00ff);
    for (int i = 0; i < ROUNDS; i++) {
        uint32_t c = (uint32_t)(i + 1);
        uint32_t con = ((c << 27) | (c << 17) | (c << 10) | c) ^ 0x0f1e2d3cUL;
        uint16_t ka, kb;
        switch (i % 5) {
            case 0: case 2: ka = k[2]; kb = k[3]; break;
            case 1: case 4: ka = k[0]; kb = k[1]; break;
            default:        ka = k[4]; kb = k[4]; break;
        }
        ctx->rk[2*i]   = (uint16_t)(con >> 16)    ^ ka;
        ctx->rk[2*i+1] = (uint16_t)(con & 0xffff) ^ kb;
    }
}

void piccolo_encrypt_block(const piccolo_ctx *ctx, const uint8_t in[8], uint8_t out[8])
{
    uint16_t x[4];
    for (int i = 0; i < 4; i++) x[i] = (uint16_t)((in[2*i] << 8) | in[2*i+1]);
    x[0] ^= ctx->wk[0]; x[2] ^= ctx->wk[1];
    for (int i = 0; i < ROUNDS - 1; i++) {
        x[1] ^= piccolo_F(x[0]) ^ ctx->rk[2*i];
        x[3] ^= piccolo_F(x[2]) ^ ctx->rk[2*i+1];
        RP(x);
    }
    x[1] ^= piccolo_F(x[0]) ^ ctx->rk[2*ROUNDS-2];
    x[3] ^= piccolo_F(x[2]) ^ ctx->rk[2*ROUNDS-1];
    x[0] ^= ctx->wk[2]; x[2] ^= ctx->wk[3];
    for (int i = 0; i < 4; i++) { out[2*i] = x[i] >> 8; out[2*i+1] = x[i] & 0xff; }
}

void piccolo_ctr_crypt(const piccolo_ctx *ctx, uint32_t nonce, uint32_t counter,
                       const uint8_t *in, uint8_t *out, size_t len)
{
    uint8_t block[8], ks[8];
    while (len > 0) {
        block[0] = nonce >> 24;   block[1] = nonce >> 16;   block[2] = nonce >> 8;   block[3] = nonce;
        block[4] = counter >> 24; block[5] = counter >> 16; block[6] = counter >> 8; block[7] = counter;
        piccolo_encrypt_block(ctx, block, ks);
        size_t n = (len < 8) ? len : 8;
        for (size_t i = 0; i < n; i++) out[i] = in[i] ^ ks[i];
        in += n; out += n; len -= n; counter++;
    }
}

/* ------------------------------------------------------------------------- */

static piccolo_ctx ctx;
static const uint8_t KEY[10] = {0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99};
static uint32_t session = 0xA1B2C3D4UL;
static uint32_t msg_counter = 1;
static volatile uint8_t sink;

static void printHex(const uint8_t *d, size_t n)
{
    for (size_t i = 0; i < n; i++) { if (d[i] < 16) Serial.print('0'); Serial.print(d[i], HEX); }
}

void setup()
{
    Serial.begin(115200);
    delay(500);
    Serial.println();
    Serial.println(F("=== Piccolo-80 on IoT board ==="));
    Serial.print(F("Board: ")); Serial.println(F(BOARD));
    Serial.print(F("RAM used by cipher context: ")); Serial.print(sizeof(piccolo_ctx)); Serial.println(F(" bytes"));

    /* 1) official test vector */
    const uint8_t pt[8]  = {0x01,0x23,0x45,0x67,0x89,0xab,0xcd,0xef};
    const uint8_t exp[8] = {0x8d,0x2b,0xff,0x99,0x35,0xf8,0x40,0x56};
    uint8_t ct[8];
    piccolo_set_key(&ctx, KEY);
    piccolo_encrypt_block(&ctx, pt, ct);
    Serial.print(F("Ciphertext: ")); printHex(ct, 8); Serial.println();
    Serial.print(F("Official test vector: "));
    Serial.println(memcmp(ct, exp, 8) == 0 ? F("PASS") : F("FAIL"));

    /* 2) benchmark */
    uint8_t b[8] = {1,2,3,4,5,6,7,8};
    unsigned long t0 = micros();
    for (int i = 0; i < BENCH_BLOCKS; i++) piccolo_encrypt_block(&ctx, b, b);
    unsigned long t1 = micros();
    sink ^= b[0];
    float us_block = (float)(t1 - t0) / BENCH_BLOCKS;

    uint8_t k[10]; memcpy(k, KEY, 10);
    const int KS_N = 200;
    t0 = micros();
    for (int i = 0; i < KS_N; i++) { k[0] = (uint8_t)i; piccolo_set_key(&ctx, k); sink ^= (uint8_t)ctx.rk[0]; }
    t1 = micros();
    float us_key = (float)(t1 - t0) / KS_N;
    piccolo_set_key(&ctx, KEY);

    uint8_t msg32[32] = {0}, out32[32];
    const int CTR_N = BENCH_BLOCKS / 4;
    t0 = micros();
    for (int i = 0; i < CTR_N; i++) piccolo_ctr_crypt(&ctx, session, (uint32_t)i, msg32, out32, 32);
    t1 = micros();
    sink ^= out32[0];
    float us_ctr32 = (float)(t1 - t0) / CTR_N;

    Serial.println(F("--- Benchmark results (copy into report) ---"));
    Serial.print(F("Key setup            : ")); Serial.print(us_key, 2);    Serial.println(F(" us"));
    Serial.print(F("One 8-byte block     : ")); Serial.print(us_block, 2);  Serial.println(F(" us"));
    Serial.print(F("Throughput           : ")); Serial.print(8000.0f / us_block, 1); Serial.println(F(" KB/s"));
    Serial.print(F("32-byte CTR message  : ")); Serial.print(us_ctr32, 2);  Serial.println(F(" us"));
    Serial.println(F("Flash/RAM totals: see the build output of the simulator or Arduino IDE."));
    Serial.println();
    Serial.println(F("=== Sensor demo (encrypt -> wire -> decrypt) ==="));
}

void loop()
{
    /* fake sensor reading (replace with a real DHT22 reading if you attach one) */
    float temp = 24.0f + (float)random(0, 80) / 10.0f;
    int hum = 50 + (int)random(0, 20);
    char text[32];
    snprintf(text, sizeof(text), "Temp=%d.%dC Hum=%d%% Node=07", (int)temp, (int)(temp * 10) % 10, hum);
    size_t len = strlen(text);

    uint8_t enc[32], dec[33];
    piccolo_ctr_crypt(&ctx, session, msg_counter, (const uint8_t *)text, enc, len);

    Serial.print(F("[sensor ] reading : ")); Serial.println(text);
    Serial.print(F("[wire   ] ctr=")); Serial.print(msg_counter); Serial.print(F(" data="));
    printHex(enc, len); Serial.println();

    piccolo_ctr_crypt(&ctx, session, msg_counter, enc, dec, len);    /* receiver side */
    dec[len] = 0;
    Serial.print(F("[receive] decrypted: ")); Serial.println((char *)dec);
    Serial.println();

    msg_counter += (len + 7) / 8;     /* never reuse counter values */
    delay(2000);
}
