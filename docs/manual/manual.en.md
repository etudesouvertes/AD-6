# Études ouvertes AD-6 Manual

Version @VERSION@

## 1. Introduction

AD-6 is an FM synthesizer that builds sounds from six operators.

- **Bimetal engine:** each operator can switch between analog-style frequency modulation (**Analog**) and the same phase modulation as the DX7 (**Digital**). You can mix both in one voice.
- **DX7 voices:** load and play DX7 voice files (.syx), or import them as AD-6 voice files (.hfm).
- **Voice management:** each voice is saved as one file and can be organized by bank, category and tag.
- **Arpeggiator:** draw a pattern of up to 32 steps, including the velocity, length and octave of each step.
- **Also:** effects (Tremolo, Chorus, Delay, Reverb), tunings other than 12-tone equal temperament, and MPE.

**How to read this manual**

- Hover over a knob to see what it does. Check there first for the meaning of individual values; this manual focuses on concepts and how to use them.
- Switch the display between Japanese and English with "JA / EN" at the top right.
- Installation and uninstallation are covered in the included README.txt.
- Keys and folders are given as on Windows. On a Mac, use Cmd for Ctrl, and Finder for File Explorer.

## 2. Overview of the window

![Figure 1 Overview of the window](images/overview.png)

1. **Voice controls:** the current voice name, Init, Undo / Redo, Open, Save and Save As. Click the voice name to go to the Library page.
2. **Loading a .syx:** open a DX7 voice file with "Load .syx" and pick a voice in the box to its right (chapter 13).
3. **Global knobs:** settings for the whole voice, such as Algorithm, Feedback, Transpose, Drift, Voices and Unison (chapter 4).
4. **Algorithm diagram:** how the six operators are connected (chapter 3).
5. **Page tabs:** Main / EG / Key Scaling / LFO / Pitch EG / Arp / Scope / Library / Effects.
6. **Mini Keyboard / Mini Scope:** show a keyboard and a waveform and spectrum display at the bottom of the window (chapters 10 and 14).

Results of loading and saving are shown to the right of Save As.

**Window size**

Choose a size (75%–200%) at the top right, or drag the bottom-right corner of the window.

**About**

"About", to the left of the size, shows the version, the licence, the components used and the voice folder. When you report a bug, please include the version shown here. "Open" opens the voice folder. Close it with "×", the Esc key, or a click outside the box.

![Figure 2 About](images/about.png)

## 3. How FM and the Bimetal engine work

### Operators and algorithms

An operator is an oscillator paired with an EG (envelope generator) that shapes its level over time. AD-6 has six: OP1 to OP6.

- **Carrier:** an operator whose output you hear directly.
- **Modulator:** an operator whose output modulates the frequency (or phase) of another operator. The more it modulates, the more harmonics you get, and the brighter and more complex the sound.

Which operator modulates which is set by the **Algorithm** (1–32).

![Figure 3 Algorithm diagram](images/algorithm.png)

- The operators on the bottom row (carriers) are what you hear. Each operator above modulates the operator it is connected to below.
- An operator whose line loops back to itself modulates itself (feedback). The amount is set by the global **Feedback** (0–7).
- Carriers (orange) and modulators (blue) are shown in different colors. Operators with a "D" at the top right are Digital.

A carrier's **Output Level** is its volume; a modulator's **Output Level** is the amount of harmonics (brightness). Changing the tone over time with the modulators' EGs is the essence of FM.

### Analog and Digital

Choose per operator with **Osc**.

| | Analog | Digital |
|---|---|---|
| Modulation | Frequency modulation (FM) | Phase modulation (PM), as on the DX7 |
| Shape | Sine → triangle → saw | Sine / Half / Alt / Alt Abs / Quarter |
| Drive | Saturates the wave to add harmonics | This operator's own feedback (0–7) |
| Drift (pitch wander) | Applies | No effect |
| FM Mode / Analog FB Mode | Apply | No effect |

- Use **Digital** when you want the DX7 sound as it is. .syx voices play as Digital depending on your choice (chapter 13).
- **Analog** sounds slightly unsteady and thicker, like an analog synth. Moving the wave toward a saw gets you close to an analog synth even with FM.

![Figure 4 Analog Shape (Sin → Tri → Saw)](images/shape-analog.png)

