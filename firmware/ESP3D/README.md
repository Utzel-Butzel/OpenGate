# ESP3D Gate profiles

These profiles run [ESP3D v3.1.3](https://github.com/luc-github/ESP3D/tree/b85dc1cce0f87894e524c96f3685fcba48006e67) by Luc Lebossé and contributors on an ESP32-S3 daughterboard. The local PlatformIO library archive contains the upstream `esp3d/src/` tree, sample configuration and license, plus a library manifest. The build force-includes OpenGate's UART and network configuration. Each Gate selects its target firmware in its own PlatformIO environment.

The three `data/index.html.gz` files come from [ESP3D-WEBUI v3.1.0](https://github.com/luc-github/ESP3D-WEBUI/tree/b6f501c3f91399440ead562d3ce9ce10f9ae5559). The upstream distributions are `dist/Printer3D/Marlin`, `dist/CNC/GRBL` and `dist/SandTable/GRBL`. The [WebUI source archive](https://github.com/luc-github/ESP3D-WEBUI/archive/b6f501c3f91399440ead562d3ce9ce10f9ae5559.zip) includes the build scripts. ESP3D and its WebUI are distributed under their upstream license notices. The WebSocket transport uses Markus Sattler's [arduinoWebSockets v2.6.1](https://github.com/Links2004/arduinoWebSockets/tree/2.6.1).

From the repository root, run `npm run firmware -- esp3d-3d-printer esp3d-cnc esp3d-sand-table`. From an extracted Gate source download, run `pio run` and `pio run -t buildfs` inside the Gate directory to rebuild the application and LittleFS image.
