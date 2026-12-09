[ReadMe.md](https://github.com/user-attachments/files/36074993/ReadMe.md)
# PolyGlide-DreamSynth

**Native 64-bit VST3 Synthesizer featuring a Polyphonic Chord Glide & 3-Filter Engine, built with the Steinberg VST3 SDK and VSTGUI for MuLab 10.**

---

## Main Idea & Purpose

Traditional portamento is almost always locked to monophonic leads, forcing chords to jump abruptly from one voicing to the next. **PolyGlide-DreamSynth** brings fluid, liquid pitch-gliding to full polyphony—allowing individual voices in a chord or drone arrangement to drift and resolve organically into new harmonies.

Designed specifically with ambient production, slow-moving chord progressions, and MuLab 10 workflows in mind, it pairs dual custom-WAV-capable oscillators with a flexible 3-filter serial/parallel routing matrix, deep envelope/LFO modulation, and an integrated `README` reference right in the plugin header.

![Description](images/PolyGlide-DreamSynth_GUi-01.jpg)

## Architecture & Key Features

* **Dual Oscillator Engine (`OSC 1` & `OSC 2`)**
  * Independent enable toggles (`ON`), waveform dropdowns, **`LOAD WAV`** custom waveform loading, `VOL`, `FINE` tuning (`ct`), and `AIPS` shaping.
* **Ring & Noise Aux**
  * Independent `RING` modulation and `NOISE` generator toggles with dedicated `LEVEL` controls for gritty harmonics and atmospheric air.
* **Pitch Env & LFO**
  * Dedicated pitch envelope (`ENV AMT` in semitones, `DECAY` in ms) and pitch LFO (`LFO HZ`, `LFO AMT` in cents).
* **3-Filter Routing Engine (`FILTER 1`, `FILTER 2`, `FILTER 3`)**
  * Three multimode resonant filters with `FREQ` (Hz) and `RESO` (Q) controls, Filter 1 envelope depth (`ENV`), and optional serial chaining (`SER F1` / `SER F2`).
  * Dedicated **Filter Env & LFO** (`ATK`, `DEC`, `SUS`, `REL`, `LFO HZ`, `LFO AMT`).
* **Polyphonic Chord Glide & Master**
  * `GLIDE ON` toggle, `GLIDE MS` portamento time, `MASTER` output trim (`dB`), and `DELAY` control.
* **Amp Envelope (ADSR) & Distortion**
  * Long-tail vertical ADSR faders (`ATTACK`, `DECAY`, `SUSTAIN`, `RELEASE`) and an output **Distortion Drive** stage (`ON` / `DRIVE`).
* **Custom Vector VSTGUI (`920×580`)**
  * Hardware-inspired dark-navy/cyan interface with custom `VectorKnob` rotaries, `VectorToggle` switches, inline editable `CTextEdit` value readouts, and an in-window **`README`** pop-out overlay.

---

## Preset File Format (`.pgpreset`)

* User patches saved and recalled via **`SAVE PRESET`** and **`LOAD PRESET`** use the **`.pgpreset`** format.
* `.pgpreset` is a compact **binary IEEE-754 32-bit floating-point** parameter dump storing the plugin's state for portable patch recall alongside your DAW project state.
* Because it is raw binary data (not plain-text JSON or XML), **do not edit `.pgpreset` files in a text editor**.

---

## Building (Windows / CMake + Ninja)

Built with C++17 against the Steinberg VST3 SDK (`SMTG_AddVST3Library`) and VSTGUI, targeting Windows x64 (`PolyGlide-DreamSynth.vst3`) for MuLab 10.

## License
This project is licensed under the GNU General Public License v3.0 - see the [LICENSE](LICENSE) file for details.

## Attribution
PolyGlide-DreamSynth is made available at no cost. Please credit Magenta6/Google Lyria 3.5 