Analog Shape is a sine wave (Sin) at 0, a triangle (Tri) at 1 and a saw (Saw) at 2. Beyond Tri, the peak leans to one side and harmonics increase.

![Figure 5 Digital Shape (Sine / Half / Alt / Alt Abs / Quarter)](images/shape-digital.png)

Digital Shape steps through five waveforms. Values in between blend neighboring waveforms.

Digital **Drive** is feedback for that operator only. Its 0–7 strength matches the global Feedback; on the operator that loops back in the diagram, both add up. Unlike the global Feedback, it can be applied to any operator.

### FM Mode and Analog FB Mode (Analog operators only)

- **FM Mode:** how frequency modulation is applied.
  - **Linear TZ:** the frequency can go below zero. The pitch stays stable even with deep modulation.
  - **Linear:** stops at 0 Hz.
  - **Exponential:** modulates in pitch (octaves). The pitch bends up and down, closer to the FM of analog synths.
- **Analog FB Mode:** how feedback is applied.
  - **FB Phase:** the same as the DX7; the pitch stays stable.
  - **FB Freq:** modulates the frequency. The pitch drops and the sound becomes rougher.

## 4. Global knobs (top area)

| Knob | What it does |
|---|---|
| Algorithm | How the operators are connected (1–32) |
| Feedback | How much the looped operator in the diagram modulates itself (0–7). Higher goes from a saw toward noise |
| Transpose | Shifts the pitch in semitones (±24) |
| Drift | Pitch wander of Analog operators (a per-note offset and slow wandering) |
| Voices | Number of notes that can sound at once (1–32). Not saved in the voice |
| Unison | Number of voices stacked per note (1–8), taken from Voices |
| Uni Detune | Pitch spread of the stacked voices (cents) |
| Spread | Stereo spread of the stacked voices |
| Volume | Volume of this voice. Saved in the voice |
| FX | Turns all effects on / off. Not saved in the voice |
| Master | Overall volume. Not saved in the voice |

Above the knobs there are these switches:

- **FM Mode / FB Mode:** see chapter 3.
- **Key Sync:** when on, the oscillator phase restarts from 0 on every note, so attacks are consistent.
- **As Analog / As Digital:** whether a .syx voice plays its operators as Analog or Digital when you choose it (chapter 13).

**Settings not saved in the voice**

These settings are part of your playing setup and are saved in the DAW project (your song file). They do not change when you switch voices. In the Standalone version, the state when you close the window is restored the next time you start it.

- Voices, Master, FX
- Master Tune
- MPE and MPE Bend
- Tuning

## 5. Main page (operators)

![Figure 6 One operator row (OP1)](images/main-row.png)

There is one row per operator.

- **Coarse / Fine / Detune:** frequency.
  - In Ratio mode, a ratio of the played pitch (Coarse 0 = ×0.5, 1 = ×1, 2 = ×2 …).
  - In Fixed mode, a set frequency regardless of the played pitch (Coarse selects 1 / 10 / 100 / 1000 Hz).
  - Detune offsets the pitch slightly (−7 to +7) to create beating against other operators.
- **Mode:** switches between Ratio and Fixed.
- **Level:** Output Level. Volume for a carrier, amount of harmonics for a modulator.
- **Vel:** Velocity Sensitivity. How much harder playing raises the output.
- **Osc / Shape / Drive:** see chapter 3.
- **Waveform view:** the operator's own waveform (without modulation from other operators).
- **Velocity view:** how the output changes with playing strength.

**Operator name**

- **Click:** turns that operator on / off.
- **Right-click:** opens a copy / paste menu. You can paste "all", "Main only", "EG only" or "Key Scaling only".
- The frequency (such as ×1.41 or 1000 Hz) is shown below the name. Hover to see the frequency when C3 is played.

## 6. EG page

![Figure 7 EG page](images/eg.png)

Each operator's EG (level over time) uses four Rates and Levels, as on the DX7.

- **R1–R4:** the speed of each stage. Higher is faster. R1 is the attack, R2 and R3 the decay, R4 after the key is released.
- **L1–L4:** the level each stage moves toward. L3 is held while the key is down; L4 is where it goes after release.

When you press a key, the level moves to L1 at speed R1, then to L2 at R2, then to L3 at R3, and stays at L3 while the key is held. When you release the key, it moves to L4 at speed R4.

**Editing in the enlarged view**

Click an EG graph to open the enlarged view.

