# Études ouvertes RN-64 Manual

Version @VERSION@

## 1. Introduction

RN-64 is a drum kit synthesizer whose pads resonate with each other. Hit the kick and the snare wires rattle while the metal plates ring faintly. It uses no samples; every sound is calculated.

- **64 pads:** four banks (A to D) of 16. Every pad works the same way, and its knobs take it smoothly from drum skin to wood to metal plate.
- **Resonance:** all the pads are connected. **Resonance** sets how strongly.
- **Five built-in kits:** from an ordinary drum set to a 1980s kit and an all-metal one.
- **Rooms and gated reverb:** four room sounds and an abruptly cut reverb, set per pad.
- **Claps and flams:** one strike can sound several times.

**How to read this manual**

- To make a sound right away, read chapters 2 and 3.
- If you are new to sound design, try the steps in chapter 7.
- Names shown on the screen are written in **bold**.

## 2. Installing and uninstalling

### Requirements

- Windows 10 / 11 (64-bit)
- A CPU with AVX2 (most PCs since around 2015; RN-64 does not run without it)
- A DAW that hosts VST3 plug-ins. Without a DAW, you can play the Standalone version (RN-64.exe).
- A MIDI keyboard or drum pads (optional; you can also play with the mouse or your computer keyboard)

### Using the installer

1. Close your DAW.
2. Open `RN-64-@VERSION@-win64-setup.exe` and follow the steps. You can install only the VST3 plug-in or only the Standalone version.
3. Start your DAW and let it rescan plug-ins. "RN-64" appears as an instrument.

The Standalone version and this manual are in the Start menu under "Etudes ouvertes". Install a new version over the old one.

RN-64 is not code-signed, so Windows may show "Windows protected your PC" when you open it. If you trust where the file came from, click "More info" → "Run anyway".

### Using the zip

**VST3 plug-in**

1. Close your DAW.
2. Put `RN-64.vst3` in the folder below. Create the `Etudes ouvertes` folder if it does not exist, and allow administrator access if asked.

   `C:\Program Files\Common Files\VST3\Etudes ouvertes`

3. Start your DAW and let it rescan plug-ins.

`RN-64.vst3` is a folder. Do not take the file out of it; copy the folder as it is.

**Standalone version**

Put `RN-64.exe` anywhere you like and run it.

### Audio settings of the Standalone version

Choose the audio output and MIDI input under **Options** → "Audio/MIDI Settings..." at the top left of the window.

### Uninstalling

If you used the installer, uninstall RN-64 in Windows Settings → Apps → Installed apps. Your saved kits, pads and settings are kept.

If you used the zip, delete `RN-64.vst3` and `RN-64.exe`.

To remove the settings and saved kits too, delete the folders listed in chapter 11.

## 3. Making a sound

1. RN-64 opens with bank A of the **Factory Kit**. Click a pad to play it. The lower you click on the pad, the louder it is.
2. You can also use the computer keyboard. The keys are laid out like the pads on the screen.

   | Row | Keys |
   |---|---|
   | Top | 1 2 3 4 |
   | Second | Q W E R |
   | Third | A S D F |
   | Bottom | Z X C V |

3. Switch banks with the ← → keys or the **A B C D** buttons at the top.
4. Click the **Factory Kit** button at the top to choose another built-in kit.

In a DAW, click the RN-64 window once before playing with the keys.

**Hearing the resonance**

1. Press **M** (mute) on the kick pad. The kick itself goes silent.
2. Hit the kick. You now hear only the other pads, shaken by the kick.
3. Set **Resonance** at the top right to 0 % and hit it again: nothing sounds. At 100 % the resonance gets stronger.
4. Double-click **Resonance** to reset it, and press **M** again to bring the kick back.

## 4. The screen

![Figure 1. The whole screen](images/main.png)

