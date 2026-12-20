#include "piccolo.h"

/* 4-bit S-box (Table 2 of the paper) */
static const uint8_t SBOX[16] = {
    0xe, 0x4, 0xb, 0x2, 0x3, 0x8, 0x0, 0x9,
    0x1, 0xa, 0x7, 0xf, 0x6, 0xc, 0x5, 0xd
};

/* Multiplication by 2 and 3 in GF(2^4) with polynomial x^4 + x + 1 */
static uint8_t mul2(uint8_t x)
{
    x <<= 1;
    if (x & 0x10) x ^= 0x13;
    return x & 0x0f;
}
static uint8_t mul3(uint8_t x) { return mul2(x) ^ x; }

/* F-function: S-box layer -> diffusion matrix M -> S-box layer (16-bit in, 16-bit out) */
static uint16_t F(uint16_t x)
{
    uint8_t a = SBOX[(x >> 12) & 0xf];
    uint8_t b = SBOX[(x >> 8)  & 0xf];
    uint8_t c = SBOX[(x >> 4)  & 0xf];
    uint8_t d = SBOX[x & 0xf];

    /* M = | 2 3 1 1 |
           | 1 2 3 1 |
           | 1 1 2 3 |
           | 3 1 1 2 |  */
    uint8_t t0 = mul2(a) ^ mul3(b) ^ c       ^ d;
    uint8_t t1 = a       ^ mul2(b) ^ mul3(c) ^ d;
    uint8_t t2 = a       ^ b       ^ mul2(c) ^ mul3(d);
    uint8_t t3 = mul3(a) ^ b       ^ c       ^ mul2(d);

    return (uint16_t)((SBOX[t0] << 12) | (SBOX[t1] << 8) | (SBOX[t2] << 4) | SBOX[t3]);
}

/* Round permutation RP: bytes (x0..x7) <- (x2, x7, x4, x1, x6, x3, x0, x5) */
static void RP(uint16_t x[4])
{
    uint8_t b[8], n[8];
    int i;
    for (i = 0; i < 4; i++) {
        b[2 * i]     = (uint8_t)(x[i] >> 8);
        b[2 * i + 1] = (uint8_t)(x[i] & 0xff);
    }
    n[0] = b[2]; n[1] = b[7]; n[2] = b[4]; n[3] = b[1];
    n[4] = b[6]; n[5] = b[3]; n[6] = b[0]; n[7] = b[5];
    for (i = 0; i < 4; i++)
        x[i] = (uint16_t)((n[2 * i] << 8) | n[2 * i + 1]);
}

/* Key schedule for the 80-bit key (KS80) */
void piccolo_set_key(piccolo_ctx *ctx, const uint8_t key[PICCOLO_KEY_SIZE])
{
    uint16_t k[5];
    int i;

    for (i = 0; i < 5; i++)
        k[i] = (uint16_t)((key[2 * i] << 8) | key[2 * i + 1]);

    /* whitening keys: kL = high byte, kR = low byte */
    ctx->wk[0] = (uint16_t)((k[0] & 0xff00) | (k[1] & 0x00ff));
    ctx->wk[1] = (uint16_t)((k[1] & 0xff00) | (k[0] & 0x00ff));
    ctx->wk[2] = (uint16_t)((k[4] & 0xff00) | (k[3] & 0x00ff));
    ctx->wk[3] = (uint16_t)((k[3] & 0xff00) | (k[4] & 0x00ff));

    for (i = 0; i < PICCOLO_ROUNDS; i++) {
        /* constants: (c|0|c|00|c|0|c) xor 0f1e2d3c, where c = 5-bit (i+1) */
        uint32_t c   = (uint32_t)(i + 1);
        uint32_t con = (c << 27) | (c << 17) | (c << 10) | c;
        uint16_t ca, cb, ka, kb;
        con ^= 0x0f1e2d3cUL;
        ca = (uint16_t)(con >> 16);
        cb = (uint16_t)(con & 0xffff);

        switch (i % 5) {
            case 0: case 2: ka = k[2]; kb = k[3]; break;
            case 1: case 4: ka = k[0]; kb = k[1]; break;
            default:        ka = k[4]; kb = k[4]; break;   /* i % 5 == 3 */
        }
        ctx->rk[2 * i]     = ca ^ ka;
        ctx->rk[2 * i + 1] = cb ^ kb;
    }
}

void piccolo_encrypt_block(const piccolo_ctx *ctx,
                           const uint8_t in[PICCOLO_BLOCK_SIZE],
                           uint8_t out[PICCOLO_BLOCK_SIZE])
{
    uint16_t x[4];
    int i;

    for (i = 0; i < 4; i++)
        x[i] = (uint16_t)((in[2 * i] << 8) | in[2 * i + 1]);

    x[0] ^= ctx->wk[0];
    x[2] ^= ctx->wk[1];

    for (i = 0; i < PICCOLO_ROUNDS - 1; i++) {
        x[1] ^= F(x[0]) ^ ctx->rk[2 * i];
        x[3] ^= F(x[2]) ^ ctx->rk[2 * i + 1];
        RP(x);
    }
    /* last round has no RP */
    x[1] ^= F(x[0]) ^ ctx->rk[2 * PICCOLO_ROUNDS - 2];
    x[3] ^= F(x[2]) ^ ctx->rk[2 * PICCOLO_ROUNDS - 1];

    x[0] ^= ctx->wk[2];
    x[2] ^= ctx->wk[3];

    for (i = 0; i < 4; i++) {
        out[2 * i]     = (uint8_t)(x[i] >> 8);
        out[2 * i + 1] = (uint8_t)(x[i] & 0xff);
    }
}

void piccolo_ctr_crypt(const piccolo_ctx *ctx,
                       uint32_t nonce, uint32_t counter,
                       const uint8_t *in, uint8_t *out, size_t len)
{
    uint8_t block[8], ks[8];
    size_t i, n;

    while (len > 0) {
        block[0] = (uint8_t)(nonce >> 24);   block[1] = (uint8_t)(nonce >> 16);
        block[2] = (uint8_t)(nonce >> 8);    block[3] = (uint8_t)(nonce);
        block[4] = (uint8_t)(counter >> 24); block[5] = (uint8_t)(counter >> 16);
        block[6] = (uint8_t)(counter >> 8);  block[7] = (uint8_t)(counter);

        piccolo_encrypt_block(ctx, block, ks);   /* keystream block */

        n = (len < 8) ? len : 8;
        for (i = 0; i < n; i++)
            out[i] = in[i] ^ ks[i];

        in += n; out += n; len -= n;
        counter++;
    }
}
