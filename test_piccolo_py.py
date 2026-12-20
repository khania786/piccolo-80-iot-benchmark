"""Checks the Python Piccolo against the official test vector."""
from piccolo import Piccolo80

key = bytes.fromhex("00112233445566778899")
pt = bytes.fromhex("0123456789abcdef")
expected = bytes.fromhex("8d2bff9935f84056")

c = Piccolo80(key)
ct = c.encrypt_block(pt)
print("ciphertext:", ct.hex())
print("expected  :", expected.hex())
print("Official vector:", "PASS" if ct == expected else "FAIL")

msg = b"Temp=27.5C Hum=61% Node=07"
enc = c.ctr_crypt(0xA1B2C3D4, 1, msg)
print("CTR cipher:", enc.hex())
print("CTR round trip:", "PASS" if c.ctr_crypt(0xA1B2C3D4, 1, enc) == msg else "FAIL")
# This is the same message/nonce/counter as test_piccolo.c, so the hex must match the C output.
print("Matches C output:", "PASS" if enc.hex() == "32e7602c898c530980596a1c9d0e6b0a0b3578344caed6811eac" else "FAIL")