| No. | Name | What it does |
|---|---|---|
| 1 | **A B C D** | Switches banks. A hidden bank turns red while it is ringing |
| 2 | Kit name | Saves and opens kits, and chooses a built-in kit (chapter 8) |
| 3 | Pads | Click to hit. Right-click only selects. The lines around the edge move with the vibration. **M** mutes the pad |
| 4 | **Pad...** | Saves, opens, copies and swaps the selected pad, and chooses a built-in sound (chapter 8) |
| 5 | Pad knobs | Shape the sound of the selected pad (chapter 5) |
| 6 | **MIDI** row | MIDI note, choke group (**Choke**) and output (**Out**) of the selected pad |
| 7 | **Repeat** | Keeps hitting the selected pad in time |
| 8 | Global knobs | Resonance and variation for the whole kit (chapter 6) |
| 9 | Room and gate types | The knobs below set the amount of room sound and the gate length (chapter 6) |
| 10 | **Hat Pedal** | Hi-hat pedal (chapter 9) |
| 11 | **About**, **JA / EN** | Version, license and the folder for saved files; language of the descriptions |

**Using the knobs**

| Action | Result |
|---|---|
| Drag | Change the value |
| Double-click | Reset to the default |
| Click the number below a knob | Type a value |
| Hover | Show what the knob does |

The default of a pad knob is the value of the Factory Kit sound at that position. **JA / EN** changes only the descriptions; the names of knobs and buttons are always in English.

**Repeat** helps while you shape a sound. Choose the interval (T means triplet) and the tempo on its right. In a DAW it follows the DAW's tempo. It is not saved with kits or the DAW project, stops when you close the window, and stays silent in offline renders.

## 5. Pad knobs

![Figure 2. Pad knobs](images/pad.png)

Select a pad to see its values.

### What you hit and how

| Knob | What it does |
|---|---|
| **Tune** | Pitch of the lowest resonance. For cymbals and hi-hats it acts as the size of the plate rather than a pitch (lower is larger) |
| **Material** | 0 % is a drum skin, the middle sounds like wood, 100 % is a metal plate |
| **Decay** | Length of the ring |
| **Tone** | How long the high resonances last. Higher is brighter, lower gets dull sooner |
| **Hardness** | Hardness of the beater. 0 % is a soft mallet, 100 % a hard stick |
| **Position** | Where you hit. 0 % is the centre, 100 % the edge |
| **Bend** | How far the pitch jumps up right after a hit. Harder hits bend more |
| **Wires** | Amount of snare wires. They also buzz when other pads shake this one |
| **Density** | How finely the resonances are layered. Higher gives a dense, cymbal-like sound and uses more CPU |
| **Shimmer** | How much high sound swells up after a hard hit |
| **Tube** | How much the air inside the shell sounds, as in congas and long tube drums |

### Resonance and volume

| Knob | What it does |
|---|---|
| **Send** | How much the pad takes part in the resonance. At 0 % it neither shakes others nor is shaken |
| **Mass** | Weight. Lighter pads are shaken more easily |
| **React** | How much hitting this pad boosts the resonance for a moment. No effect when **React** on the right is 0 % |
| **Level** | Volume. Turning it down does not change how much the pad shakes the others |
| **Pan** | Position between left and right |

### Room, gate and pedal

| Knob | What it does |
|---|---|
| **Room Send** | How much goes to the room |
| **Gate Send** | How much goes to the gated reverb. At 0 % there is none |
| **Gate Cut** | How much of the pad's own ring is cut off when **Gate Time** is up. Works even with **Gate Send** at 0 % |
| **Pedal** | How much **Hat Pedal** acts on this pad (chapter 9) |

### Several hits and air

| Knob | What it does |
|---|---|
| **Hits** | How many times one strike sounds (1 to 16). 2 to 4 are evenly spaced, like a flam. More hits get looser, like a crowd |
| **Spread** | Time from the first hit to the last. Does nothing when **Hits** is 1 |
| **Air** | How much of the sound is a burst of air. At 100 % it is only noise, like a hand clap. **Tune** sets its pitch, **Tone** its brightness and **Decay** its length |

