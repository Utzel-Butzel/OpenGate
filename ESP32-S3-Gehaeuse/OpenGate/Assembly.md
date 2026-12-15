# OpenGate enclosure assembly

This enclosure fits an ESP32-S3 board with two USB-C ports. The base measures **69.1 × 36.0 × 18.6 mm** on the outside.

Before printing, compare your board dimensions and the length of the pins below the PCB with the model. The design assumes the pins extend **8.45 mm** below the board.

![OpenGate enclosure with the clear acrylic lid fitted](Renderings/01-Gesamtansicht.png)

## Design files

| File | Contents |
| --- | --- |
| [OpenGate.f3d](OpenGate.f3d) | Editable Autodesk Fusion model with a reference board |
| [OpenGate.step](OpenGate.step) | Base and lid |
| [Unterschale.stl](Unterschale.stl) | Printable base in millimetres |
| [OpenGate-Acryldeckel-2mm.dxf](OpenGate-Acryldeckel-2mm.dxf) | Cutting and engraving paths for the acrylic lid |

In Fusion, the `ESP32-S3 – Platinenreferenz` component shows the intended board position and the outer dimensions that determine the fit. Click the eye icon in the Fusion Browser to hide it.

## Print the base and fit the board

1. Print the base in matte black filament with the flat underside on the print bed.
2. Place the board on the four pads along the two support rails. Face the USB-C ports towards the rounded front panel.
3. Check the pin clearance through the two **5.2 mm** wide slots on the underside. The pads sit **10.0 mm** above the bottom of the base. With the specified pin length, the tips sit **1.55 mm** above the bottom plane. The slots keep the pins accessible from below.

<p>
  <img src="Renderings/02-Platine.png" width="49%" alt="Board seated in the base with the USB-C ports facing the front panel">
  <img src="Renderings/03-Unterseite.png" width="49%" alt="Two slots on the underside expose the rows of pins">
</p>

## Cut and engrave the lid

Use **2.0 mm** clear acrylic. The finished lid measures **66.50 × 31.80 mm**. The DXF gives finished dimensions, so compensate for the laser kerf in your cutting software.

| DXF layer | Operation |
| --- | --- |
| `SCHNITT` | Cut the outer profile and the two button openings. |
| `GRAVUR` | Engrave the OpenGate lettering on the top face to the modelled depth of **0.12 mm**. Use a filled engraving inside the closed outlines and leave the holes in the letters clear. |

## Fit the lid

Press the lid straight into the smooth recess. To remove it, lift it at the small notch on the antenna end.

The recess widens from **31.74 mm** at the ledge to **31.99 mm** at the top, with a **3°** taper on each long side. The lid is **0.06 mm** wider than the recess at the ledge in total. The press fit has been checked in CAD. Test the first assembly to see how firmly the lid holds, as print tolerances and laser kerf affect the fit.
