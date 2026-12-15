# OpenGate licensing

You may redistribute and modify OpenGate’s original software under the [GNU General Public License](LICENSE) as published by the Free Software Foundation, either version 3 or, at your option, any later version (`GPL-3.0-or-later`). The software comes without warranty.

This covers OpenGate’s own website, Gate Studio, developer tools, shared firmware and device-specific code. Third-party components retain their own licenses. Preserve source headers, `LICENSE` and `NOTICE` files and the contents of `licenses/` directories. This grant covers software only and does not grant rights to logos, photographs or enclosure designs.

## Gate releases

Check the licenses of all components linked into a firmware image before distributing it. The terms of the combined image can be narrower than those of OpenGate’s own code.

| Component | Release considerations |
| --- | --- |
| NIBE F-series | The openHAB files `NibeGw.cpp` and `NibeGw.h` carry EPL-2.0 notices. The bundled license contains the [Exhibit A](https://www.eclipse.org/org/documents/epl-2.0/EPL-2.0.html#exhibit-a) template but no grant of a GPL secondary license. Resolve this before distributing a new image that links these files with GPL-covered OpenGate code. |
| BenQ ScreenBar Halo | The ESPBoards component is `GPL-3.0-only`. Use GPL version 3 for the combined work. |
| AirUSB and ESP3D | Retain their GPLv3 notices, including the ESP3D WebUI license. Check the upstream terms before offering any later version. |
| SML meter | The SML parser is `LGPL-2.1-only`. Include its source and the files needed to rebuild with a modified parser. |
| Roland F-20 | The AppleMIDI dependency has a separate Beerware notice. Review its wording before redistributing a combined image. |

For GPL-covered binaries, provide the corresponding source for the exact build, including required build scripts and dependencies. Check precompiled SDK libraries separately. A source ZIP alone does not establish that all required source is available.

Previously published firmware images and source archives retain their original notices. This document grants no linking exceptions.
