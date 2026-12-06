## 🎛️ Custom Firmware: Tape Saturation & Through-Zero Doubletracker / Tape Delay

This fork transforms the PedalPCB Terrarium into a dual-mode studio tape machine, featuring analog magnetic tape saturation on Side 1 and a switchable **Through-Zero Doubletracker** or **Tap-Tempo Tape Delay** on Side 2, complete with selectable tape speeds and momentary performance holds.

### What This Is
This is a custom firmware build for the PedalPCB Terrarium (Daisy Seed), originally based on bkshepherd's Multi-Effect Guitar Pedal framework. It overrides the standard multi-effect list to boot directly into a bespoke `TapeDeckModule`, featuring independent click-free soft-touch switching for each side, dual-layer controls via TS4, physical playhead modeling, and an active shelving tone control.

### Under the Hood
* **2x Oversampled Magnetic Tape Saturation:** Side 1 runs at 2x oversampling (96 kHz) with anti-aliasing filters, modeling AC-biased anhysteretic magnetization with pre-emphasis/de-emphasis for warm, authentic reel-to-reel compression and harmonic saturation.
* **Auto Level Control (ALC) & Under-Biased Cassette Mode:** The secondary "Cassette" voice routes the signal through a fast-attack/slow-release compressor before hitting an asymmetrical, under-biased tape stage for squashed, gritty cassette character.
* **Playhead Physics & Tape Speed (15 ips / 7.5 ips):** Models low-frequency head-bump resonance and high-frequency spacing/gap loss, selectable between studio master speed (15 ips) and warmer, darker vintage speed (7.5 ips).
* **Klon-Style Active High-Shelf EQ:** Post-saturation tone shaping centered at 1.2 kHz allows you to both cut highs below noon (-12 dB) and actively boost treble and upper-mid presence clockwise (+14 dB).
* **Through-Zero Doubletracker (Tape Deck Mode):** Side 2 features a fractional delay line (Lag Deck) referencing a fixed permanent delay (Reference Deck) using an equal-power (`cos`/`sin`) crossfade for unity gain across all blend settings. This allows the Lag Deck to cross the "zero" time barrier (-0.3ms to 3ms) for authentic studio tape flanging, chorus, and slapback.
* **Tap-Tempo Tape Delay & Physical Tape Wear (Tape Delay Mode):** Flipping TS4 up transforms Side 2 into a 50ms–1000ms tap-tempo tape delay with rhythmic subdivisions, runaway self-oscillation, and a physical **Tape Wear** model (progressive high-frequency spacing loss, head-bump warmth, loop saturation, and oxide-shedding micro-dropouts).
* **Fractal Brownian Motion (FBM) Drift:** Uses 1D Perlin noise layered via FBM instead of a standard sine wave LFO to recreate the chaotic mechanical wow, flutter, and capstan friction of physical tape machines.
* **Clickless Soft-Touch Switching:** Internal 15ms crossfade ramps and continuously primed delay buffers eliminate pops and clicks when engaging or bypassing either side.

---

### The Controls
<img src="tapedeckcontrols.png" alt="Tape Deck Controls" width="500">

#### Shared Controls (Active in Both Modes)
* **Saturation - Pot 1 (Tape Deck Mode) / Saved State (Tape Delay Mode):** Controls the drive into the tape machine. Lower settings provide clean preamp warmth; higher settings compress and saturate the virtual magnetic tape.
* **Tone - Pot 2 (Tape Deck Mode) / Saved State (Tape Delay Mode):** Active high-shelf EQ centered at 1.2 kHz. Cuts treble below noon (down to -12 dB), sits flat at noon (0 dB), and actively boosts upper-mids and highs clockwise (up to +14 dB).
* **Level - Pot 3 (Tape Deck Mode) / Saved State (Tape Delay Mode):** Output volume for Side 1 (Tape Saturation).
* **Blend / Mix - Pot 5:** Equal-power unity-gain crossfade between the Reference Deck and Lag Deck in Tape Deck Mode; wet/dry delay mix (reaching unity repeat level at 100%) in Tape Delay Mode.
* **Wobble - Pot 6:** Controls the mechanical health of the tape machine. At 0, the tape drifts with microscopic analog imperfection; turning it up increases the depth and speed of randomized wow and flutter.

