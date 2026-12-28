"""Draw src/app.ico and src/app-off.ico (needs Pillow). Run from the repo root."""
from PIL import Image, ImageDraw

SIZES = [16, 20, 24, 32, 48, 64, 256]


def draw(size, background):
    s = size * 8 / 16  # supersampled units on a 16x16 grid
    image = Image.new("RGBA", (size * 8, size * 8), (0, 0, 0, 0))
    d = ImageDraw.Draw(image)

    def box(x0, y0, x1, y1, radius, color):
        d.rounded_rectangle([x0 * s, y0 * s, x1 * s - 1, y1 * s - 1], radius * s, fill=color)

    box(0, 0, 16, 16, 3.5, background)
    box(6, 2, 10, 4, 0.5, "white")          # terminal
    box(4, 3, 12, 14, 1.5, "white")         # case
    box(5, 4, 11, 7, 0.5, background)       # the part that is never charged
    return image.resize((size, size), Image.LANCZOS)


for path, background in (("src/app.ico", "#15803d"), ("src/app-off.ico", "#6b7280")):
    images = [draw(size, background) for size in SIZES]
    images[-1].save(path, sizes=[(n, n) for n in SIZES], append_images=images[:-1])