![Figure 8 Enlarged EG view](images/eg-zoom.png)

- Drag the points on the graph. Left / right is Rate (further right is slower), up / down is Level.
- Hold Shift while dragging for fine control.
- The time axis is square-root scaled. Right of the dotted line is after key release.
- Choose the EG to edit with OP1–OP6 / PITCH at the top. "ALL" overlays the EGs of OP1–6 on one time axis.
- Copy / paste an EG to another operator.
- Close with Esc or the × button at the top right.

## 7. Key Scaling page

![Figure 9 Key Scaling page](images/key-scaling.png)

Changes an operator's output depending on where you play on the keyboard. For example, weaken a modulator on high notes so they do not get harsh.

- **Break Point:** the key where scaling starts. The output changes the further you go left or right of it.
- **Left Depth / Right Depth:** the amount of change below and above the break point.
- **Left Curve / Right Curve:** the shape of the change. − lowers, + raises. LIN is linear, EXP gets steeper further away.
- **Rate Scaling:** makes the EG faster on higher keys, so higher notes decay sooner, as on a piano.

## 8. LFO / Pitch EG page

![Figure 10 LFO / Pitch EG page](images/lfo-pitch-eg.png)

### LFO

A slow oscillation that moves the pitch (vibrato) or the volume (tremolo).

- **Wave:** Triangle, Saw Down, Saw Up, Square, Sine, S&H (random steps).
- **Speed / Tempo:** the speed. Choosing a Tempo follows the DAW tempo (D = dotted, T = triplet). When there is no DAW tempo (as in the Standalone version), it follows Tempo on the Arp page (chapter 9).
- **Delay:** the time from the note start until the LFO comes in, fading in gradually.
- **PMD:** depth of pitch modulation, multiplied by **Pitch Sens** (0–7).
- **AMD:** depth of amplitude modulation. It has no effect on operators whose **AMS** (0–3) is 0.
- **Sync:** when on, the LFO restarts on every note.

### Controllers

| Input | Pitch | Amp |
|---|---|---|
| Mod wheel | Mod Wheel Pitch | Mod Wheel Amp |
| Aftertouch | Aftertouch Pitch | Aftertouch Amp |
| Breath controller (CC2) | Breath Pitch | Breath Amp |

All of them use the LFO. Pitch sets the vibrato depth, Amp the tremolo depth. Amp has no effect on operators whose AMS is 0.

- **Bend Range:** the pitch bend range (semitones, 0–12).
- **Stop and reset:** All Sound Off (CC120) stops the sound at once, including delay and reverb tails. Reset All Controllers (CC121) returns the wheels, breath, aftertouch, pitch bend and pedals to rest.

### Playing

- **Play Mode:**
  - **Poly:** play chords.
  - **Mono:** one note at a time, with a new attack on every note.
  - **Legato:** one note at a time; connected notes do not re-attack.
- **Glide Time:** the time to slide from one note to the next. 0 turns glide off.
- **Glide Mode:** Always glides every time; Fingered glides only on connected notes.
- **Master Tune:** the pitch of A4 (415–466 Hz, default 440 Hz).

### MPE

With an MPE keyboard you can use per-note pitch bend, pressure and slide.

- **MPE:** when on, channel 1 is the global channel and channels 2–16 carry one note each. It switches on automatically when the keyboard sends the MPE configuration message (MCM).
- **MPE Bend:** per-note pitch bend range (semitones, standard 48). Bend on the global channel uses Bend Range.
- **Slide:** how much slide (CC74) raises and lowers the modulators to change the brightness.
- The sustain pedal applies to all notes even when sent on channel 1.

### Pitch EG

Sets how the pitch changes after a note starts, with four Rates and Levels like the operator EGs. Level 50 is the original pitch; it moves up to ±4 octaves. Click the graph to edit it in the enlarged view (same as chapter 6).

### Tuning

You can play in tunings other than 12-tone equal temperament. The tuning is saved in the DAW project, not in the voice (see "Settings not saved in the voice" in chapter 4).

- **Tuning:** choose from 12-tone equal temperament, Just intonation (5-limit), Meantone (1/4 comma), Pythagorean, Werckmeister III, Kirnberger III, 24-EDO (quarter tones), 19-EDO and 31-EDO.
- **Root** (the box to the right of the tuning): just intonation and similar tunings sound pure in the key of this note.
- **Open .scl:** loads a Scala scale file.
- **Open .kbm / Remove .kbm:** loads a Scala keyboard mapping file, which sets the reference key and frequency, unmapped keys and so on.
- Key frequencies are kept within 1 Hz–20 kHz. A .kbm whose reference frequency is outside this range is not loaded.