#### Toggle Switches
* **TS1 (Invert / Sum Lag):** Flips the phase of the Lag Deck—essential for deep hollow phase cancellation when crossing zero in Flange or Auto-Flange.
* **TS2 (Cassette / Classic):** Switches Side 1 between **Classic** (mastering-grade reel-to-reel saturation) and **Cassette** (squashed ALC compression + under-biased grit).
* **TS3 (7.5 ips / 15 ips):** Switches tape speed between **15 ips** (wide studio bandwidth, tight low end) and **7.5 ips** (darker 7.5 kHz roll-off, thicker 105 Hz head bump, deeper wow/flutter).
* **TS4 (Tape Delay / Tape Deck):** Switches Side 2 between **Tape Deck Mode** (Through-Zero Doubletracker) and **Tape Delay Mode** (Tap-Tempo Echo), remapping Pots 1–4 and footswitch holds without overwriting your Saturation settings.

---

#### Mode 1: Tape Deck Mode (TS4 Down)
* **Pot 4 (Lag Time):** Custom-curved delay offset for the Doubletracker:
  * *0% to 50% (Flange):* Pushes the tape across the zero-crossing (-0.3ms to 3ms) for massive, hollow comb-filtering.
  * *50% to 75% (Chorus):* Separates the tape decks to create a lush, widening chorus.
  * *75% to 100% (Slap/Echo):* Expands delay time logarithmically up to 500ms for rockabilly slapback and tape echo.
* **Left Footswitch (FS1):**
  * *Tap:* Independently toggles Side 1 (Tape Saturation) on and off, illuminating the Left LED.
  * *Hold:* Engages **Momentary Tape Stop**—braking the virtual capstan to a halt with downward Doppler pitch dive and velocity-coupled volume/high-frequency fade-out, then spinning back up on release.
* **Right Footswitch (FS2):**
  * *Tap:* Independently toggles Side 2 (Doubletracker) on and off at unity gain. The Right LED pulses subtly in sync with the tape's wow and flutter.
  * *Hold:* Engages **Momentary Auto-Flange**—a virtual studio engineer smoothly glides the blend to 50/50 and sweeps a dedicated zero-crossing flange LFO (pulsing the Right LED), returning smoothly to your knob settings on release.
* **Hold FS1 + FS2 (2 seconds):** Saves current knob and toggle settings to onboard QSPI flash memory.

---

#### Mode 2: Tape Delay Mode (TS4 Up)
*In Tape Delay Mode, Side 1 retains your saved Saturation settings while Pots 1–4 control the delay engine:*
* **Pot 1 (Div):** Selects the tap-tempo rhythmic subdivision across four zones: **1/4** (0–25%), **1/8** (25–50%), **Dotted 1/8** (50–75%), and **1/8 Triplet** (75–100%).
* **Pot 2 (Tape Wear):** Controls the physical age of the tape loop—from clean, wide-bandwidth studio tape (0%) to dark spacing loss, warm head-bump resonance, loop saturation, and subtle oxide dropouts (100%).
* **Pot 3 (Repeats):** Controls delay feedback from single slapback up to infinite sustain (~75%) and runaway magnetic self-oscillation (75%–100%).
* **Pot 4 (Repeat Time):** Sets delay time from 50ms to 1000ms (overridden by FS2 Tap Tempo; turning Pot 4 reclaims manual time control).
* **Left Footswitch (FS1):**
  * *Tap:* Independently toggles Side 1 (Tape Saturation) on and off.
  * *Hold:* Disables the Tape Delay.