### The MIDI row

- **MIDI Note:** the note that plays this pad. Pads with the same note play together.
- **Choke:** choke group. Hitting a pad stops the others with the same number. At first the three hi-hats are in group 1.
- **Out:** where the sound comes out (chapter 10).

Drag sideways to change them.

## 6. Global knobs

![Figure 3. Global knobs](images/global.png)

### Resonance

| Knob | What it does |
|---|---|
| **Resonance** | How strongly the pads resonate with each other. At 0 % they do not affect each other |
| **React** | How much the resonance opens only when you hit. At 0 % it stays constant. At 100 % it is closed until a hit opens it for a moment. No effect when **Resonance** is 0 % |
| **Bank Link** | How strongly banks A to D resonate with each other. At 0 % each bank resonates on its own |
| **Human** | How much each hit varies in place, hardness and strength. Timing is never changed |

### Room

There are four: **Small Room**, **Large Room**, **Small Church** and **Large Church**. They ring for about 0.4, 1, 3 and 6 seconds. **Room** sets the amount.

### Gated reverb

The abruptly cut reverb known from 1980s drums. Only pads with **Gate Send** turned up are affected.

- **Studio Gate:** a heavily compressed reverb that is suddenly cut off.
- **Digital Gate:** a level reverb that suddenly stops.
- **Gate Time:** the time from the hit until it is cut.

### Output

Overall volume.

## 7. Shaping sounds step by step

**Exercise 1: Turn a tom into a metal shell**

1. Right-click **Mid Tom** in bank A to select it, and press **Repeat** to keep it playing.
2. Slowly turn **Material** up to 100 %. The sound moves from skin to wood to metal.
3. Turn **Decay** up to about 2 seconds for a longer metallic ring.
4. Choose the pitch with **Tune**.

**Exercise 2: Put gated reverb on the snare**

1. Select **Snare** and set **Gate Send** to about 70 %.
2. On the right, compare **Studio Gate** and **Digital Gate**.
3. Set the length with **Gate Time**.
4. If the drum's own ring remains, turn up **Gate Cut**.

**Exercise 3: Turn the snare into a flam**

1. Select **Snare** and set **Hits** to 2.
2. Set **Spread** to about 25 ms for two slightly separated hits.
3. With **Hits** at 8 or more and **Spread** around 50 ms, it sounds like many people hitting together.

**Exercise 4: Taming too much resonance**

- If one pad rings too much, lower its **Send** or raise its **Mass**.
- If everything gets muddy, lower **Resonance** or **Bank Link**.
- If you want resonance only at the moment of a hit, raise **React** on the right.

Save the result with **Pad...** → "Save pad...".

## 8. Managing kits and pads

### Built-in kits

| Kit | Character |
|---|---|
| **Factory Kit** | The reference drum set |
| **Small Jazz** | Small drums tuned high, with soft ringing |
| **Big Rock** | Large drums in a large room |
| **Gated 80s** | Drums with gated reverb, and a hand clap |
| **Metal Room** | A kit of metal shells and plates |

They differ only in bank A and the global knobs. Banks B, C and D and the MIDI notes are the same, so you can change kits under the same performance.

### Saving and opening

- **Kit:** click the kit name → "Save kit..." to save all 64 pads and the global knobs in one file (`.rn64kit`).
- **Pad:** **Pad...** → "Save pad..." saves only the sound of the selected pad (`.rn64pad`). You can open it on any pad.
- At first, files go to `Kits` and `Pads` in `Documents\Etudes ouvertes\RN-64`. Files kept there can be chosen directly from the menus.

### Copying and swapping

1. Select the source pad and choose **Pad...** → "Copy pad".
2. Select another pad, then choose "Paste" or "Swap" from the same menu.

