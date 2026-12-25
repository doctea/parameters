# parameters

A modulation matrix for Arduino-platform music devices. Wrap anything you want to control as a
**Parameter**, then modulate it from **inputs** such as CV, LFOs, envelopes, MIDI CC and
other parameters. Each parameter mixes up to three inputs (or `MAX_SLOT_CONNECTIONS`), each with
its own amount (−100%…+100%) and polarity mode.

Runs on Teensy 4.x and RP2040/RP2350, including the Music Thing Workshop System Computer card.
Used by [Penfield](https://github.com/doctea/usb_midi_clocker), [Microlidian](https://github.com/doctea/Microlidian)
and [Compulidian](https://github.com/doctea/Compulidian). If you use [mymenu](https://github.com/doctea/mymenu),
it also gives you the menu pages for editing and viewing all of this.

> **Status:** in active use in the projects above. APIs still change between versions; pin a
> version (tag) in your `platformio.ini`.

## How it fits together

```
ADC device ──▶ Voltage source ──▶ Parameter input ──┐
 (ADS1015,      (one channel,      (CV, LFO, MIDI    ├─▶ Parameter ──▶ your setter / CV out / MIDI CC
  Pico ADC)      calibrated)        CC, envelope…)  ─┘   (mixes inputs per slot)
```

`ParameterManager` owns the lists of devices, voltage sources, inputs and parameters, updates
them each loop, and handles calibration, MIDI learn and save/load.

## What's in it

| Area | Classes | Notes |
|---|---|---|
| **ADC hardware** | `ADCPimoroni24v`, `ADS24vVoltageSource`, `ADSVoltageSource`, `ArduinoPinVoltageSource`, `ComputerCardVoltageSource` | Pimoroni ±24V ADS1015 breakout (several boards on different addresses work), plain analog pins, Workshop System Computer inputs. Per-channel calibration with a guided wizard in the menus. |
| **Inputs** | `VoltageParameterInput` | CV, with optional 1V/oct pitch detection |
| | `FreeVirtualParameterInput`, `LockedVirtualParameterInput`, `RandomVirtualParameterInput` | LFOs (sine, triangle, saw, square) that run free or lock to the clock, plus sample & hold and random |
| | `BarLockParameterInput` | Tempo- and bar-aligned shapes (ramps over bars or phrases and similar) |
| | `VirtualMixerParameterInput` | Mixes other inputs into one, with eight shared presets on SD/LittleFS |
| | `MIDICCParameterInput`, `MIDIPitchBendParameterInput` | Incoming MIDI as modulation, with MIDI learn |
| | `EnvelopeParameterInput` | An envelope's output as an input (`ENABLE_ENVELOPES_AS_PARAMETER_INPUTS`) |
| | `GateInput`, `ThresholdToggleParameterInput`, `DigitalParameterInput` | Gates and on/off thresholds |
| **Parameters** | `LDataParameter<T>` | Calls your setter/getter lambdas: the easiest way to modulate any variable |
| | `DataParameter<Target, T>` | Calls a member function on an object |
| | `MIDICCParameter`, `MIDICCProxyParameter` | Sends the modulated value as MIDI CC |
| | `CVOutputParameter` | Drives a DAC8574 channel as a calibrated CV output (±5V or 0–10V), with automatic feedback calibration, pitch, pitch bend and park modes |
| | `FrequencyParameter`, `ToggleParameter`, `ProxyParameter`, `FunctionParameter` | Pitch, booleans, and parameters that stand in for others |
| **Envelopes** | `RegularEnvelope`, `Weirdolope` | ADSR-style and one-knob envelopes, with a graph menu item (`ENABLE_ENVELOPES`) |
| **Menus** | `mymenu_items/*` | Parameter and input pages, modulation-slot editors, input graphs, calibration and oscillator tuning pages (`ENABLE_SCREEN`) |
| **Tools** | `I2CProbe` | Finds and checks the expected I2C devices at boot |

## Quick example

From [`examples/cv_and_lfo_to_setter`](examples/cv_and_lfo_to_setter):

```cpp
ParameterManager *parameter_manager = new ParameterManager();
float cutoff = 0.0f;

void setup() {
    parameter_manager->init();

    VoltageSourceBase *pot = parameter_manager->addVoltageSource(
        new ArduinoPinVoltageSource(0, A0, 0.0f, 3.3f));
    BaseParameterInput *cv  = parameter_manager->addInput(
        new VoltageParameterInput((char*)"A", "CV", pot, 0.005f, UNIPOLAR));
    BaseParameterInput *lfo = parameter_manager->addInput(
        new FreeVirtualParameterInput((char*)"LFO", "Virtual", 200.0f, VIRTUAL_LFO_WAVE_SINE));

    FloatParameter *p = parameter_manager->addParameter(
        new LDataParameter<float>("Cutoff",
            [](float v) { cutoff = v; }, []() { return cutoff; }, 0.0f, 100.0f));

    p->connect_input(cv, 1.0f);      // full CV
    p->connect_input(lfo, 0.25f);    // plus a quarter of the LFO
}

void loop() {
    parameter_manager->throttled_update_cv_input__all();
}
```

LFOs follow midihelpers' musical clock (`ticks`). The full example fakes a 120 BPM clock so it
runs on its own. It has been built and run on the desktop (against the desktop-sim shim from Penfield)
but not yet on hardware.

## Installing

```ini
lib_deps =
    https://github.com/doctea/foundling
    https://github.com/doctea/midihelpers
    https://github.com/doctea/parameters
    https://github.com/doctea/Functional-Vlpp      ; patched fork required
    vortigont/LinkedList
    hideakitai/ArxTypeTraits
    ; as needed:
    robtillaart/ADS1X15                             ; Pimoroni / ADS1x15 inputs
    https://github.com/doctea/mymenu                ; ENABLE_SCREEN
    https://github.com/doctea/saveloadlib           ; ENABLE_STORAGE
```

CV output also needs a DAC8574 driver library.

## Build flags

| Flag | Effect |
|---|---|
| `ENABLE_CV_INPUT` | Voltage sources and CV inputs. Needed for any voltage source, including analog pins. Projects using the Pimoroni board set it to the board's I2C address (e.g. `0x49`). |
| `ENABLE_CV_OUTPUT` | CV output calibration and oscillator tuning pages in `ParameterManager`'s menus |
| `LOAD_CALIBRATION_ON_BOOT` | `CVOutputParameter` tries to load its calibration when it's constructed (which only works if storage is already up) |
| `ENABLE_SCREEN` | mymenu pages and widgets |
| `ENABLE_STORAGE` | Save/load of mappings, slots, mixers and calibration via saveloadlib (with `ENABLE_SD` or `ENABLE_LITTLEFS` for files) |
| `ENABLE_PARAMETERS_MIDI_LEARN` | MIDI learn for parameter slots |
| `ENABLE_ENVELOPES`, `ENABLE_ENVELOPES_AS_PARAMETER_INPUTS` | Envelopes, and using them as inputs |
| `MAX_SLOT_CONNECTIONS` | Modulation slots per parameter (default 3). Set it for every translation unit, because it changes the object layout. |
| `TIME_BETWEEN_CV_INPUT_UPDATES` | Milliseconds between updates in `throttled_update_cv_input__all()` (default 5) |
| `FAST_VOLTAGE_READS` | One ADC reading per update instead of averaging three |
| `PARAMETER_INPUTS_USE_CALLBACKS` | Input displays are updated by callbacks, not polled by the menu |
| `MOD_SLOT_FANCY_SYMBOLS`, `MOD_SLOT_*_LABEL` | How slot modes are labelled in menus |

## Mixer controls and presets

Select the output value to toggle its history graph. The slot `#` control moves a slot with the knob, keeping its settings together. Mixer settings, including their underlying modulation slots and ranges, are included in scene saves.

With `ENABLE_STORAGE` and `ENABLE_SD` or `ENABLE_LITTLEFS`, mixers share eight presets at `mixer_presets/preset0.txt` through `preset7.txt`. An asterisk marks an existing preset. The mixer page also offers confirmed load, save, and copy-from-mixer actions. Override `MIXER_PRESET_DIRECTORY` and `MIXER_PRESET_PATH_FORMAT` together to change the location.

Run `node test/test_modslot_count.js` for focused host checks.

## CV output voltage ranges

CV output calibration maps the configured physical voltage limits to
`calibrated_lowest_value` and `calibrated_highest_value`, then applies hardware
inversion. For a -5V..+5V output, -5V maps to the low endpoint, 0V to the
midpoint, and +5V to the high endpoint. A 0V..10V output retains its unipolar
mapping. Voltages outside the physical limits are clamped before DAC conversion.
Narrowing the editable modulation range does not rescale the calibration.

Both automatic and manual feedback calibration use the physical voltage
endpoints. Recalibrate bipolar channels if their saved endpoints were previously
measured at 0V/10V rather than -5V/+5V. The polarity selector alone does not
change the configured voltage limits or the hardware's supported range.

The calibration Output readout tracks the commanded voltage rather than MIDI
base history. Output and Check V writes lock the DAC against modulation, notes,
pitch bend and parking until unlocked. Save/Revert resumes normal modulated
output. Simple calibration supports Fine +/- before Accept and a 1..4096-code
Step control; endpoint nudges saturate and binary search reaches individual DAC
codes without adjacent-code stalls. One DAC code over a 10V span is about 0.15mV.

Disabling MIDI notes clears the held note/gate and pitch bend, forces a zero
base, and leaves slot modulation connected. Park cannot alter a MIDI-disabled
or calibration-locked output. Disabling Park clears an idle base to zero and
also returns it to zero on subsequent matching Note Offs.

Run `python3 test/test_cvoutput.py` with Python 3 and g++ available for host regression
checks of the production conversion and calibration methods.

## Modulation Slot Modes

Per-slot modulation mode is configured with compact labels (defined centrally in [include/ParameterTypes.h](include/ParameterTypes.h)):

- U+ : unipolar raw mode
- U+- : centered mode from a unipolar source
- B+- : native bipolar mode

Implementation detail:

- Mode labels are centralized in `MOD_SLOT_LABEL_*` macros for quick UI tweaks.
- Slot mode values are serialized as `uni_raw`, `uni_centered`, `bi_native`.
- Legacy save values are still accepted: `unipolar`, `bipolar`.

## Modulation behavior matrix

All slot outputs are calculated in normal space and then constrained to parameter bounds.

Per-slot source normalization:

- `U+` (`MOD_SLOT_UNI_RAW`): `nml = source_unipolar` in `[0..1]`
- `U+-` (`MOD_SLOT_UNI_CENTERED`): `nml = -1 + 2*source_unipolar` in `[-1..1]`
- `B+-` (`MOD_SLOT_BI_NATIVE`): `nml = source_bipolar` in `[-1..1]`

Per-slot depth:

- Raw slot modulation value is `nml * amount`
- For `B+-` and `U+-`, adaptive headroom scaling is applied:
  - positive movement scaled by `(max - base)`
  - negative movement scaled by `(base - min)`
- For `U+`, slot value remains one-sided (`0..+amount`) in normal space.

Resulting behavior (single active slot):

1. Base 50%, amount 50%, `B+-`/`U+-`: output sweeps `25%..75%`
2. Base 50%, amount 100%, `B+-`/`U+-`: output sweeps `0%..100%`
3. Base 50%, amount 100%, `U+`: output sweeps `50%..100%`

Practical implications:

- `U+` is one-sided positive modulation.
- `U+-` and `B+-` are centered bipolar modulation.
- Increasing source value should increase output for all three modes when amount is positive.
- Negative amount inverts direction in all modes.

## Tests

Host tests compile parts of the library with g++ and check them:

```sh
python3 test/test_cvoutput.py      # CV output mapping and calibration
python3 test/test_i2c_probe.py     # I2C probe table
node test/test_modslot_count.js    # modulation slots, mixers, presets, selectors
```

`test/test_modslot_modes.py` is a Python model of the slot modes. It currently fails its bipolar
assertion and needs updating to match the code.

## More

- [docs/TODO.md](docs/TODO.md): older status notes, TODO list and development notes

## Licence

Copyright (c) Tristan Rowley.

Licensed under the [Mozilla Public License 2.0](LICENSE). In short: you can use this library in
any project, open or closed, commercial or not. If you distribute a modified version of this
library's own files (for example in firmware for a product you sell), you must make those modified
files available under the same licence. Your own code that uses the library stays yours.