* **Right Footswitch (FS2):**
  * *Tap:* Engages the Tape Delay (if off) and sets **Tap Tempo** (Right LED blinks in time with the subdivided repeat rate).
  * *Hold:* Temporarily cranks **Repeats** to maximum for **Momentary Infinite Repeats / Self-Oscillation**, returning to Pot 3's setting on release.
* **Hold FS1 + FS2:** Disables both Saturation and Tape Delay.

---
# Daisy Seed Projects
This is a demo of a pedal board I put together using 3 of my custom Daisy Seed based guitar pedals. I designed and built the hardware and programmed the software. Everything shown here is open source and all the code, pcb files, and basic instructions on how to build the pedals, can be found on these pages.

[![Demo Video](https://img.youtube.com/vi/ZkLnS43acQo/0.jpg)](https://www.youtube.com/watch?v=ZkLnS43acQo)

## Software Projects:
### 1. [Guitar Multi-Effect Pedal](Software/GuitarPedal/README.md)
The software that can run on any of the custom Guitar Pedal hardware projects listed below as well at the PedalPCB Terrarium hardware.  This software is a flexible platform that abstracts the underlying Guitar Pedal hardware and allows a collection of Effects Modules to run on any of those hardware platforms.

## Hardware Projects:

I provide everything you need to build any of pedals you see below along with pretty detailed documentation.  However, recently I started to get a lot of requests to buy kits or finished pedals based on my designs. This is not something I typically do, but sometimes I do have extra PCBs, parts, and enclosures lying around and I'm willing to pass them along to you, basically at cost. I've included some ordering details along with each design below.

### 1. [Guitar Effect Pedal in 125b Enclosure](Hardware/GuitarPedal125b/README.md) (SMD Parts)
A feature rich and flexible platform for making DSP based guitar FX pedals. Stereo Audio, Midi in/out, OLED Display, Rotary Encoder for Menu Navigation, 6 Knobs, 2 LEDs, 2 Foot Switches, Relay based "True Bypass" switching, all based on the Daisy Seed microcontroller.

[Ordering Information](Hardware/GuitarPedal125b/docs/OrderingHardware.md)

![FinalProduct125b](Hardware/GuitarPedal125b/docs/images/FinalProduct.png) ![CircuitBoard125b](Hardware/GuitarPedal125b/docs/images/CircuitBoard-Back.png)

### 2. [Guitar Effect Pedal in 1590b Enclosure](Hardware/GuitarPedal1590b-SMD/README.md) (SMD Parts)

A robust and tiny platform for making DSP based guitar FX pedals. Stereo Audio, Midi in/out, 4 Knobs, 2 LEDs, 1 or 2 Foot Switches, Relay based "True Bypass" switching, all based on the Daisy Seed microcontroller. Using SMD parts for easy manufacturing by a fab such as JLCPCB.

[Ordering Information](Hardware/GuitarPedal1590b-SMD/docs/OrderingHardware.md)

![FinalProduct1590b-SMD](Hardware/GuitarPedal1590b-SMD/docs/images/FinalProduct.png) ![CircuitBoard1590b-SMD](Hardware/GuitarPedal1590b-SMD/docs/images/CircuitBoard.png)

### 3. [Guitar Effect Pedal in 1590b Enclosure](Hardware/GuitarPedal1590b/README.md) (Through-hole parts)

Same form factor and features as the SMD version of the 1590b pedal, minus the Relay based "True Bypass" switching. Using all Through-Hole parts for easy assembly at home with limited soldering skills.

[Ordering Information](Hardware/GuitarPedal1590b/docs/OrderingHardware.md)

![FinalProduct1590b](Hardware/GuitarPedal1590b/docs/images/FinalProduct.png) ![CircuitBoard1590b](Hardware/GuitarPedal1590b/docs/images/CircuitBoard.png)

More Information about the Daisy Seed can be found at:

http://electro-smith.com
