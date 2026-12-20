# Piccolo-80 on IoT Devices: Implementation, Benchmark and Secure Sensor Demo

A cryptography course project. It implements the **Piccolo-80** lightweight block cipher in C, Python and Arduino code, validates it against the official test vector, uses it in **CTR mode** to protect sensor readings from a sensor to a receiver, and measures its speed and memory use on a PC and on a simulated Arduino Uno and ESP32.

> **Educational project.** Do not use this code to protect real data. It has no message authentication and uses a hard-coded demo key.

**Author:** [[Hassan Naqvi & Umer Aziz ]

---

## Results at a glance

| | PC (older Core i5, real) | Arduino Uno (Wokwi simulator) |
|---|---|---|
| Official test vector | PASS | PASS |
| One 8-byte block | 1.04 to 1.05 µs | 855.57 µs |
| Throughput | 7.6 to 7.7 MB/s | 9.4 KB/s |
| Key setup (once per key) | 0.088 to 0.167 µs | 1,066.54 µs |
| 32-byte CTR message | 4.1 to 4.2 µs | 3,465 µs |
| Cipher code size (flash) | 1,208 bytes | 1,182 bytes (3.7% of 32 KB) |
| Cipher RAM | 108 bytes | 118 bytes (5.8% of 2 KB) |

- The PC was benchmarked twice; the two runs are shown as ranges.
- The ESP32 simulation passes the test vector, but its timings are limited by simulation speed, so only correctness and memory are used from it.
- Energy was not measured (no hardware).

---

## 1. How Piccolo-80 works

Piccolo is a lightweight block cipher published at CHES 2011 by Shibutani et al. It is designed for small devices such as sensor nodes and RFID tags.

| Property | Piccolo-80 |
|---|---|
| Block size | 64 bits (8 bytes) |
| Key size | 80 bits (10 bytes) |
| Rounds | 25 |
| Structure | Generalized Feistel network (GFN) on four 16-bit words |
| Stored key material | 4 whitening keys + 50 round keys (16 bits each) = 108 bytes |

### 1.1 The big picture

The 64-bit block is split into four 16-bit words `x0, x1, x2, x3`.

```mermaid
flowchart TD
    A["Plaintext: 64 bits = x0 x1 x2 x3"] --> B["Pre-whitening: x0 = x0 XOR wk0, x2 = x2 XOR wk1"]
    B --> C["Rounds 1 to 24: round function, then byte shuffle RP"]
    C --> D["Round 25: round function only, no shuffle"]
    D --> E["Post-whitening: x0 = x0 XOR wk2, x2 = x2 XOR wk3"]
    E --> F["Ciphertext: 64 bits"]
```

### 1.2 One round

Every round does the same three things:

```
x1 = x1 XOR F(x0) XOR rk[2i]
x3 = x3 XOR F(x2) XOR rk[2i+1]
(x0, x1, x2, x3) = RP(x0, x1, x2, x3)      // byte shuffle, skipped in the last round
```

Only `x1` and `x3` change in the first two lines; `x0` and `x2` are used as input to `F`. The shuffle `RP` then moves bytes around so that the next round mixes different data. This is why it is called a Feistel network.

### 1.3 The F function (16 bits in, 16 bits out)

```mermaid
flowchart LR
    I["16-bit input"] --> S1["Split into four 4-bit nibbles, apply the S-box to each"]
    S1 --> M["Multiply the nibbles by matrix M in GF(2^4)"]
    M --> S2["Apply the S-box to each nibble again"]
    S2 --> O["16-bit output"]
```

- **S-box** (4 bits to 4 bits, the only non-linear part):

| x | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | A | B | C | D | E | F |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| S(x) | E | 4 | B | 2 | 3 | 8 | 0 | 9 | 1 | A | 7 | F | 6 | C | 5 | D |

- **Diffusion matrix M**, with arithmetic in GF(2^4) using the polynomial x^4 + x + 1:

```
| 2 3 1 1 |
| 1 2 3 1 |
| 1 1 2 3 |
| 3 1 1 2 |
```

### 1.4 The shuffle RP

The 8 bytes `b0 b1 b2 b3 b4 b5 b6 b7` are rearranged to `b2 b7 b4 b1 b6 b3 b0 b5`.

### 1.5 Key schedule (80-bit key)

The key is cut into five 16-bit words `k0 ... k4`. `L` means the high byte and `R` the low byte.

| Key piece | Built from |
|---|---|
| `wk0` | `k0L` and `k1R` |
| `wk1` | `k1L` and `k0R` |
| `wk2` | `k4L` and `k3R` |
| `wk3` | `k3L` and `k4R` |

Round keys: for round `i`, the pair `(rk[2i], rk[2i+1])` is made from the key words below, each XORed with a round constant.

| `i mod 5` | Key words used |
|---|---|
| 0 or 2 | `k2, k3` |
| 1 or 4 | `k0, k1` |
| 3 | `k4, k4` |

The round constant for round `i` uses the 5-bit number `c = i + 1` and is `(c, 0, c, 00, c, 0, c)` XOR `0f1e2d3c` (32 bits, split into two 16-bit halves).

### 1.6 CTR mode (how we encrypt messages of any length)

Piccolo only encrypts exactly 8 bytes. **CTR mode** turns it into a stream cipher:

```mermaid
flowchart LR
    N["Counter block: session (4 bytes) + counter (4 bytes)"] --> E["Piccolo-80 encrypt"]
    K["80-bit key"] --> E
    E --> KS["8 bytes of keystream"]
    KS --> X["XOR"]
    P["8 bytes of the message"] --> X
    X --> C["8 bytes of ciphertext"]
```

The counter goes up by one for every block. Decryption is the same operation. **The same (key, session, counter) must never be used twice**, otherwise two ciphertexts leak the XOR of their plaintexts.

---

## 2. What we did, step by step

1. **Implemented Piccolo-80 in C** (`piccolo.c`, `piccolo.h`) with no dynamic memory, so the same code runs on a PC and on microcontrollers.
2. **Validated it** against the official test vector from the paper: key `00112233445566778899`, plaintext `0123456789abcdef`, ciphertext `8d2bff9935f84056` (`test_piccolo.c`).
3. **Wrote a separate Python version** (`piccolo.py`) and checked that it gives identical results (`test_piccolo_py.py`).
4. **Built the sensor-to-receiver demo** (`sensor.py`, `receiver.py`): the sensor encrypts a temperature and humidity reading, sends it over UDP, and the receiver decrypts it. Packet format:

   | Session (4 bytes) | Counter (4 bytes) | Encrypted reading |
   |---|---|---|

   The receiver remembers the highest counter seen per session and rejects older packets (replay protection).
5. **Benchmarked on the PC** (`bench.c`, `plot_results.py`): 7 repetitions per test, median reported.
6. **Ran on boards** (`arduino/sketch/sketch.ino`): test vector, benchmark and sensor demo on a simulated Arduino Uno and ESP32 in Wokwi.
7. **Measured the cipher's own flash and RAM on the Uno** by compiling two small sketches in Arduino IDE and subtracting:

   | Sketch | Flash | RAM |
   |---|---|---|
   | `baseline` (Serial only) | 1,594 bytes | 196 bytes |
   | `cipher_only` (baseline + Piccolo) | 2,776 bytes | 314 bytes |
   | **Difference = Piccolo** | **1,182 bytes** | **118 bytes** |

8. **Wrote the security analysis and report** (see `report/`).

### Screenshots

| Official test vector (C) | Sensor and receiver demo |
|---|---|
| ![C test vector](screenshots/fig01_pc_test_vector_c.jpg) | ![PC demo](screenshots/fig12_pc_sensor_receiver_demo.png) |

| Arduino Uno in Wokwi | PC benchmark |
|---|---|
| ![Uno benchmark](screenshots/fig03_uno_wokwi_benchmark.jpg) | ![PC benchmark](screenshots/fig05_pc_benchmark_output.jpg) |

All figures used in the report are in [`screenshots/`](screenshots/).

---

## 3. Repository contents

```
.
├── piccolo.c, piccolo.h        Piccolo-80 cipher and CTR mode (C)
├── test_piccolo.c              Test vector and CTR tests (C)
├── piccolo.py                  Piccolo-80 and CTR mode (Python)
├── test_piccolo_py.py          Test vector and cross-check with the C output
├── sensor.py, receiver.py      Sensor-to-receiver demo over UDP
├── bench.c                     PC benchmark (writes results_pc.csv)
├── plot_results.py             Draws charts from results_pc.csv
├── arduino/
│   ├── sketch/sketch.ino       Test, benchmark and sensor demo (Uno and ESP32)
│   ├── baseline/baseline.ino   Size measurement without the cipher
│   └── cipher_only/cipher_only.ino   Size measurement with the cipher
├── screenshots/                Evidence used in the report
├── results/                    Benchmark data
└── report/                     Project report
```

---

## 4. How to run it (Windows)

**Requirements:** Python 3, a C compiler such as MinGW-w64 gcc (through MSYS2), and `pip install matplotlib` for the charts. Open Command Prompt in the repository folder.

**Test the C cipher**

```
gcc -O2 -Wall -o test_piccolo test_piccolo.c piccolo.c
test_piccolo
```

Expected: `ALL TESTS PASSED`.

**Test the Python cipher**

```
python test_piccolo_py.py
```

Expected: three `PASS` lines.

**Run the sensor-to-receiver demo** (two Command Prompt windows)

```
python receiver.py        (window 1, start first)
python sensor.py          (window 2)
```

Press Ctrl+C in window 1 to stop the receiver.

**Benchmark and code size**

```
gcc -O2 -Wall -o bench bench.c piccolo.c
bench
python plot_results.py
gcc -Os -c piccolo.c -o piccolo.o
size piccolo.o
```

**Run on a board or simulator**

- **Wokwi (no hardware):** go to wokwi.com, create an Arduino Uno or ESP32 project, paste the contents of `arduino/sketch/sketch.ino`, click Start, and read the Serial Monitor.
- **Real board:** open the sketch in Arduino IDE, choose the board under Tools, upload, and open the Serial Monitor at 115200 baud.
- **Flash and RAM:** open `baseline.ino` and `cipher_only.ino` in Arduino IDE with the Uno selected, click Verify, and subtract the numbers.

---

## 5. Security notes and limitations

- **No practical attack** on the full 25-round Piccolo-80 was found in the papers reviewed. The best published biclique key-recovery attacks need about 2^79 operations (brute force is 2^80). The 80-bit key and 64-bit block still give a smaller safety margin than AES-128.
- **No authentication:** CTR mode gives confidentiality only. An attacker can flip bits in a ciphertext. A real system should add a MAC.
- **Counter restart:** the board sketch starts from the same session and counter after every reboot, which reuses keystream. A real device must keep the counter in non-volatile memory or start from a fresh random value.
- **Hard-coded key:** the demo key is in the source code.
- **Simulated timings:** board timings come from the Wokwi simulator. The ESP32 timing is not realistic and is not used.
- **No energy measurement.**

## 6. References

1. K. Shibutani, T. Isobe, H. Hiwatari, A. Mitsuda, T. Akishita, T. Shirai. *Piccolo: An Ultra-Lightweight Blockcipher.* CHES 2011.
2. Y. Wang, W. Wu, X. Yu. *Biclique Cryptanalysis of Reduced-Round Piccolo Block Cipher.* ISPEC 2012.
3. K. Jeong, H. Kang, C. Lee, J. Sung, S. Hong. *Biclique Cryptanalysis of Lightweight Block Ciphers PRESENT, Piccolo and LED.* IACR ePrint 2012/621.
4. S. Ahmadi, Z. Ahmadian, J. Mohajeri, M. R. Aref. *Low Data Complexity Biclique Cryptanalysis of Block Ciphers with Application to Piccolo and HIGHT.* IACR ePrint 2013/511.
