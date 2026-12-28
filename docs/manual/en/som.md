# Sound and music

<!-- arte: som 7 -->

`audio` creates sounds from numbers and notes, and plays WAV files. It belongs
to `mindstone` only: it does not exist in Stone Story.

```stonescript
var shot = audio.Frequencies([1800, 900, 380], 0.03)
var tune = audio.Notes(["A3", "C4", 0, ["C4", "E4", "G4"]], 0.2, "lead")
tune.loop = true
?loc.begin
  tune.Play()
?key = primaryBegin
  shot.Play()
```

Create each sound **once**, outside conditions that repeat, and call `Play()`
when you want to hear it. A `var` at the top of the script does that.

> [!NOTE]
> The examples that run inside these pages are silent. Copy the code to a file
> or to the app and run it there.

## Effects

| Use | Result |
|---|---|
| `audio.Tone(wave, hz, sec)` | a wave: `square`, `triangle`, `saw`, `sine` or `noise` |
| `audio.Frequencies(list, sec, [wave])` | each number plays for `sec` seconds at that frequency; 0 is a pause |
| `audio.Digits(digits, base, sec, [wave])` | each digit becomes `digit × base` Hz |

```stonescript
var coin = audio.Frequencies([988, 1319], 0.08)
var blast = audio.Tone("noise", 200, 0.4)
var pi = audio.Digits("314159", 100, 0.1)
```

Falling frequencies sound like a shot or a fall; rising ones, like a prize.
`Digits` accepts an integer or a text. A text keeps the zeros on the left and
long numbers.

## Notes and music

| Use | Result |
|---|---|
| `audio.Note(note, sec, [timbre])` | one note |
| `audio.Notes(list, sec, [timbre])` | a melody |
| `audio.NoteHz(note)` | the frequency of the note |

A note is a name, such as `"A4"`, `"C#5"` or `"Bb3"`, or the MIDI number, where
69 is the A of 440 Hz. They go from C0 to B8. The letters are the notes:

| C | D | E | F | G | A | B |
|---|---|---|---|---|---|---|
| do | re | mi | fa | sol | la | ti |

Each item of `Notes` lasts `sec` seconds and is:

| Item | Means |
|---|---|
| `"C4"` or `60` | a note |
| `["C4", "E4", "G4"]` | a chord, of 1 to 8 notes |
| `"-"` | continues the previous item, for long notes |
| `0` | silence |

```stonescript
var theme = audio.Notes(["C4", "-", "E4", "G4", "-", "-", 0, "C5"], 0.15, "pluck")
```

### Composing by playing

