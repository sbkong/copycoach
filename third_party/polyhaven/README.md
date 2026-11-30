# Poly Haven wood textures (CC0)

`app/ui/wood/{ebony,rosewood,maple}.png` are grain maps made from these Poly Haven textures (author Jenelle van
Heerden, published under CC0 1.0 Universal, https://polyhaven.com/license):

| file | source | strip |
|---|---|---|
| `ebony.png` | https://polyhaven.com/a/flamed_black_veneer (`flamed_black_veneer_diff_2k.jpg`) | rows 700..1020 |
| `rosewood.png` | https://polyhaven.com/a/rosewood_veneer_02 (`rosewood_veneer_02_diff_2k.jpg`) | rows 760..1080 |
| `maple.png` | https://polyhaven.com/a/white_maple_veneer (`white_maple_veneer_diff_2k.jpg`) | rows 900..1220 |

Each map keeps only the luminance detail of the photo (high-pass, Gaussian radius 48 px at 2048 px, scaled so the
99.5th percentile of |detail| is full range, 128 = flat), resized to 1536 x 240, then a 0.8 px Gaussian blur (the
first, sharper maps read as too much on screen; user 2026-11-30). The colour is applied at run time from
the material tokens (`docs/ui/tokens/fretboard_materials.json`). Downloaded and converted 2026-11-30.

CC0 1.0 Universal: https://creativecommons.org/publicdomain/zero/1.0/legalcode
