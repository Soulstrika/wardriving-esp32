# Wardriver ESP32

Wardriving tool: ESP32 scans WiFi networks and sends results via BLE to a web app
running on your phone. The phone adds GPS coordinates and plots everything on a live map.

## Architecture

```
ESP32 (WiFi scan) --BLE--> Phone browser (GPS + map + export)
```

## ESP32 Firmware

PlatformIO project in `esp32-firmware/`.

```bash
cd esp32-firmware
pio run -t upload
```

The ESP32 advertises as `WardriverESP32` over BLE. When a client connects and
sends a start command, it scans WiFi every 5 seconds and notifies each AP found.

### BLE Protocol

- **Service**: `ward0001-...`
- **Scan results** (notify): packet type 0x01 = AP data (BSSID, RSSI, channel, auth, SSID), 0x02 = scan complete
- **Control** (write): 0x01 = start scanning, 0x00 = stop
- **Status** (notify/read): text status ("scanning", "idle")

## Web App

Single HTML file in `webapp/`. Needs HTTPS for Web Bluetooth + Geolocation.

### Quick serve (local testing)

```bash
npx serve webapp
# or
python -m http.server 8080 -d webapp
```

For BLE on Android, needs HTTPS. Options:
- GitHub Pages (push webapp/ to gh-pages branch)
- `npx local-ssl-proxy --source 8443 --target 8080`
- Chrome flag `chrome://flags/#unsafely-treat-insecure-origin-as-secure`

### Features

- Connect to ESP32 via Web Bluetooth
- Live GPS tracking with Leaflet + CartoDB dark tiles
- Color-coded markers by auth type (OPEN=red, WEP=yellow, WPA=green, WPA2=cyan, WPA3=purple)
- Marker size by signal strength
- AP list panel sorted by RSSI
- Export to WiGLE-compatible CSV
- Stats: total hits, unique APs, open networks, scan count

## Export

The CSV follows WiGLE format and can be uploaded to wigle.net or opened in QGIS/Google Earth.
