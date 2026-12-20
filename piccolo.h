/*
 * Piccolo-80 lightweight block cipher (64-bit block, 80-bit key, 25 rounds)
 * Reference: Shibutani et al., "Piccolo: An Ultra-Lightweight Blockcipher", CHES 2011.
 *
 * No malloc, no OS calls: this same file runs on a PC, Arduino and ESP32.
 */
#ifndef PICCOLO_H
#define PICCOLO_H

#include <stdint.h>
#include <stddef.h>

#define PICCOLO_ROUNDS     25
#define PICCOLO_BLOCK_SIZE 8    /* bytes */
#define PICCOLO_KEY_SIZE   10   /* bytes = 80 bits */

typedef struct {
    uint16_t wk[4];                    /* whitening keys */
    uint16_t rk[2 * PICCOLO_ROUNDS];   /* round keys     */
} piccolo_ctx;                         /* 108 bytes of RAM in total */

/* Expand the 80-bit key into whitening and round keys. */
void piccolo_set_key(piccolo_ctx *ctx, const uint8_t key[PICCOLO_KEY_SIZE]);

/* Encrypt one 8-byte block (big-endian byte order, as in the paper). */
void piccolo_encrypt_block(const piccolo_ctx *ctx,
                           const uint8_t in[PICCOLO_BLOCK_SIZE],
                           uint8_t out[PICCOLO_BLOCK_SIZE]);

/*
 * CTR mode. The 8-byte counter block is: nonce (4 bytes, big-endian) | counter (4 bytes, big-endian).
 * The same call encrypts and decrypts. NEVER reuse the same (key, nonce, counter) twice.
 * in and out may point to the same buffer.
 */
void piccolo_ctr_crypt(const piccolo_ctx *ctx,
                       uint32_t nonce, uint32_t counter,
                       const uint8_t *in, uint8_t *out, size_t len);

#endif
