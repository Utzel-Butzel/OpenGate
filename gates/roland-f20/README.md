# Roland F-20 wireless MIDI

The USB keyboard transport, Roland vendor fallback, BLE MIDI codec, RTP session and provisioning logic derive from Piano BLE Bridge by Saulo Veríssimo and Liam Jones. The upstream USB implementation also credits touchgadget and enudenki. OpenGate targets a headless DevKitC-1 with externally powered USB, uses the Arduino 2.x BLE subscription API, and routes short messages between the piano and wireless clients. The MIT notice and upstream acknowledgements accompany this source. [Original transports at b4b3488](https://github.com/guitarbeat/esp32-midi-bridge/tree/b4b348881d60d21bdff750b062c752ff369ce1dc/firmware/bridge-s3/src) · [F-20 USB diagnostics](https://github.com/guitarbeat/esp32-midi-bridge/blob/b4b348881d60d21bdff750b062c752ff369ce1dc/docs/solutions/integration-issues/roland-f20-usb-midi-diagnostics.md)

The build pins AppleMIDI 3.3.0 by lathoub (Beerware) and Arduino MIDI Library 5.0.2 by François Best and contributors (MIT). Their notices are in the licenses directory. [AppleMIDI](https://github.com/lathoub/Arduino-AppleMIDI-Library) · [Arduino MIDI Library](https://github.com/FortySevenEffects/arduino_midi_library)

Build with PlatformIO using the supplied platformio.ini. The setup and hardware test plan are in gate.json.