![Figure 11 Keyboard with a tuning loaded](images/tuning-keyboard.png)

With a tuning other than 12-tone equal temperament, the Mini Keyboard keys are tinted by how far they are from 12-tone equal temperament: reddish when higher, bluish when lower.

## 9. Arp page (arpeggiator)

![Figure 12 Arp page](images/arp.png)

Plays the chord you hold as a pattern of single notes. Turn it on with **On** at the top left. The **Arp** page tab is orange while it is on.

| Knob | What it does |
|---|---|
| **Mode** | Order of the notes: Up, Down, Up/Down, Played (the order you pressed them), Random, or Chord (all of them on every step) |
| **Range** | How many octaves the pattern climbs |
| **Rate** | Length of one step (T = triplet) |
| **Latch** | Keeps playing after you let go. The next chord replaces it |
| **Length** | Number of steps before the pattern repeats (1–32) |
| **Swing** | Delays every second step |
| **Tempo** | Tempo. In a DAW, AD-6 follows the DAW's tempo and this knob is not used |

### Drawing the steps

Draw in the four lanes with the mouse.

| Lane | What it sets |
|---|---|
| **VEL** | How hard the note is played |
| **GATE** | How long the note is. At the very top it becomes a Tie, joined to the next step |
| **OCT** | Octave up or down (-2 to +2) |
| **STEP** | Play or rest |

- Click a step number to end the pattern there.
- Double-click in VEL, GATE or OCT to reset one step.
- **Reset Steps** resets every step.

### Good to know

- While your DAW plays, the pattern keeps to the beat of the song. When it is stopped, and in the Standalone version, the pattern starts the moment you play.
- While the arpeggiator is on, the sustain pedal does not hold notes; it keeps the keys you let go in the pattern.
- With Play Mode on Legato and GATE set to Tie, only the pitch moves, without a new attack.
- In tunings that do not have 12 notes, Range and OCT move by one full scale (19 keys in 19-EDO).
- **Tempo** also drives the tempo-synced LFO, Tremolo and Delay in the Standalone version.
- The settings and the pattern are saved in the voice.
- Factory includes 16 voices that use the arpeggiator. Their names start with "Arp", and the **Arp** tag in the Library lists them. Just hold some keys to hear a phrase.

## 10. Scope page and Mini Scope

![Figure 13 Scope page](images/scope.png)

Shows the waveform and spectrum of the output.

- **2D / 3D:** 3D shows the last three seconds in depth, with the newest in front.
- **Span:** the time shown in the waveform: Auto (2 cycles), 2 / 5 / 10 / 20 / 50 ms.
- **Normalize:** enlarges the waveform to fill the frame, even for quiet sounds. The zoom factor is shown at the top right.
- **Freeze:** stops the display so you can study the waveform.
- **Spectrum:** hover to see the frequency of the nearest peak (in 2D).

The **Mini Scope** button keeps the waveform and spectrum at the bottom of the window on other pages too, which is handy while you shape a sound.

## 11. Effects page

![Figure 14 Effects page](images/effects.png)

The four effects run in this order: Tremolo → Chorus → Delay → Reverb. Effect settings are saved in the voice.

- **Tremolo:** choose volume modulation (Tremolo) or left-right panning (Auto-Pan). Set the speed with Rate or Sync, the depth with Depth, and the shape of the movement (smooth to nearly square) with Shape.
- **Chorus:** layers a modulated copy to widen the sound. Adjust with Rate, Depth and Mix.
- **Delay:** set the interval with Time or Sync. Feedback sets how much repeats, Tone how much treble is cut from the repeats, and Mix the level of the repeats. Ping-Pong alternates the repeats left and right.
- **Reverb:** shape the reverb with Pre-Delay, Size, Decay, Damping, Low Cut, Width and Mix.

Turning **FX** in the top area off disables the effects for every voice. Use it when you want to use your own effects in the DAW.

## 12. Managing voices (Library page)

### Voice files and banks

