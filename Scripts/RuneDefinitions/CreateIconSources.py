"""테스트용 기하 아이콘 원본. 표준 Python만 사용한다."""
from pathlib import Path
import math
import struct
import zlib

folder = Path(__file__).parent / 'Icons'
folder.mkdir(exist_ok=True)

def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

for name, beam in [('T_RunePressure', False), ('T_RuneJet', True)]:
    scan = bytearray()
    for y in range(128):
        scan.append(0)
        for x in range(128):
            color = (0, 0, 0, 0)
            dx, dy = abs(x - 64), abs(y - 64)
            if dx < 55 and dy + dx * 0.577 < 64:
                color = (225, 205, 145, 255) if dx > 50 or dy + dx * 0.577 > 58 else (20, 58, 72, 255)
            if beam:
                for cy in [44, 64, 84]:
                    if 30 <= x <= 96 and abs(y - (cy - (x - 30) * 0.17)) < 3.5:
                        color = (106, 220, 255, 255)
            elif ((x - 64) ** 2 / 625 + (y - 68) ** 2 / 784 < 1 or
                  (24 <= y <= 65 and abs(x - 64) < (y - 24) * 0.61)):
                color = (106, 220, 255, 255)
                if (x - 55) ** 2 / 16 + (y - 67) ** 2 / 49 < 1:
                    color = (220, 255, 255, 255)
            scan.extend(color)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 128, 128, 8, 6, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(scan)) + chunk(b'IEND', b'')
    (folder / (name + '.png')).write_bytes(png)
