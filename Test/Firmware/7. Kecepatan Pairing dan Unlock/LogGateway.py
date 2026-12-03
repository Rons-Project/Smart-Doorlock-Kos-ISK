import csv
import msvcrt
import os
import re
import time
from datetime import datetime

import serial

PORT = "COM29"
OUTPUT_NAME = "Gateway Test"  # nama file CSV, tanpa .csv
OUTPUT_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), OUTPUT_NAME + ".csv")
RSSI_PATTERN = re.compile(r"RSSI (-?\d+)")


def esc_pressed():
    return msvcrt.kbhit() and msvcrt.getch() == b"\x1b"


def open_port():
    while True:
        try:
            ser = serial.Serial()
            ser.port = PORT
            ser.baudrate = 115200
            ser.timeout = 0.2
            ser.dtr = False
            ser.rts = False
            ser.open()
            return ser
        except serial.SerialException:
            end = time.time() + 0.5
            while time.time() < end:
                if esc_pressed():
                    return None
                time.sleep(0.05)


with open(OUTPUT_FILE, "w", newline="") as f:
    writer = csv.writer(f)
    writer.writerow(["timestamp", "rssi", "activity_gateway"])
    print("Tekan Esc untuk berhenti.")

    while True:
        print(f"Menunggu Gateway di {PORT}...")
        ser = open_port()
        if ser is None:
            break
        print(f"Gateway di {PORT} tersambung")

        try:
            while not esc_pressed():
                line = ser.readline().decode(errors="ignore").strip()
                if not line:
                    continue

                timestamp = datetime.now().isoformat(timespec="milliseconds")
                rssi = RSSI_PATTERN.search(line)
                writer.writerow([timestamp, rssi.group(1) if rssi else "", line])
                f.flush()
                print(timestamp, line)
            ser.close()
            break
        except serial.SerialException:
            ser.close()
            print("Gateway terputus")