- Each voice is saved as one .hfm file (UTF-8 JSON).
- Folders inside the voice folder are **banks**. Voices placed directly in the voice folder are "Unsorted".
- The default voice folder is `Documents\Etudes ouvertes\AD-6\Voices`.
- If you move files in File Explorer, press "Rescan" to update the list.

![Figure 15 Library page](images/library.png)

### Finding and choosing

- Narrow the list by bank with BANK on the left, and by category, Osc (Analog / Digital / Hybrid) and tag with FILTER on the right.
  - Categories and Osc show voices matching any of the selected items; tags show voices that have all of them.
- The search box looks in names and comments.
- Click a column header to sort.
- Click a voice in the list, or choose with the Up / Down keys, to load it.
- If the current voice has unsaved edits, you are asked to choose "Save, then Load", "Discard and Load" or "Cancel".

### Saving

- **Save:** overwrites the open voice file. For a voice without a file, or a Factory voice, the Save As dialog opens instead.
- **Save As:** saves with a name, bank, category, tags and a comment.

![Figure 16 Save As dialog](images/save-as.png)

If a file with the same name exists, press "Save" again to overwrite it.

**Categories:** Brass, Strings, Woodwind, Pad, Keys, E.Piano, Organ, Bass, Lead, Bell, Mallet, Pluck, Percussion, FX, Other

**Standard tags:**

| On screen (English) | On screen (Japanese) |
|---|---|
| Bright | 明るい |
| Dark | 暗い |
| Soft | 柔らかい |
| Hard | 硬い |
| Fat | 太い |
| Thin | 細い |
| Metallic | 金属的 |
| Warm | 温かい |
| Punchy | アタック強め |
| Slow Attack | ゆっくり立ち上がる |
| Long Tail | 余韻長め |
| Evolving | 変化する |
| Mono | モノ |
| Unison | ユニゾン |
| Arp | アルペジオ |
| WIP | 作りかけ |

Tags are stored in files by their English names and shown in the display language. Tags you add yourself are shown as they are, without translation.

### Organizing

"Organize" above BANK opens the two-column organizer.

![Figure 17 Organizer](images/organizer.png)

- Choose a bank in each column and copy or move voices between them.
- Set or remove a category or tags on the selected voices at once.
- Delete the selected voices (they go to the Recycle Bin, or the Trash on a Mac).
- Create, rename and delete banks (only empty banks can be deleted).
- Add, rename and delete tags in the tag list. Renaming also rewrites the tags inside the voice files.
- "Back to List" returns to the Library list.

### Changing the voice folder

"Change Folder" lets you choose the voice folder or go back to the default location.

- The setting is shared by the Standalone version and the plug-in.
- Subfolders are read down to four levels. For very large folders (more than 5,000 voices, for example), reading stops partway and the list says it is partly shown.
- "Open Folder" opens it in File Explorer.

### Factory (bundled voices)

- On first launch, the bundled voices are written to `Documents\Etudes ouvertes\AD-6\Voices\Factory`. Factory stays in this location even if you change the voice folder.
- **When a new version changes a bundled voice, the Factory voice is overwritten.** Save voices you edit to another bank.
- Voices whose bundled version has not changed are left alone. Deleted voices are not written back. New voices are added.

## 13. DX7 voices (.syx)

### Opening and playing

Open a .syx (a 32-voice bank or a single voice) with "Load .syx" in the top area and pick a voice in the box to its right. It plays directly without creating files.

### Importing

"Import" above BANK on the Library page turns .syx voices into one .hfm file per voice.

![Figure 18 Import dialog](images/import.png)

- Choose the voices to import (Select All / Select None).
- Choose the destination: a new bank, an existing bank or Unsorted.
- Choose whether the oscillators are Analog or Digital.
- If files with the same names exist, choose "Add Number", "Overwrite" or "Cancel".
- Imported voices get the .syx file name as a tag. The category is left empty; set it in the organizer.
- A .syx whose checksum does not match is reported; the data may be damaged.

### Analog or Digital?

Choose with "As Analog / As Digital" in the top area ("Oscillator" when importing).

- Choose **Digital** for a sound close to the DX7.
- With **Analog**, the same voice sounds analog-like, slightly unsteady and thicker. Analog FB Mode is set to FB Phase.

### Differences from the DX7

AD-6 recreates the DX7's sound design, but differs from the original hardware in these points:

