"""CC0 화염 아틀라스를 보존하고 주기성 fBm·좌표 왜곡·세포 경계 마스크를 굽는다.

프로젝트 기본 텍스처를 생성하는 오프라인 도구다. Unreal이나 런타임 패키지 의존성은 없다.
"""
import argparse
import hashlib
import io
import json
from pathlib import Path
import zipfile

import numpy as np
from PIL import Image, ImageDraw


def perlin(x, y, cells, seed):
    """격자 인덱스를 감아 임의 좌표에서도 정확히 주기 1을 유지한다."""
    angles = np.random.default_rng(seed).uniform(0, np.pi * 2, (cells, cells))
    gx, gy = np.cos(angles), np.sin(angles)
    px, py = x * cells, y * cells
    ix, iy = np.floor(px).astype(int), np.floor(py).astype(int)
    fx, fy = px - ix, py - iy
    u = fx * fx * fx * (fx * (fx * 6 - 15) + 10)
    v = fy * fy * fy * (fy * (fy * 6 - 15) + 10)

    def dot(dx, dy):
        return gx[(iy + dy) % cells, (ix + dx) % cells] * (fx - dx) + \
            gy[(iy + dy) % cells, (ix + dx) % cells] * (fy - dy)

    a, b, c, d = dot(0, 0), dot(1, 0), dot(0, 1), dot(1, 1)
    return (a * (1 - u) + b * u) * (1 - v) + (c * (1 - u) + d * u) * v


def fbm(x, y, cells, seed, octaves=4):
    result = np.zeros_like(x)
    amplitude = 1
    total = 0
    for octave in range(octaves):
        result += amplitude * perlin(x, y, cells * (2 ** octave), seed + octave * 71)
        total += amplitude
        amplitude *= 0.5
    return result / total


def normalize(value):
    low, high = np.quantile(value, [0.005, 0.995])
    return np.clip((value - low) / max(high - low, 0.00001), 0, 1)


def cracks(x, y, cells=11):
    """거리 1·2위의 차이에서 뒤틀린 세포 경계를 추출한다."""
    rng = np.random.default_rng(1907)
    points = rng.uniform(0.15, 0.85, (cells, cells, 2))
    px, py = x * cells, y * cells
    ix, iy = np.floor(px).astype(int), np.floor(py).astype(int)
    fx, fy = px - ix, py - iy
    distances = []
    for dy in [-1, 0, 1]:
        for dx in [-1, 0, 1]:
            point = points[(iy + dy) % cells, (ix + dx) % cells]
            distances.append((dx + point[..., 0] - fx) ** 2 + (dy + point[..., 1] - fy) ** 2)
    nearest = np.partition(np.stack(distances), 1, axis=0)[:2]
    gap = np.sqrt(nearest[1]) - np.sqrt(nearest[0])
    return np.exp(-gap * 28)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--flame-archive', type=Path, required=True)
    parser.add_argument('--output', type=Path, default=Path(__file__).resolve().parents[1] / 'SourceArt/Fire')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(args.flame_archive) as archive:
        flame = Image.open(io.BytesIO(archive.read('Flame02_16x4.tga'))).convert('RGBA')
    flame.save(args.output / 'T_Flame02_16x4.png')
    assert flame.width % 16 == 0 and flame.height % 4 == 0
    cell_w, cell_h = flame.width // 16, flame.height // 4
    preview = Image.new('RGB', (8 * cell_w, 2 * cell_h), '#151b20')
    for index, frame in enumerate(range(0, 64, 4)):
        tile = flame.crop(((frame % 16) * cell_w, (frame // 16) * cell_h,
                           (frame % 16 + 1) * cell_w, (frame // 16 + 1) * cell_h))
        preview.paste(tile, ((index % 8) * cell_w, (index // 8) * cell_h), tile)
    preview.save(args.output / 'Flame02-contact.png')

    size = 512
    y, x = np.mgrid[0:size, 0:size].astype(float) / size
    wx = fbm(x, y, 3, 61, 3)
    wy = fbm(x, y, 3, 503, 3)
    warped_x, warped_y = x + wx * 0.35, y + wy * 0.35
    coarse = normalize(fbm(warped_x, warped_y, 4, 1701, 5))
    detail = normalize(fbm(warped_x + 0.31, warped_y - 0.19, 23, 7301, 3))
    fissures = cracks(warped_x + wx * 0.12, warped_y + wy * 0.12)
    packed = np.stack([coarse, detail, fissures], axis=-1)
    Image.fromarray(np.uint8(np.clip(packed * 255 + 0.5, 0, 255))).save(args.output / 'T_BurnNoise.png')
    labels = ['R: warped fBm / burn front', 'G: fine erosion', 'B: distorted cell cracks']
    sheet = Image.new('RGB', (size * 3, size + 30), '#151b20')
    draw = ImageDraw.Draw(sheet)
    for index, (data, label) in enumerate(zip([coarse, detail, fissures], labels)):
        sheet.paste(Image.fromarray(np.uint8(data * 255)).convert('RGB'), (size * index, 30))
        draw.text((size * index + 12, 8), label, fill='white')
    sheet.save(args.output / 'BurnNoise-channels.png')
    # 주기성은 가장자리 복제 대신 함수 자체의 좌표 감기로 보장한다.
    probe = np.linspace(0, 1, 71)
    assert np.max(np.abs(fbm(probe, probe * 0, 4, 1701) - fbm(probe, probe * 0 + 1, 4, 1701))) < 1e-10
    report = {'flame_source': 'https://unity.com/blog/engine-platform/free-vfx-image-sequences-flipbooks',
              'author': 'Thomas ICHE / Unity Labs Paris', 'license': 'CC0-1.0',
              'download': 'https://unity3d.com/files/labs/downloads/vfx/assets01/Flame02/Flame02-flipbooks.zip',
              'archive_sha256': hashlib.sha256(args.flame_archive.read_bytes()).hexdigest(),
              'flame_dimensions': list(flame.size), 'flame_grid': [16, 4], 'frame_count': 64,
              'noise_dimensions': [size, size], 'noise_seed': [1701, 7301, 1907],
              'noise_channels': labels, 'noise_srgb': False,
              'references': ['https://perlin-numpy.readthedocs.io/latest/api.html',
                             'https://dev.epicgames.com/documentation/en-us/unreal-engine/utility-material-expressions-in-unreal-engine']}
    (args.output / 'Sources.json').write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf-8')
    print(json.dumps(report, ensure_ascii=False))


if __name__ == '__main__':
    main()
