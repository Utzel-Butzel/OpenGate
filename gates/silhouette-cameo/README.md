# Silhouette Cameo LAN Plotter

## Identify the workshop plotter

The [Rosenwerk inventory photo](https://media.konglomerat.org/t/resources/0ab88b51-9be0-4717-a3fe-294a780d53b3/migrated/e174baa4a96e15a9-2b971c0c-4f60-4a1b-ae8e-71e591f95ddf-IMG_1169.jpeg.jpg) shows a white cutter with a full-width closed lid, a centered wordmark and a recessed front tray that match the [Cameo 3 product photograph](https://www.hobbyplotter.de/produkte/schneideplotter/silhouette/silhouette-cameo-3/). The [inventory entry](https://digital.konglomerat.org/resources/silhouette-cameo-schneideplotter) says “Cameo”. Confirm the visual identification on the Gate's `/model` page or with `lsusb -d 0b4d:112f` on Linux. The open-source driver records the Cameo 3 as USB Full-Speed, interface zero, bulk OUT 0x01 and bulk IN 0x82. [Driver and USB descriptor capture](https://github.com/fablabnbg/inkscape-silhouette/blob/db2bb2496e73c016fe22b17896f50b51a226960a/test/umockdev/cameo3.umockdev)

## First pen plot

1. Flash the Gate on an ESP32-S3-DevKitC-1 through USB-to-UART. Connect the powered Cameo to the native USB host port with a powered host adapter and data cable.
2. Join `OpenGate-Cameo` with password `opengate-local`. Open `http://192.168.4.1/model`. For the prepared sample, confirm **Silhouette Cameo 3 (USB 0b4d:112f)**. Use the network page to join the workshop's 2.4 GHz Wi-Fi and copy the Gate hostname.
3. Put a sketch pen in holder 1 and load paper on a 12 × 12 inch mat. Download `cameo3-pen-square.cut` from the Gate page. It draws a 10 mm square starting 15 mm from each origin axis. The export selects speed 2, pressure 1 and returns to the start.
4. On a CUPS 2.x system with RAW queues enabled, replace HOST with the Gate hostname or its IP address. Create the queue once using an account with printer administration permission. Send one job from the download directory.

```sh
lpadmin -p Cameo -E -v 'socket://HOST:9100/?waiteof=false' -m raw
lp -d Cameo -o raw cameo3-pen-square.cut
```

To send the same job directly from the Gate access point on macOS, use `nc -w 2 192.168.4.1 9100 < cameo3-pen-square.cut`. Measure the square after the head stops. A completed queue entry means the network transfer ended. Verify the drawing at the plotter.

## Prepare a design in Inkscape

Install [inkscape-silhouette](https://github.com/fablabnbg/inkscape-silhouette/tree/db2bb2496e73c016fe22b17896f50b51a226960a). Open an SVG containing paths. Choose **Extensions → Export → Send to Silhouette** and select the tool, mat, speed and pressure. In **Log and Dump**, turn on **Dry Run**, select the model shown by the Gate, set **Transcribe cutter commands to file** to a new `.cut` file and leave **Include cutter queries** and **Append** off. Send that file through the queue. The queue accepts device commands. Convert any PDF artwork to vector paths first.

This prototype sends short single-pass jobs. The RAW connection has no live GPGL return channel. Optical registration and buffer-ready polling for long jobs require the driver's bidirectional USB connection. Inkcut also lists Cameo printer support, but its explicit GPGL profile in the driver manifest is for the Cameo 4. The Cameo 3 sample here was generated with inkscape-silhouette. [Inkcut device profiles](https://github.com/inkcut/inkcut/blob/master/inkcut/device/drivers/manifest.enaml)

## Reproduce the pen test file

To reproduce the supplied job with the pinned extension and its Python dependencies, run the following in the extension directory with the sample SVG from the Gate page.

```sh
python3 sendto_silhouette.py --dry_run=True --force_hardware=Silhouette_Cameo3 \
  --tool=pen --media=113 --speed=2 --pressure=1 --cuttingmat=cameo_12x12 \
  --overcut=0 --endposition=start --preview=False --inc_queries=False \
  --cmdfile=cameo3-pen-square.cut cameo-pen-square.svg
```

## Verification

The ESP32-S3 firmware build and the OpenGate catalog check passed. The example produced a 149-byte job. The macOS CUPS socket backend delivered those bytes intact to a local TCP receiver. The same export and transport check passed for all eleven model IDs in the firmware table. USB identification and drawing on the workshop machine still require a physical test.
