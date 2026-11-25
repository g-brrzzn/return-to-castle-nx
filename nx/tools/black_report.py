"""Share of pure-black pixels in each screenshot of a run (nx/test/blackcheck).

    python nx/tools/black_report.py <screenshots folder> [<another run's folder> ...]

Prints one column per folder: missing geometry shows as large black areas.
Needs Pillow.
"""
import os
import sys

from PIL import Image


def black_share(path):
    im = Image.open(path).convert('L')
    px = im.getdata()
    return sum(1 for v in px if v < 6) / len(px)


def main():
    folders = sys.argv[1:]
    shots = [sorted(f for f in os.listdir(d) if f.lower().endswith(('.jpg', '.tga', '.png'))) for d in folders]
    print('shot  ' + '  '.join('%-14s' % os.path.basename(os.path.normpath(d))[:14] for d in folders))
    for i in range(max(len(s) for s in shots)):
        cells = []
        for d, s in zip(folders, shots):
            cells.append('%5.1f %%        ' % (100 * black_share(os.path.join(d, s[i]))) if i < len(s) else '      -        ')
        print('%4d  %s' % (i, '  '.join(cells)))


if __name__ == '__main__':
    main()