The sound, name, **Choke** and **Out** move. The MIDI note stays with the position.

### Built-in sounds

Choose single built-in sounds from **Pad...** → "Factory sounds". **Claps & Flams** holds two claps and three flams, which are found only there (Machine Clap is also in Gated 80s).

### Undo

"Undo last load, paste or swap" in either menu takes back one step. **Knobs you changed after loading also return to how they were before it.**

## 9. Playing

### MIDI

| MIDI | What it does |
|---|---|
| Note, velocity | Hits a pad. The default notes are in Appendix A |
| CC 4 | **Hat Pedal** (0 = open, 127 = closed) |
| CC 120 | Stops all sound |
| CC 121 | Returns **Hat Pedal** to open |

Note-off does not stop a sound; like real drums, it rings out. Any MIDI channel works.

### Hi-hat pedal

Pulling **Hat Pedal** down moves the sound smoothly from open to closed, even while the hat is ringing. Half-open, the cymbals rattle against each other.

- It acts on pads with **Pedal** turned up. At first that is only **Open Hat**.
- The "chick" of a pressed pedal does not play by itself. Play the **Pedal Hat** pad for it.
- The pedal position is not saved with kits or the DAW project.

## 10. In your DAW

- Every knob can be automated. Pad knobs are named by position, such as "A01 Tune".
- MIDI notes, **Choke** and **Out** cannot be automated.
- Your settings are saved in the DAW project. It opens with the same sound even without the kit file.

### Sending pads to separate tracks

1. Select a pad and set **Out** to one of Out 1 to 8.
2. In your DAW, route RN-64's extra outputs (all stereo) to separate tracks. How to do this depends on the DAW.

Room and gated reverb always come out of Main. Sound for an output the DAW does not use also comes out of Main. In the Standalone version, everything comes out of Main.

## 11. Troubleshooting

**No sound**

- In the Standalone version, check the audio output and MIDI input under **Options** → "Audio/MIDI Settings...".
- Check that **M** (mute) is off for the pad, and that **Level** and **Output** are not 0.
- If MIDI does not play, check that the note you send matches the pad's **MIDI Note**.

**Pads I did not hit are sounding**

- That is the resonance. Lower **Resonance**, or lower **Send** on the pads that should stay quiet.

**Dropouts or high CPU load**

- Use a larger audio buffer in your DAW or the Standalone version.
- Use fewer pads with high **Density**, or shorten **Decay**. Pads that have gone quiet stop using the CPU.

**The hi-hat pedal does nothing**

- Check that **Pedal** is turned up on that pad.
- Check that your drum pedal is set to send CC 4.

**Where settings and saved files are**

| Item | Location |
|---|---|
| Kits and pads (initial location) | `Documents\Etudes ouvertes\RN-64` |
| Settings (language of the descriptions) | `%APPDATA%\Etudes ouvertes\RN-64` |
| Audio and MIDI settings of the Standalone version | `%APPDATA%\RN-64` |

**Bug reports and requests**

Please use Issues at https://github.com/etudesouvertes/RN-64. It helps to include the RN-64 version (shown in **About**), your Windows version, and the name and version of your DAW.

## 12. License

RN-64 is free software released under the GNU Affero General Public License, version 3 (AGPLv3). You may use it free of charge, and modify and redistribute it. If you distribute a modified version, publish its source code under the same AGPLv3. It comes with no warranty.

Sounds and kits you make with RN-64 are yours to use freely.

The Études ouvertes logo is not covered by the AGPLv3 (© 2026 Études ouvertes. All rights reserved).

VST is a trademark of Steinberg Media Technologies GmbH.

## Appendix A. Pads (Factory Kit)

Shown as "MIDI note: name". The sounds in bank A change with the built-in kit.

<!-- PADS -->

## Appendix B. Parameters

Names as shown in the DAW, with range and default. Only pad "A01" is listed; every pad up to D16 has the same set.

<!-- PARAMS -->