The [Piano](exemplos.md#piano) writes this code for you: play a melody, record
it, and take to your game the WAV file or the `audio.Notes([…])` ready to paste.

### Timbres

| Name | Sound |
|---|---|
| `chip` | old console; the default |
| `lead` | two slightly detuned saws, for melodies |
| `bass` | low, with one octave below |
| `pluck` | fades fast, like a plucked string |
| `pad` | comes in slowly, for backgrounds |
| `bell` | metallic |

They are electronic: none imitates an instrument. To create your own:

```stonescript
audio.AddSynth("whistle", "sine", 0.02, 0.1, 0.6, 0.2)
var signal = audio.Note("C6", 0.5, "whistle")
```

`audio.AddSynth(name, wave, attack, decay, sustain, release)`: the times are in
seconds, and the sustain goes from 0 to 1.

## WAV files

`audio.Load("sounds/door.wav")` reads a WAV of the project, with 8, 16, 24 or 32
bits, mono or stereo. The file is looked for in the
[same folders as `import`](arquivos.md#where-files-are-looked-for).

[`mindstone build`](distribuir.md) takes along by itself the WAVs written in
`audio.Load("…")`, and warns when the path is computed or the file is missing.

### Keeping sounds

`sound.Save("theme.wav")` writes a WAV in the game's data folder, and
`audio.Load` finds it there. The name ends in `.wav` and has no folders.

| Use | Result |
|---|---|
| `sound.Save(name)` | writes it; a file with the same name is replaced |
| `audio.Files()` | the names of the saved sounds, in order |
| `audio.Rename(from, to)` | changes the name; `false` if `from` does not exist or `to` already does |
| `audio.Delete(name)` | deletes it; `false` if it does not exist |
| `sound.Export(name)` | opens the system's save screen, for the player to choose where the WAV goes |

`Export` returns `true` if there is such a screen: on Android, in the window on
a computer and in the browser, which downloads the file. In the terminal it
returns `false`. The game never learns where the file went, nor whether the
player gave up.

## Joining sounds

`audio.Mix(list)` makes a single sound out of several. Each item is
`[sound, start]` or `[sound, start, length]`, in seconds:

```stonescript
var kick = audio.Frequencies([160, 90, 50], 0.04, "sine")
var hat = audio.Tone("noise", 9000, 0.05)
var beat = audio.Mix([[kick, 0], [hat, 0.25], [kick, 0.5], [hat, 0.75, 0.02]])
?loc.begin
  beat.Play()
```

The result is what you would hear playing each one at its time, with the
`volume`, `pan` and `pitch` of each sound. A sound in a `loop` needs the length.
The limit is 3 minutes.

## Controlling a sound

| Member | Meaning |
|---|---|
| `sound.Play()` | plays; again, plays on top |
| `sound.Stop()` | stops every time it is playing |
| `sound.playing` | whether it is playing |
| `sound.volume` | from 0 to 1 |
| `sound.pan` | from -1, left, to 1, right |
| `sound.pitch` | from 0.1 to 10; 2 is twice as fast and one octave higher |
| `sound.loop` | repeats until `Stop()` |
| `sound.length`, `sound.rate`, `sound.bits`, `sound.channels` | seconds, samples per second, 8/16/32 and channels |

`volume`, `pan`, `pitch` and `loop` also change what is already playing.

For the whole game:

| Use | Meaning |
|---|---|
| `audio.volume` | overall volume, from 0 to 1 |
| `audio.Stop()` | stops everything |
| `audio.available` | `false` if there is no sound output |

## The wave, number by number

| Use | Result |
|---|---|
| `audio.FromSamples(list, rate, bits)` | the numbers are the wave itself |
| `sound.Samples()` | the numbers of a sound |
| `sound.Convert(bits, [rate])` | a new sound with 8, 16 or 32 bits |

With 8 bits the numbers go from 0 to 255; with 16, from -32768 to 32767; with
32, from -1 to 1. The rate goes from 1000 to 192000 samples per second.

```stonescript
var wave = []
for i = 0..7999
  wave.Add(math.Sin(i * 0.3) * (8000 - i) / 8000)
var drop = audio.FromSamples(wave, 8000, 32)
```

Converting to 8 bits makes the sound rougher, as in old consoles.

## Limits

- Frequencies from 0 to 22050 Hz.
- Up to 60 seconds per generated sound, 3 minutes in `audio.Mix` and about 3
  minutes in stereo per file.
- 32 sounds at the same time. With all of them busy, the oldest one that is not
  in `loop` goes.
- Bluetooth headphones and speakers delay the sound of any app, some more than
  others, and the game cannot remove that delay. To play in time, use wired
  headphones or the speaker.

## Where there is sound

| Where | Sound |
|---|---|
| Android | yes; it pauses when the game leaves the screen |
| Window and terminal on Windows, macOS and Linux | yes |
| Browser | yes, after the first click, touch or key |
| Console, and a `mindstone` built without the window | no |
| Inside a [stage](animacao.md#stages-uiaddstage) | no |

Without a sound output the game runs the same, silent. To write to a WAV what a
game would play, use
[`--frames N --audio FILE`](linha-de-comando.md#testing-without-a-screen).

The [sounds](exemplos.md#sounds) example is a board of effects with a tune in
the six timbres. In [Lua](lua.md), use `stone.audio.Tone("sine", 440, 1):Play()`.
