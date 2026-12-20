"""Sensor node: creates temperature/humidity readings, encrypts them with Piccolo-80 (CTR)
and sends them to the receiver over UDP.
"""
import random
import socket
import time
from piccolo import Piccolo80

KEY = bytes.fromhex("00112233445566778899")   # shared secret (same as in receiver.py)
HOST, PORT = "127.0.0.1", 5005
NUM_READINGS = 10

cipher = Piccolo80(KEY)
session = random.getrandbits(32)     # new random value every time the sensor starts
counter = 1                          # message counter: NEVER reused within a session
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

temp, hum = 27.0, 60.0
print(f"Sensor started, session {session:08x}\n")
for n in range(NUM_READINGS):
    temp += random.uniform(-0.4, 0.4)
    hum += random.uniform(-1.0, 1.0)
    reading = f"Temp={temp:.1f}C Hum={hum:.0f}% Node=07".encode("ascii")

    encrypted = cipher.ctr_crypt(session, counter, reading)
    packet = session.to_bytes(4, "big") + counter.to_bytes(4, "big") + encrypted
    sock.sendto(packet, (HOST, PORT))

    print(f"sent reading : {reading.decode()}")
    print(f"on the wire  : {packet.hex()}\n")

    counter += (len(reading) + 7) // 8      # move counter past the blocks just used
    time.sleep(1)
print("Sensor finished.")