- **EG when replaying in Mono:** AD-6 restarts from 0 and crossfades from the previous note in about 5 ms. The hardware is thought to restart from the current level.
- **Maximum amplitude modulation depth:** the hardware value could not be confirmed from public sources, so about 60 dB is used as an approximation.
- **Analog FB Freq:** a mode the DX7 does not have. Choosing a .syx voice resets it to FB Phase.

## 14. Keyboard and computer keyboard

The **Mini Keyboard** button shows a keyboard at the bottom of the window. Click it with the mouse to play.

While the AD-6 window has keyboard focus, you can also play with your computer keyboard, even when the Mini Keyboard is hidden.

| Note | C | C♯ | D | D♯ | E | F | F♯ | G | G♯ | A | A♯ | B | C | C♯ | D | D♯ | E |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Lower row (from the Z note) | Z | S | X | D | C | V | G | B | H | N | J | M | , | L | . | ; | / |
| Upper row (one octave up) | Q | 2 | W | 3 | E | R | 5 | T | 6 | Y | 7 | U | I | 9 | O | 0 | P |

The lower row uses the Z row (black keys on the A row above it); the upper row uses the Q row (black keys on the number row above it).

- Choose the note of the Z key (C0–C6) with "PC Key" at the bottom left. While the Mini Keyboard is shown, the Left / Right arrow keys also move it by an octave.

## 15. Keyboard shortcuts

| Key | What it does | When |
|---|---|---|
| Z row, Q row, etc. | Play notes | While the AD-6 window has focus |
| Left / Right | Move the computer keyboard's octave | While the Mini Keyboard is shown |
| Up / Down | Choose a voice | On the Library page |
| Ctrl+Z | Undo | Always (in a text box, the text box's own undo) |
| Ctrl+Y / Ctrl+Shift+Z | Redo | Same as above |
| Esc | Close the enlarged view, Save As dialog or confirmation | While one is open |
| Shift + drag | Fine control | In the enlarged EG view |
| Right-click | Copy / paste menu | On an operator name |

**Using AD-6 in a DAW**

While the AD-6 window has focus, AD-6 receives the keys above and your DAW does not. If your DAW uses the same keys as shortcuts, click the DAW window first.

## 16. Troubleshooting

**No sound**

- DAW: check that the track's MIDI input is set to your keyboard.
- Standalone: choose the audio output and MIDI input under "Options" → "Audio/MIDI Settings..." at the top left.
- Check that Master and Volume in the top area are not too low, and that the carrier operators are on.

**The sound does not stop**

With **Latch** on in the Arp page, AD-6 keeps playing after you let go of the keys.

**A warning appears when opening AD-6, or it does not open on a Mac**

See "Windows warnings" in README.txt, or "Installation" on a Mac.

**The Library list is empty or only partly shown**

- Use "Change Folder" to check that the voice folder is correct.
- A very large folder is only partly shown. Choose a folder that contains just your voices.
- If you moved files in File Explorer, press "Rescan".

**A tuning file cannot be loaded**

The reason is shown to the right of Save As. A .kbm whose reference frequency is outside 1 Hz–20 kHz, or a .scl with a line that cannot be read as a number, is not loaded; the previous tuning stays in use.

**Where settings and voices are stored**

| What | Windows | Mac |
|---|---|---|
| Voices (default) | `Documents\Etudes ouvertes\AD-6\Voices` | `Documents/Etudes ouvertes/AD-6/Voices` |
| Settings (voice folder, language, window size, etc.) | `%APPDATA%\Etudes ouvertes\AD-6\settings.json` | `~/Library/Application Support/Etudes ouvertes/AD-6/settings.json` |
| Standalone audio and MIDI settings | `%APPDATA%\AD-6` | `~/Library/Application Support/AD-6.settings` |

**Bug reports and requests**

Please post them in the Issues of https://github.com/etudesouvertes/AD-6.

## Appendix A. Parameter list

<!-- PARAMS -->

## Appendix B. Version history

- 1.2.0: a Mac version (AU / VST3 / Standalone); on Windows, the features and the sound are the same as in 1.1.1
- 1.1.1: fixes for notes that could keep sounding after turning AD-6 off and on in the DAW, and for work during playback that could cause dropouts (on MIDI program changes, MPE configuration messages, SysEx and the like)
- 1.1.0: installer, arpeggiator, 3D view in the Scope, 16 arpeggiator voices; fixes, including five PC keyboard keys that did not play
- 1.0.0: first public release
