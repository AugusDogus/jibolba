"""Generate the seamless relief layers used by the surface painter.

Only 'paint' needs NumPy and Pillow. Normal builds use the small archive, via
'embed'. Each channel is centred about 128 to preserve the base colour.
"""
import argparse
import math
from pathlib import Path
import zlib

SIDE = 256
TILES = ('grass', 'stone', 'bark', 'earth', 'snow', 'ripple', 'linen', 'leaves',
         'plume', 'pearl', 'scales', 'rope')


def paint(path, preview):
    import numpy as np
    from PIL import Image, ImageDraw

    rng = np.random.default_rng(2058)
    y, x = np.mgrid[:SIDE, :SIDE]

    def noise(nx, ny=None):
        ny = ny or nx
        grid = rng.standard_normal((ny, nx))
        px, py = (x * nx) // SIDE, (y * ny) // SIDE
        u, v = x * nx / SIDE - px, y * ny / SIDE - py
        u, v = u*u*(3-2*u), v*v*(3-2*v)
        top = grid[py, px]*(1-u) + grid[py, (px+1) % nx]*u
        bot = grid[(py+1) % ny, px]*(1-u) + grid[(py+1) % ny, (px+1) % nx]*u
        return top*(1-v) + bot*v

    def bevel(z):
        return z - np.roll(z, (-1, -1), axis=(0, 1))

    # The gap between the two nearest neighbours gives a seam between plates.
    def cells(count, warp, stretch):
        u = (x + warp*(noise(4) + 0.26*noise(16))) * (count/SIDE)
        v = (y + warp*(noise(4) + 0.26*noise(16))) * (count/SIDE)
        jitter = rng.uniform(0.08, 0.92, (2, count, count))
        distances = []
        for i in (-1, 0, 1):
            for j in (-1, 0, 1):
                px, py = np.floor(u).astype(int) + i, np.floor(v).astype(int) + j
                dx, dy = jitter[:, py % count, px % count]
                distances.append((px+dx-u)**2 + stretch*(py+dy-v)**2)
        a, b = np.sqrt(np.partition(distances, 1, axis=0)[:2])
        return a, b-a

    # Paint tapered, double-sided strokes along a swirling grain. Colour the
    # inside edge lighter. Ink at each root casts a narrow shadow.
    def strokes(count, size, width, bias):
        canvas = Image.new('L', (SIDE*2, SIDE*2), 128)
        draw = ImageDraw.Draw(canvas)
        wind = noise(5) * 1.4
        for _ in range(count):
            cx, cy = rng.uniform(0, SIDE, 2)
            angle = wind[int(cy), int(cx)] + rng.normal(bias, 0.52)
            dx, dy = math.cos(angle), math.sin(angle)
            length = size * rng.uniform(0.52, 1.35)
            w = width * rng.uniform(0.5, 1.3)
            lean = rng.uniform(-1.1, 1.1)*w
            tint = int(rng.uniform(86, 171))
            for offx in (0, SIDE if cx < size*2 else -SIDE):
                for offy in (0, SIDE if cy < size*2 else -SIDE):
                    if not -size*2 < cx+offx < SIDE+size*2 or not -size*2 < cy+offy < SIDE+size*2:
                        continue

                    def at(t, a):
                        a = a*w + 4*t*(1-t)*lean
                        return (int(2*(cx+offx+dx*t*length-a*dy)), int(2*(cy+offy+dy*t*length+a*dx)))

                    draw.polygon([at(0, 0), at(0.35, 0.84), at(1, 0), at(0.44, -0.69)], max(0, tint-41))
                    draw.polygon([at(0.12, -0.1), at(0.5, -0.73), at(1, 0), at(0.48, 0.06)], tint+38)
                    draw.line([at(0.35, 0), at(0.70, 0.09), at(1, 0)], tint+64)
        return np.asarray(canvas.resize((SIDE, SIDE), Image.Resampling.LANCZOS), float) - 128

    fine = noise(150)
    grass = strokes(1600, 10, 2.6, -1.4) + strokes(420, 16, 2.4, -1.45)*0.65 + noise(25)*14
    leaves = strokes(480, 18, 5.5, -0.7) + noise(35)*9
    plate, seam = cells(6, 9, 0.5)
    ridges = np.exp(-seam*26)
    stone = (noise(9)*18 + noise(24)*13 + fine*9 - ridges*46 - bevel(ridges)*45
             - plate*20 + bevel(noise(55))*11)
    # Irregular curved fibres running along the log, with a few dark splits.
    fibre = 2*math.pi*(y/16 + 0.29*noise(4, 8) + 0.09*noise(12, 24))
    z = np.sin(fibre) + 0.5*np.sin(fibre*3 + noise(6)) + noise(11, 59)*0.43
    bark = z*15 + bevel(z)*21 + noise(15, 147)*9 - np.maximum(-z-0.84, 0)**2*25
    bead, rim = cells(26, 1.2, 1.3)
    gravel = np.minimum(1, rim*5)*np.maximum(0, 1-bead*1.88)
    earth = gravel*47 + bevel(gravel)*98 + noise(23)*9 + fine*12
    snow = noise(10)*13 + noise(41)*12 + fine*16 + np.maximum(0, fine-1.7)*92
    _, crest = cells(7, 13, 2.5)
    ripple = 78*np.exp(-crest*13) + 16*noise(17, 45) - 15*noise(4, 7)
    # An even number of threads must meet at each edge.
    linen = (np.sin(2*math.pi*86*x/SIDE)*22 + np.sin(2*math.pi*86*y/SIDE)*19
             + np.sin(x*math.pi/2+y*math.pi/2)*21 + fine*8)
    # Curved vanes with paired fine filaments and a lighter centre shaft.
    u = x/64 + 0.18*noise(3, 4)
    offset = np.abs(u-np.rint(u))
    arc = 2*math.pi*(y/4 + 4.3*offset + 1.26*offset**2 + noise(17, 7)*0.27)
    plume = (np.sin(arc) + 0.47*np.sin(arc*2.0 + noise(8))
             + 2.3*np.exp(-offset*38) - 0.57*offset + 0.52*noise(7, 48))
    # Waxed bubbles on the island tops, scalloped scales on the undersides.
    bead, rim = cells(15, 3.9, 0.95)
    dome = np.sqrt(np.maximum(0, 1-(bead*1.98)**2)) * np.minimum(1,5*rim)
    pearl = 1.5*dome + 3.7*bevel(dome) + 0.43*noise(28) + 0.14*fine
    u, v = x/16 + 0.39*noise(4), y/16 + 0.23*noise(4)
    scales = np.zeros_like(u)
    for i in (0, 1):
        row = np.floor(v) - i
        side = (np.remainder(u+row*0.5,1)-0.5)*2
        down = v-row
        shell = np.sqrt(np.maximum(0, 1-side**2 - 0.59*down**2))
        scales = np.where(shell > 0, shell*0.64 + down*0.46, scales)
    scales = scales + 1.8*bevel(scales) + noise(18)*0.18 + fine*0.045
    # Uneven braid and the much finer twist of each strand.
    turn = 2*math.pi*(x/16 + np.abs(np.sin(2*math.pi*y/32))*0.67 + noise(9)*0.095)
    rope = np.cos(turn) + 0.31*np.sin(turn*5) - 0.69*np.maximum(0,-np.cos(turn))**4 + 0.2*fine
    data = []
    for image in (grass, stone, bark, earth, snow, ripple, linen, leaves, plume, pearl, scales, rope):
        scaled = np.clip(128 + (image-image.mean()) * 34 / image.std(), 0, 255)
        data.append(scaled.round().astype(np.uint8))
    if preview:
        Image.fromarray(np.vstack([np.hstack(data[i:i+4]) for i in range(0, len(data), 4)])).save(preview)
    path.write_bytes(b'JBT1' + zlib.compress(np.stack(data).tobytes(), 9))


def embed(path, output):
    blob = path.read_bytes()
    pixels = zlib.decompress(blob[4:])
    if blob[:4] != b'JBT1' or len(pixels) != SIDE*SIDE*len(TILES):
        raise ValueError(f'{path} is not a set of {len(TILES)} surface tiles')
    with output.open('w', encoding='ascii') as out:
        for i, name in enumerate(TILES):
            tile = pixels[i*SIDE*SIDE:(i+1)*SIDE*SIDE]
            print(f'constexpr uint8_t k{name.title()}[{SIDE*SIDE}] = {{', file=out)
            for j in range(0, len(tile), 32):
                print(','.join(map(str, tile[j:j+32])) + ',', file=out)
            print('};', file=out)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('operation', choices=['paint', 'embed'])
    parser.add_argument('archive', type=Path)
    parser.add_argument('output', type=Path, nargs='?')
    args = parser.parse_args()
    if args.operation == 'embed' and not args.output:
        parser.error('embed needs the output .inc file')
    (paint if args.operation == 'paint' else embed)(args.archive, args.output)
