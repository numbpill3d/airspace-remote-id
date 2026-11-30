# AIRSPACE // passive Remote ID field display

![AIRSPACE map view](docs/map-view.png)
![AIRSPACE track detail](docs/detail-view.png)

AIRSPACE is a passive, local-first Remote ID visualizer for the LilyGO T-Dongle-S3. It listens for compliant BLE service-data and Wi-Fi beacon Remote ID frames, keeps a source-keyed in-memory track table, renders a relative airspace map with recent movement trails, and emits one CSV row per live track per second over USB serial.

The 160×80 display alternates every seven seconds between the map and track-detail views. The button toggles views immediately. The APA102 status LED flashes police-light red/blue while valid Remote ID messages are arriving.

The receiver does not associate with Wi-Fi, transmit probe/deauth traffic, or use an account/cloud service. GPS coordinates are shown only when a valid Remote ID location message is received. The map origin is the first valid aircraft position heard after boot; it is a relative view, not a survey-grade property map. Position accuracy is limited by the aircraft’s broadcast data and receiver conditions; RSSI is a signal-strength indicator, not a range measurement.

## Build and flash

```bash
pio run
pio run -t upload
```

Prebuilt factory images are published in [GitHub Releases](https://github.com/numbpill3d/airspace-remote-id/releases). The `*-factory.bin` image is a single combined image containing the bootloader, partition table, and firmware:

```bash
esptool --chip esp32s3 write-flash 0x0 airspace-remote-id-tdongle-s3-v0.1.0-factory.bin
```

Use the factory image for a blank device or a full reinstall. It erases the application flash contents, so save any needed serial logs first.

The board is configured as a 16 MB ESP32-S3 and uses the LilyGO T-Dongle-S3 display pin map.

USB serial at 115200:

```text
RID,ms,basic_id,lat,lon,alt_m,speed_mps,heading,operator_lat,operator_lon,rssi
```

The T-Dongle has no mass-storage logger, so capture the CSV on the host if durable history is wanted.

## Data output

USB serial runs at 115200 baud:

```text
RID,ms,basic_id,lat,lon,alt_m,speed_mps,heading,operator_lat,operator_lon,rssi
```

The screenshot values are illustrative UI previews, not a recorded flight.

## License

MIT. See [LICENSE](LICENSE).
