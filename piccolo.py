"""Piccolo-80 in pure Python (64-bit block, 80-bit key, 25 rounds) + CTR mode.
Independent re-implementation of piccolo.c, used by the sensor/receiver demo.
"""
SBOX = [0xE, 0x4, 0xB, 0x2, 0x3, 0x8, 0x0, 0x9, 0x1, 0xA, 0x7, 0xF, 0x6, 0xC, 0x5, 0xD]
ROUNDS = 25


def _mul2(x):
    x <<= 1
    if x & 0x10:
        x ^= 0x13          # x^4 + x + 1
    return x & 0xF


def _mul3(x):
    return _mul2(x) ^ x


def _F(x):
    a, b, c, d = (SBOX[(x >> s) & 0xF] for s in (12, 8, 4, 0))
    t0 = _mul2(a) ^ _mul3(b) ^ c ^ d
    t1 = a ^ _mul2(b) ^ _mul3(c) ^ d
    t2 = a ^ b ^ _mul2(c) ^ _mul3(d)
    t3 = _mul3(a) ^ b ^ c ^ _mul2(d)
    return (SBOX[t0] << 12) | (SBOX[t1] << 8) | (SBOX[t2] << 4) | SBOX[t3]


def _RP(x):
    b = []
    for w in x:
        b += [w >> 8, w & 0xFF]
    n = [b[2], b[7], b[4], b[1], b[6], b[3], b[0], b[5]]
    return [(n[2 * i] << 8) | n[2 * i + 1] for i in range(4)]


class Piccolo80:
    def __init__(self, key: bytes):
        if len(key) != 10:
            raise ValueError("Piccolo-80 key must be exactly 10 bytes (80 bits)")
        k = [(key[2 * i] << 8) | key[2 * i + 1] for i in range(5)]
        self.wk = [
            (k[0] & 0xFF00) | (k[1] & 0x00FF),
            (k[1] & 0xFF00) | (k[0] & 0x00FF),
            (k[4] & 0xFF00) | (k[3] & 0x00FF),
            (k[3] & 0xFF00) | (k[4] & 0x00FF),
        ]
        self.rk = []
        for i in range(ROUNDS):
            c = i + 1
            con = ((c << 27) | (c << 17) | (c << 10) | c) ^ 0x0F1E2D3C
            ca, cb = con >> 16, con & 0xFFFF
            m = i % 5
            if m in (0, 2):
                ka, kb = k[2], k[3]
            elif m in (1, 4):
                ka, kb = k[0], k[1]
            else:
                ka, kb = k[4], k[4]
            self.rk += [ca ^ ka, cb ^ kb]

    def encrypt_block(self, block: bytes) -> bytes:
        x = [(block[2 * i] << 8) | block[2 * i + 1] for i in range(4)]
        x[0] ^= self.wk[0]
        x[2] ^= self.wk[1]
        for i in range(ROUNDS - 1):
            x[1] ^= _F(x[0]) ^ self.rk[2 * i]
            x[3] ^= _F(x[2]) ^ self.rk[2 * i + 1]
            x = _RP(x)
        x[1] ^= _F(x[0]) ^ self.rk[2 * ROUNDS - 2]
        x[3] ^= _F(x[2]) ^ self.rk[2 * ROUNDS - 1]
        x[0] ^= self.wk[2]
        x[2] ^= self.wk[3]
        out = b""
        for w in x:
            out += bytes([w >> 8, w & 0xFF])
        return out

    def ctr_crypt(self, session: int, counter: int, data: bytes) -> bytes:
        """Encrypt or decrypt. Counter block = session(4 bytes) | counter(4 bytes), big-endian."""
        out = bytearray()
        for off in range(0, len(data), 8):
            blk = session.to_bytes(4, "big") + ((counter + off // 8) & 0xFFFFFFFF).to_bytes(4, "big")
            ks = self.encrypt_block(blk)
            chunk = data[off:off + 8]
            out += bytes(a ^ b for a, b in zip(chunk, ks))
        return bytes(out)
