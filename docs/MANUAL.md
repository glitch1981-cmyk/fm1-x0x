# X0X

X0X turns the M-VAVE FM-1 into a stereo groovebox with three parts: a 909 drum machine, one
303 acid synthesizer with TB-3PO line generation, and a six-voice FM6 synthesizer. Each part has
its own pattern and can be arranged into a song. The parts share reverb, delay and master
processing.

New to X0X? Start with [Getting started](#s2). For a specific task, see [How do I…](#how-do-i).

## Contents

1. Install
2. Getting started
3. Controls
4. The screen
5. 909
6. 303
7. TB-3PO
8. FM6
9. Patterns
10. Song
11. Recording and motion
12. Effects
13. Mix and master
14. Settings and saving
15. MIDI and USB audio
16. Troubleshooting
17. Parameters
18. Credits

---

## 1. Install

Install the firmware with the X0X web installer in Chrome or Edge while the FM-1 is connected by
USB. The installer can also restore the official M-VAVE firmware. Installing firmware is at your
own risk; read the release notes before updating.

## 2. Getting started

When X0X starts, the 909 is selected and patterns are empty. Count white keys 1–16 from the left
and black keys 1–11.

1. Press black key 1 to select the bass drum. Press white keys 1, 5, 9 and 13.
2. Press PLAY. The kick plays on each beat.
3. Press black key 7 for clap, then white keys 5 and 13.
4. Press black key 9 for open hat, then white keys 3, 7, 11 and 15.
5. Turn ALGORITHM one click clockwise to 303. Press ARP, then OCT+ to generate a line.
6. Press EDIT to shape the 303. KNOB 1 changes cutoff; KNOB 2 changes resonance.
7. Turn ALGORITHM one more click to select FM6.
8. Press HOME. Hold SAVE and press white key 2 to copy pattern 1 to pattern 2. Release SAVE and
   press white key 2 to select the copy.
9. Turn ALGORITHM back to 909 and add a snare fill to pattern 2.
10. Press PLAY to stop, press HOME twice to open SONG, then enter 1, 1, 1, 2 on the white keys.
11. Press PLAY to hear the song. Press SAVE to store the project.

### The words

- A **part** is one of the three sound sources: 909, 303 or FM6.
- A **track** is one 909 drum voice.
- A **step** is one position in a pattern, usually a 16th note.
- A **pattern** (P1–P32) contains the steps for all three parts.
- A **song** is an ordered list of bars, each with a pattern selection for each part.
- **Knob motion** records parameter changes over time.
- A **p-lock** gives one step its own parameter value.
- **Probability** sets the chance that a step plays.

### How do I…

| Task | Do this |
|---|---|
| Select a part | Turn ALGORITHM. |
| Write a 909 beat | Choose a drum with a black key, then place hits with white keys. |
| Add an accent | Hold ENV and press a step's white key. |
| Generate a 303 line | Select 303, press ARP, then OCT+. |
| Edit a 303 note | Select 303, press SEQ, hold a step and turn KNOB 1. |
| Select FM6 | Turn ALGORITHM to FM6. |
| Make a pattern longer | Select 909 or 303, press SEQ and increase LENGTH. |
| Copy a pattern | Hold SAVE and press the destination white key. |
| Switch one part's pattern | Select the part and turn PRESETS. |
| Arrange a song | Press HOME twice, enter a pattern for each bar, then press PLAY. |
| Mute a part | On HOME, press black keys 1–3. |
| Mute one drum | On 909, hold HOME and press that drum's black key. |
| Change tempo | Hold HOME and turn SELECT. |
| Add swing | On HOME, turn KNOB 2. |
| Change a part's level or sends | Press LFO for PARTS, choose black key 1–3, then use the knobs. |
| Record knob movement | Press REC and move a knob while the pattern plays. |
| Set a p-lock | On EDIT, hold a step and turn a knob. |
| Save | Press SAVE. Autosave is on by default. |

---

## 3. Controls

- **MASTER** sets output volume.
- **SELECT** moves through pages and lists.
- **PRESETS** selects patterns for the current part.
- **ALGORITHM** selects 909, 303 or FM6.
- **OCT− / OCT+** move through pattern pages; in TB-3PO they mutate or generate a line.
- **KNOB 1–4** change the four values shown on the current page.
- **FX** opens shared effects.
- **SEL** opens the parameter list and confirms selections.
- **ENV** held with a step adds accent on the 909 and resets a parameter to its default when used with a knob.
- **LFO** opens the mixer.
- **EDIT** opens sound editing.
- **GLO** opens global settings.
- **HOME** opens pattern and song views.
- **SAVE** saves; holding it exposes pattern copy and clear actions.
- **ARP** opens TB-3PO for the 303.
- **SEQ** edits pattern steps and lengths.
- **PLAY/STOP** starts or stops playback.
- **REC** records notes or knob movement, depending on the current screen.

The black keys select 909 drum tracks, parts and mixer channels. The white keys select steps and
patterns. Hold a button briefly to see its help on screen.

## 4. The screen

The top line shows the selected part, pattern, tempo and playback or recording state. When a part
has more than 16 steps, it also shows the visible step range. The footer explains what the keys do
on the current screen.

The four knob labels show the parameter names. A value appears briefly when you turn a knob.
Pattern parameters are stored with the pattern; sound parameters belong to the instrument.

## 5. 909

The 909 has eleven voices:

| Key | Voice |
|---|---|
| 1 | Bass drum (BD) |
| 2 | Snare (SD) |
| 3–5 | Low, mid and high tom |
| 6 | Rim shot (RS) |
| 7 | Clap (CP) |
| 8 | Closed hat (CH) |
| 9 | Open hat (OH) |
| 10 | Crash (CR) |
| 11 | Ride (RD) |

The hats and cymbals use samples; the other voices are synthesized. The closed hat cuts off the
open hat.

Choose a drum with a black key, then press white keys to toggle its steps. Hold ENV while pressing
a step to add an accent. A pattern can be up to 64 steps long; use OCT+ and OCT− to view each
16-step page.

Press EDIT to change the selected voice. The kick has two pages; other voices have one. The KIT
page sets accent amount. DRIVE and DIST are in SEL's MORE list. Level, pan, reverb and delay are
on the 909 MIX page.

To mute one drum, hold HOME and press its black key. These per-drum mutes are not saved with the
pattern. The part mute on HOME is separate.

## 6. 303

The 303 has one sound and one pattern line. Press a white key to toggle a step. On SEQ, hold a
step and turn the knobs to set its note, gate length, accent and slide. A long note can span later
steps; ties continue the previous note without retriggering it.

Press REC to play the 303 from the keys and record what you play. With FREE PLAY enabled on the
SEQ page, the keys play without writing into the pattern.

On EDIT, TONE contains CUTOFF, RESO, ENVMOD and DECAY. VOICE contains ACCENT, WAVE, DRIVE and
SLIDE. SEL exposes additional settings such as TUNE, VOLUME, DRIVE TYPE and ACCENT DECAY.
SEQ sets LENGTH, RATE, DIRECTION and TRANSPOSE. The mixer sets level, pan and sends.

## 7. TB-3PO

TB-3PO generates 303 lines. Select 303 and press ARP.

- OCT+ generates a new line.
- OCT− mutates the current line.
- GENERATE sets density, accent, slide and octave range.
- SCALE sets root, scale and octave, and controls automatic mutation.

The seed and settings determine the generated line. You can edit the result on SEQ and change its
sound on EDIT.

## 8. FM6

FM6 is a six-voice, six-operator FM synthesizer part. It has its own pattern lane, MIDI channel,
mixer level, pan and effects sends. It shares the sequencer transport and master effects with the
909 and 303.

FM6 patches contain the complete operator configuration. Use the FM6 sound pages to select and
edit a patch when those controls are enabled in the current build. The patch is saved with the
project sound data.

## 9. Patterns

X0X has 32 patterns. Each pattern contains the 909, 303 and FM6 parts. Parts can have different
lengths and rates, so their steps can drift against one another. The 909 length defines the bar.

Press HOME to select a pattern with a white key. Hold SAVE and press a destination key to copy the
current pattern. To cue a pattern, hold HOME and press its key. A cue takes effect at the next bar.
Turn PRESETS while viewing a part to change only that part's pattern.

Hold SAVE and use REC when prompted to clear the selected part's pattern. CLEAR PATTERN in GLO
clears the whole pattern. Undo and redo are available from HOME.

### Length and rate

Press SEQ and set LENGTH and RATE for the selected part. The 909 and 303 support lengths up to
64 steps. OCT+ and OCT− move through 16-step pages. FM6 uses the same transport and pattern
selection.

### Mute parts

On HOME, black keys 1–3 mute or unmute the 909, 303 and FM6. Part mutes are separate from the
909's individual drum mutes.

## 10. Song

A song contains up to 192 bars. Each bar stores the pattern for each part, its mute state and a
repeat count.

Press HOME twice to open SONG. Press a white key to enter a pattern for the selected bar. Turn
KNOB 1 to select a bar; use the other controls to change the selected part's pattern, mute parts
or set the bar to repeat up to eight times. SEL opens INSERT BAR, DELETE BAR, LENGTH and CLEAR SONG.

Press PLAY on the SONG screen to play the arrangement. Press PLAY elsewhere to play the current
pattern. REC can record pattern and mute changes into the song as it plays.

## 11. Recording and motion

Press REC to record notes from the 303 keys or knob movement, depending on the current page.
Press REC again to stop recording.

Knob motion records parameter changes against the pattern timeline. A p-lock is a parameter value
that applies to one step: hold the step on EDIT and turn a knob. Probability sets how often a step
plays. A probability of 100% always plays; lower values make the step less certain.

Use undo and redo if a recording or edit is not what you intended.

## 12. Effects

All parts share one stereo reverb and one tape-style delay. Set each part's REV and DLY sends on
the mixer. Press FX to edit the effects.

- REVERB sets DECAY and TONE. SEL exposes low cut and return level.
- DELAY sets TIME, FEEDBACK, TONE and TAPE. SEL exposes low cut, return level and ping width.
- Delay time follows the tempo, including external MIDI clock.

## 13. Mix and master

Press LFO to open the mixer. PARTS contains the level, pan, reverb send and delay send for 909,
303 and FM6. Press a black key to select a part. 909 MIX contains the individual drum levels,
pans and sends. MASTER shows the output and compressor gain reduction.

The master controls are DRIVE, COMP, PUMP and FILTER. SEL opens the compressor details, pump
source, filter resonance, limiter and drive options. PUMP follows the 909 kick.

## 14. Settings and saving

Press GLO and turn SELECT to move through settings. ALGORITHM changes the selected value.

- CLOCK OUT sends MIDI clock, start and stop.
- NOTES OUT sends patterns as MIDI notes.
- 909, 303 and FM6 MIDI CH set each part's input and output channel; OFF disables that part's
  MIDI notes.
- MIX MIDI CH sets the channel for mixer, effects and master CCs.
- CC OUT controls outgoing knob and automation CCs.
- OUTPUT selects normal or louder headphone, line and USB output.
- USB AUDIO controls whether the MASTER knob also changes USB level.
- LIGHTS and THEME change the panel display.
- KEY SOUND controls auditioning while stopped or playing.
- AUTOSAVE saves after a period of inactivity. SAVE PROJECT saves immediately.
- CLEAR PATTERN clears all three parts in the current pattern.
- FACTORY RESET restores factory sounds and clears patterns, song and motion.

Press SAVE to save the project. With AUTOSAVE on, X0X also saves a few seconds after playback
stops and controls become idle. Use the backup page to keep a copy on your computer.

## 15. MIDI and USB audio

The FM-1 appears over USB as a MIDI device named X0X FM-1. The TRS MIDI IN jack works the same
way. Default input channels:

| Channel | Part |
|---|---|
| 10 | 909, using General MIDI drum notes |
| 2 | 303; overlapping notes slide and high velocity adds accent |
| 6 | FM6 |

X0X follows incoming MIDI clock automatically. Start, Stop and Continue are supported. CLOCK OUT
sends clock and transport; NOTES OUT sends the patterns as MIDI notes.

The 303 accepts its sound controls on its part channel. The 909 accepts per-voice tune, decay and
level controls, plus kit accent. The mixer, effects and master use MIX MIDI CH. CC OUT can send
manual knob changes, and ALL also sends knob motion and p-lock automation.

USB audio provides stereo output and input without an additional driver. The USB AUDIO setting
chooses whether the MASTER knob also changes USB output level.

## 16. Troubleshooting

- **A part is silent:** Check its part mute, mixer level, pattern selection and MIDI channel.
- **A 909 drum is silent:** Check the individual drum mute and the selected drum's level.
- **The 303 keys do not write steps:** Turn FREE PLAY off, or leave REC mode as appropriate.
- **The tempo follows another device:** Disconnect external MIDI clock or stop its transmission.
- **The FM-1 restarts:** Reduce the number of active voices or effects, then check the audio load
  on the PERFORMANCE screen. Keep a saved project backup before changing firmware.
- **The device does not start:** Use the installer recovery option or M-VAVE's official updater.

## 17. Parameters

909 sound parameters use 0–127 unless the screen shows another unit. Each drum's level, pan,
reverb and delay are on the mixer. Drive and distortion type are in SEL's MORE list.

| 909 voice | Main settings |
|---|---|
| BD | Tune, attack, decay, pitch depth, pitch, drive and distortion |
| SD | Tune, tone, snappy and decay |
| LT, MT, HT | Tune, decay and attack |
| RS | Level and tune |
| CP | Level, tune and tail |
| CH, OH | Decay and tune |
| CR, RD | Tune, level and decay |
| KIT | Accent amount |

303 settings include cutoff, resonance, envelope modulation, decay, accent, waveform, tune, volume,
drive type, slide and accent decay. FM6 sound data is stored as a complete patch containing the
operator settings.

## 18. Credits

X0X is free software under the GNU General Public License, version 3.

- The platform, hardware layer, USB, update loader, installer and storage come from Felucca by
  Leo Kuroshita (Hügelton Instruments).
- The 909 is based on 9W9 by athousanddetails; its hat and cymbal samples come from ER-99 by
  Matthew Cieplak.
- The 303 is based on schwung-303 and Open303 by Robin Schmidt.
- TB-3PO is based on schwung-tb3po.
- FM6 uses the Felucca FM6 engine and factory voice data.
- The reverb is by luchak. Fonts are Barlow Semi Condensed and Terminus.

M-VAVE and FM-1 are trademarks of their owners. TR-909 and TB-303 are Roland trademarks. X0X is
not affiliated with M-VAVE, Roland or Hügelton Instruments.
