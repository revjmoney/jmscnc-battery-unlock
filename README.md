<p align="center">
  <a href="https://buymeacoffee.com/revjmoney"><img src="site/img/buy-me-a-coffee.svg" alt="Buy me a coffee" width="300"></a>
</p>

# JMS CNC Battery Unlock

**For Makita 18V LXT packs.** An ESP32 on a screw terminal board that reads a locked battery
and, if the pack is healthy, clears the lock. There is no screen: it runs its own open Wi-Fi
hotspot, and joining it pops the control page up on your phone.

**[Flash it from your browser](https://revjmoney.github.io/jmscnc-battery-unlock/)** ·
**[Try the page with fake data](https://revjmoney.github.io/jmscnc-battery-unlock/demo/)** ·
[jmscnc.com](https://jmscnc.com) ·
[Buy me a coffee](https://buymeacoffee.com/revjmoney)

> **Status: the firmware builds and its safety rules pass tests, but it has not been tried on
> a real battery yet.** Treat the first builds as bench experiments.

<p align="center">
  <img src="site/img/screen-pass.png" alt="Healthy locked pack: passes, unlock allowed" width="270">
  <img src="site/img/screen-refused.png" alt="Pack with a dead cell: unlock refused" width="270">
  <img src="site/img/screen-unlocked.png" alt="Lock cleared" width="270">
</p>

## Safety first

A locked pack usually locked for a reason. Before it will clear a lock, the ESP32 itself reads
the pack fresh and refuses when:

| Check | Refuse when |
| --- | --- |
| Lowest cell | under 2.50 V |
| Cell spread | more than 0.30 V |
| Temperature | over 50 C, or a reading it does not understand |
| Readings | a cell outside 1.0 to 4.4 V, or the pack voltage disagrees with the cells by 0.5 V |
| Pack type | older F0513 controller (read-only), unknown model, or the pack is not locked |

The page cannot skip these: an unlock request makes the ESP32 re-read and re-check first.
The status code is shown but not used yet, because what each code means is still unknown.

After any unlock, do the first charge on the Makita charger, **outdoors or on a non-flammable
surface, and stay with it.** This drives lithium batteries that can catch fire. It is provided
AS IS, with no warranty; you use it at your own risk.

## Parts (BOM)

About $25 total. The Amazon links are searches, not specific listings: pick any seller.

| Ref | Part | Spec / part number | Qty | Order | Approx. |
| --- | --- | --- | --- | --- | --- |
| U1 | ESP32 dev board | ESP32-WROOM-32 DevKitC, **38-pin**, USB (CP2102 or CH340) | 1 | [Amazon](https://www.amazon.com/s?k=ESP32-WROOM-32+DevKitC+38+pin) | $6 |
| J1 | Screw terminal breakout | ESP32 38-pin GPIO expansion board with screw terminals | 1 | [Amazon](https://www.amazon.com/s?k=ESP32+38+pin+breakout+board+screw+terminal) | $6 |
| R1, R2 | Resistor | 4.7 kΩ, 1/4 W, 1% metal film (e.g. Yageo MFR-25FBF52-4K7) | 2 | [Amazon](https://www.amazon.com/s?k=4.7k+ohm+resistor+1%2F4W+metal+film) | $1 |
| P1-P3 | Pogo pin | P75-E2 spring test probe (1.02 mm) | 3 | [Amazon](https://www.amazon.com/s?k=P75-E2+pogo+pin) | $3 |
| U2 | Buck converter (optional) | LM2596 module, 4 to 40 V in, adjustable out | 1 | [Amazon](https://www.amazon.com/s?k=LM2596+buck+converter+module) | $3 |
| | Hookup wire | 22 AWG silicone, two colors | 1 | [Amazon](https://www.amazon.com/s?k=22+AWG+silicone+wire) | $3 |
| | USB cable | to match U1 (micro-USB or USB-C), **data** cable | 1 | | |
| | Rail shoe | 3D-printed, slides on the LXT rails and holds P1-P3 | 1 | not designed yet | |

**Buy U1 and J1 as a pair** (many listings bundle them): 38-pin boards come in two widths, and
the breakout has to match yours.

Without U2, power the ESP32 from USB. With U2, set its output to 5.0 V with a meter **before**
connecting the ESP32: a full pack is about 21 V.

## Schematic

![Schematic](site/img/schematic.svg)

| ESP32 terminal | Goes to | Notes |
| --- | --- | --- |
| GPIO 26 | battery OneWire (data) pad | R1, 4.7 kΩ, to 3.3 V |
| GPIO 27 | battery Enable pad | R2, 4.7 kΩ, to 3.3 V |
| GND | battery minus (VBAT-) | common ground |
| 5V / VIN | USB, or U2 OUT+ | never the raw pack |

**The pull-ups go to 3.3 V, never 5 V.** 5 V destroys the ESP32 pins. Pad positions vary by pack
model; check which pads are Enable and OneWire for your pack before wiring.

## Flash it

**Easiest:** open the [web flasher](https://revjmoney.github.io/jmscnc-battery-unlock/) in
Chrome or Edge on a computer, plug in the ESP32 by USB, press **Install**. If it will not
connect, hold the board's **BOOT** button while it starts.

**Or build it yourself** with [PlatformIO](https://platformio.org/):

```powershell
pio run -t upload
```

Each [release](https://github.com/revjmoney/jmscnc-battery-unlock/releases) also has one
`jmscnc-battery-unlock.bin` to write at address `0x0` with esptool.

## Use

1. Power the ESP32 and seat the battery on the shoe.
2. On a phone, join the Wi-Fi network **JMSCNC-Unlock** (open, no password). The page pops up;
   if it does not, browse to `http://192.168.4.1/`.
3. Press **READ BATTERY**: model, lock state, status code, charge count, each cell, temperature,
   and whether it passes the checks.
4. **UNLOCK** is only enabled on a pass. It re-checks, clears the errors, and reads again to
   confirm the lock is gone.

The hotspot is open on purpose, so anyone in Wi-Fi range can open the page. The safety checks
still apply to them.

## Bench test checklist

- [ ] Read a good pack. Compare every cell to a meter (within about 0.02 V).
- [ ] Confirm the temperature unit: a room-temperature pack should read about 20 to 25.
- [ ] Read two or three locked packs and save the serial log (`pio device monitor`) for each.
- [ ] First unlock on a pack whose cells are all healthy; charge it outdoors.

## Developing

- `src/makita_bus.cpp`: the one-wire link (timing matches the OBI interface)
- `src/lxt.cpp`: pack commands
- `src/pack.cpp`: parsing and the safety rules (limits in `src/pack.h`)
- `src/page.h`: the control page
- `test/host_test.cpp`: PC tests of parsing and safety:
  `g++ -std=c++17 -Isrc test/host_test.cpp src/pack.cpp -o host_test.exe; .\host_test.exe`
- `tools/make_demo.py`: builds the demo page used for the screenshots

## Credits

Command bytes, field positions and timing were learned from the
[Open Battery Information](https://github.com/mnh-jansson/open-battery-information) project by
Martin Jansson. This firmware is a fresh implementation, including its own one-wire driver.
The web flasher uses [ESP Web Tools](https://esphome.github.io/esp-web-tools/) (Apache 2.0).

Not affiliated with or endorsed by Makita. Makita and LXT are trademarks of Makita Corporation.

## Support

Made by Rev. J. Money at [JMS CNC](https://jmscnc.com). If it saved a battery, a coffee helps:

<p align="center">
  <a href="https://buymeacoffee.com/revjmoney"><img src="site/img/buy-me-a-coffee.svg" alt="Buy me a coffee" width="300"></a>
</p>

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
