/* Checks the cipher against the official test vector from the Piccolo paper (Appendix A). */
#include <stdio.h>
#include <string.h>
#include "piccolo.h"

static void print_hex(const char *label, const uint8_t *d, size_t n)
{
    size_t i;
    printf("%-12s", label);
    for (i = 0; i < n; i++) printf("%02x", d[i]);
    printf("\n");
}

int main(void)
{
    const uint8_t key[10]  = {0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99};
    const uint8_t pt[8]    = {0x01,0x23,0x45,0x67,0x89,0xab,0xcd,0xef};
    const uint8_t expect[8]= {0x8d,0x2b,0xff,0x99,0x35,0xf8,0x40,0x56};
    uint8_t ct[8];
    piccolo_ctx ctx;
    int ok = 1;

    printf("=== Piccolo-80 test ===\n");

    /* 1) Official block test vector */
    piccolo_set_key(&ctx, key);
    piccolo_encrypt_block(&ctx, pt, ct);
    print_hex("key:", key, 10);
    print_hex("plaintext:", pt, 8);
    print_hex("ciphertext:", ct, 8);
    print_hex("expected:", expect, 8);
    if (memcmp(ct, expect, 8) == 0) printf("Test 1 (official vector): PASS\n");
    else { printf("Test 1 (official vector): FAIL\n"); ok = 0; }

    /* 2) CTR mode round trip, message length NOT a multiple of 8 */
    {
        const char *msg = "Temp=27.5C Hum=61% Node=07";
        size_t len = strlen(msg);
        uint8_t enc[64], dec[64];
        piccolo_ctr_crypt(&ctx, 0xA1B2C3D4u, 1, (const uint8_t *)msg, enc, len);
        piccolo_ctr_crypt(&ctx, 0xA1B2C3D4u, 1, enc, dec, len);
        dec[len] = 0;
        printf("\nCTR message : %s\n", msg);
        print_hex("CTR cipher:", enc, len);
        printf("CTR decrypt : %s\n", dec);
        if (memcmp(msg, dec, len) == 0 && memcmp(msg, enc, len) != 0)
            printf("Test 2 (CTR round trip): PASS\n");
        else { printf("Test 2 (CTR round trip): FAIL\n"); ok = 0; }
    }

    /* 3) CTR must equal ECB keystream: first CTR block = E(nonce|counter) xor plaintext */
    {
        uint8_t blk[8] = {0xA1,0xB2,0xC3,0xD4,0,0,0,1}, ks[8], p[8] = {0}, c[8];
        int i, same = 1;
        piccolo_encrypt_block(&ctx, blk, ks);
        piccolo_ctr_crypt(&ctx, 0xA1B2C3D4u, 1, p, c, 8);
        for (i = 0; i < 8; i++) if (c[i] != ks[i]) same = 0;
        printf("Test 3 (CTR keystream = E(nonce|counter)): %s\n", same ? "PASS" : "FAIL");
        if (!same) ok = 0;
    }

    printf("\n%s\n", ok ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return ok ? 0 : 1;
}
