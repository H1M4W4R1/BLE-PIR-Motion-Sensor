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

This firmware uses BLECommand: one service with three ASCII characteristics. The custom Statistics and Configuration services are removed.

| Endpoint | UUID | Properties | Purpose |
|---|---|---|---|
| TX | `40300002-0023-4bd4-bbd5-a6920e4c5653` | Write, Write Without Response | Commands sent to the device |
| RX | `40300003-0023-4bd4-bbd5-a6920e4c5653` | Read, Notify | Command replies |
| NX | `40300004-0023-4bd4-bbd5-a6920e4c5653` | Notify | Changed live statistics |

Service UUID: `40300001-0023-4bd4-bbd5-a6920e4c5653`

Each TX packet ends with `;` and uses `Command:data;`. Command names are case-insensitive; the documented PascalCase names are the preferred form. A command without data reads its current value. A successful change replies with `OK;`.

```text
Mode:automatic;     -> OK;
Mode:manual;        -> OK;
Mode;               -> Mode:automatic;
CurrentMode;        -> CurrentMode:safe;
```

### Commands

| Command | Set form | Read reply | Accepted value |
|---|---|---|---|
| `Mode` | `Mode:automatic;` | `Mode:[automatic\|manual];` | `automatic`, `manual` |
| `CurrentMode` | `CurrentMode:safe;` | `CurrentMode:[safe\|unsafe];` | `safe`, `unsafe` |
| `SafeMin` | `SafeMin:4000;` | `SafeMin:[ms];` | Integer milliseconds, at least `100` |
| `SafeMax` | `SafeMax:9000;` | `SafeMax:[ms];` | Integer milliseconds, at least `100` |
| `UnsafeMin` | `UnsafeMin:4000;` | `UnsafeMin:[ms];` | Integer milliseconds, at least `100` |
| `UnsafeMax` | `UnsafeMax:9000;` | `UnsafeMax:[ms];` | Integer milliseconds, at least `100` |
| `TmosThreshold` | `TmosThreshold:60;` | `TmosThreshold:[value];` | Integer `0` to `32767` |
| `RequireSensorReset` | `RequireSensorReset:1;` | `RequireSensorReset:[0\|1];` | `0` or `1` |
| `ResetMovementCount` | `ResetMovementCount;` | `OK;` | No data |
| `Sensor` | — | `Sensor:[pir\|tmos];` | Read only |
| `SensorStatus` | — | `SensorStatus:[value];` | Read only |
| `MovementDetected` | — | `MovementDetected:[0\|1];` | Read only |
| `MovementCount` | — | `MovementCount:[count];` | Read only |

`RequireSensorReset` affects manual unsafe re-arming after a warning: `0` re-arms immediately; `1` waits for the sensor to return low.

`Sensor`, `SensorStatus`, `MovementDetected`, `MovementCount`, and `CurrentMode` are also sent through NX whenever their value changes.

### Errors

Every rejected command replies on RX as `ERR:[error_type];`.

| Error type | Meaning |
|---|---|
| `invalid_argument` | The command has missing, extra, or forbidden data fields. |
| `invalid_value` | The value is not an accepted mode, boolean, integer, or range. |
| `unknown_command` | The command name is not supported by this firmware. |
| `packet_too_long` | The command packet exceeds the BLECommand packet limit. |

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
