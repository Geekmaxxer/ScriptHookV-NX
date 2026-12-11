"""Generate an original RGBA instrument skin with the Python standard library."""
import argparse
import struct
import zlib
from pathlib import Path


def png(path, width, height, pixel):
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data))

    rows = bytearray()
    for y in range(height):
        rows.append(0)
        for x in range(width):
            rows.extend(pixel(x, y))
    header = struct.pack('>2I5B', width, height, 8, 6, 0, 0, 0)
    with path.open('xb') as output:
        output.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) +
                     chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))


CLEAR = (0, 0, 0, 0)
ACCENT = (90, 245, 212, 255)


def panel(x, y):
    dx, dy = max(12 - x, x - 307, 0), max(12 - y, y - 99, 0)
    if dx * dx + dy * dy > 144:
        return CLEAR
    if x < 6 or (194 <= x <= 195 and 25 <= y < 87):
        return ACCENT
    return (10, 18, 30, 222)


def digit(active):
    def pixel(x, y):
        # Six-pixel chamfered segments, numbered clockwise from the top.
        for index, cy in ((0, 5), (3, 74), (6, 40)):
            if index in active and max(abs(y - cy), abs(x - 23.5) + abs(y - cy) - 12) <= 4:
                return (240, 250, 255, 255)
        for index, cx, cy in ((1, 42, 22), (2, 42, 57), (4, 5, 57), (5, 5, 22)):
            if index in active and max(abs(x - cx), abs(y - cy) + abs(x - cx) - 11) <= 4:
                return (240, 250, 255, 255)
        return CLEAR
    return pixel


def label(text):
    glyphs = {
        'K': (17, 18, 20, 24, 20, 18, 17),
        'M': (17, 27, 21, 21, 17, 17, 17),
        'H': (17, 17, 17, 31, 17, 17, 17),
        'P': (30, 17, 17, 30, 16, 16, 16),
        '/': (1, 2, 2, 4, 8, 8, 16),
    }

    def pixel(x, y):
        index, col = divmod(x // 4, 6)
        if col < 5 and glyphs[text[index]][y // 4] & (16 >> col):
            return ACCENT
        return CLEAR
    return pixel


def create(directory):
    directory.mkdir(parents=True, exist_ok=False)
    png(directory / 'panel.png', 320, 112, panel)
    for number, active in enumerate(('012345', '12', '01643', '01623', '5612',
                                     '05623', '056234', '012', '0123456', '012356')):
        png(directory / f'{number}.png', 48, 80, digit({int(i) for i in active}))
    for name, text in (('kmh', 'KM/H'), ('mph', 'MPH')):
        png(directory / f'{name}.png', (len(text) * 6 - 1) * 4, 28, label(text))
    (directory / 'layout.ini').write_text('[display]\nvehicle_only=false\nmiles=false\n', encoding='ascii')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True, help='New skin directory')
    create(parser.parse_args().output)
