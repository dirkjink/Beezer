# Beezers Icons als SVG

Die 47 Icons aus [`beezer/data/icons/iom`](../iom) (Icon-O-Matic-Dateien von Beezer, BSD-3-Clause wie
Beezer), konvertiert mit `iom2svg.py` aus der SVG-Umsetzung von Haikus Icons
(`haiku-icons-svg/tools`, braucht `numpy` und `shapely`):

```sh
python3 iom2svg.py beezer/data/icons/iom beezer/data/icons/beezer
```

Der Konverter folgt Haikus Icon-Bibliothek (`src/libs/icon`), auch bei den Detailstufen (als
CSS-Media-Queries im SVG, die NewGUI für die gezeichnete Größe auswertet) und beim Blenden in
linearem Licht (`color-interpolation="linearRGB"`, wie NewGUIs Icon-Renderer es immer tut).

Wird ein Icon in `beezer/data/icons/iom` geändert, wird es hier neu erzeugt; die SVGs werden nicht von Hand
bearbeitet.
