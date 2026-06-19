<div align="center">
  <h1>BLE PIR Motion Sensor</h1>
  <img src="https://github.com/H1M4W4R1/BLE-PIR-Motion-Sensor/blob/master/gh_images/img.png" alt="Device photo"/>
</div>


BLE PIR Motion Sensor is PlatformIO firmware for an M5Stack ATOM Matrix style ESP32 device. It drives a WS2812 LED matrix as a safe/unsafe signal and uses either a digital PIR sensor or an M5 STHS34PF80 TMOS sensor to detect movement during unsafe mode.

## Behavior

- Safe mode displays green.
- Unsafe mode displays red and detects movement.
- Movement during unsafe mode starts a non-blocking yellow warning blink.
- Automatic mode cycles between safe and unsafe with randomized bounded durations.
- Manual mode lets BLE select `safe` or `unsafe`.
- In manual unsafe mode, the device returns to unsafe after a warning.

The warning blink defaults to `5000 ms` and can be overridden with:

```txt
-DRG_WARNING_BLINK_TOTAL_MS=4000UL
```

## BLE

The BLE device name is:

```txt
OST-PIR
```

BLE values are ASCII strings.

### Statistics Service

UUID: `ae615001-0000-4000-8000-0f670255caf5`

| Characteristic    | UUID                                   | Access | Value                     |
|-------------------|----------------------------------------|--------|---------------------------|
| Current Sensor    | `ae615001-0001-4000-8000-0f670255caf5` | R, N   | `pir` or `tmos`           |
| Sensor Status     | `ae615001-0002-4000-8000-0f670255caf5` | R, N   | Current raw sensor value  |
| Movement Detected | `ae615001-0003-4000-8000-0f670255caf5` | R, N   | `0` or `1`                |
| Movement Count    | `ae615001-0004-4000-8000-0f670255caf5` | R, N   | Count since startup/reset |
| Service Name      | `ae615001-00ff-4000-8000-0f670255caf5` | R      | `OST-PIR Statistics`      |

### Configuration Service

UUID: `ae615002-0000-4000-8000-0f670255caf5`

| Characteristic       | UUID                                   | Access  | Value                   |
|----------------------|----------------------------------------|---------|-------------------------|
| Device Mode          | `ae615002-0001-4000-8000-0f670255caf5` | R, W    | `automatic` or `manual` |
| Min Time Safe        | `ae615002-0002-4000-8000-0f670255caf5` | R, W    | Milliseconds            |
| Max Time Safe        | `ae615002-0003-4000-8000-0f670255caf5` | R, W    | Milliseconds            |
| Min Time Unsafe      | `ae615002-0004-4000-8000-0f670255caf5` | R, W    | Milliseconds            |
| Max Time Unsafe      | `ae615002-0005-4000-8000-0f670255caf5` | R, W    | Milliseconds            |
| Current Mode         | `ae615002-0006-4000-8000-0f670255caf5` | R, W, N | `safe` or `unsafe`      |
| TMOS PIR Sensitivity | `ae615002-0007-4000-8000-0f670255caf5` | R, W    | Motion threshold        |
| Reset Movement Count | `ae615002-0008-4000-8000-0f670255caf5` | W       | Write `1`               |
| Require Sensor Reset | `ae615002-0009-4000-8000-0f670255caf5` | R, W    | `0` or `1`; default `0` |
| Service Name         | `ae615002-00ff-4000-8000-0f670255caf5` | R       | `OST-PIR Configuration` |

`Require Sensor Reset` controls manual unsafe re-arming after a warning:

- `0`: re-arm immediately after the warning finishes, even if the sensor is still high.
- `1`: wait for the sensor to return low before detecting again.

## Hardware Defaults

| Signal      | Pin     |
|-------------|---------|
| WS2812 data | GPIO 27 |
| Digital PIR | GPIO 32 |
| Grove SDA   | GPIO 26 |
| Grove SCL   | GPIO 32 |

## Build

Install PlatformIO, then run:

```sh
pio run
```

Upload with:

```sh
pio run --target upload
```

Monitor serial output at `115200` baud:

```sh
pio device monitor
```

## License

This project is released under the WTFPL. See [LICENSE.md](LICENSE.md).
