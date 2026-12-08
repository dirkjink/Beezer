# Beezer's icons as SVG

The 47 icons from [`beezer/data/icons/iom`](../iom) (Beezer's Icon-O-Matic files, BSD-3-Clause like
Beezer), converted with `iom2svg.py` from the SVG conversion of Haiku's icons
(`haiku-icons-svg/tools`, needs `numpy` and `shapely`):

```sh
python3 iom2svg.py beezer/data/icons/iom beezer/data/icons/beezer
```

The converter follows Haiku's icon library (`src/libs/icon`), also for the levels of detail (as
CSS media queries in the SVG, which NewGUI evaluates for the drawn size) and for blending in
linear light (`color-interpolation="linearRGB"`, as NewGUI's icon renderer always does).

When an icon in `beezer/data/icons/iom` changes, it is regenerated here; the SVGs are not edited by
hand.
