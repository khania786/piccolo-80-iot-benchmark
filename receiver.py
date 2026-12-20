"""Receiver: gets encrypted sensor packets over UDP, decrypts and displays them.
Start this FIRST, then start sensor.py in a second window.
Packet format: session(4) | start_counter(4) | ciphertext
"""
import socket
from piccolo import Piccolo80

KEY = bytes.fromhex("00112233445566778899")   # shared secret (same as in sensor.py)
HOST, PORT = "127.0.0.1", 5005

cipher = Piccolo80(KEY)
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind((HOST, PORT))
sock.settimeout(1.0)   # wake up every second so Ctrl+C works on Windows
print(f"Receiver listening on {HOST}:{PORT}  (press Ctrl+C to stop)\n")

last_counter = {}     # session -> highest counter seen (replay protection)

try:
    while True:
        try:
            packet, addr = sock.recvfrom(1024)
        except socket.timeout:
            continue
        if len(packet) < 9:
            print("Ignored: packet too short")
            continue
        session = int.from_bytes(packet[0:4], "big")
        counter = int.from_bytes(packet[4:8], "big")
        cipher_bytes = packet[8:]

        if session in last_counter and counter <= last_counter[session]:
            print(f"REJECTED replayed/old packet (counter {counter})")
            continue

        plain = cipher.ctr_crypt(session, counter, cipher_bytes)
        last_counter[session] = counter
        try:
            text = plain.decode("ascii")
        except UnicodeDecodeError:
            text = "<unreadable - wrong key or corrupted packet>"
        print(f"[session {session:08x}, ctr {counter:4d}] received (hex): {cipher_bytes.hex()}")
        print(f"                              decrypted     : {text}\n")
except KeyboardInterrupt:
    print("\nReceiver stopped.")
