# ScaleView (VST3 / AU / CLAP)

**Branches.** `main` is the plugin. The REAPER script it is ported from is the
`reaper` branch; the two share no history and are never merged into each other.

A JUCE plugin drawing a 2:1 icon: the twelve pitch classes as circles, five
black keys over seven white, with the notes of the selected scale lit, the
notes being played ringed, and the chord being held named underneath. It passes
audio and MIDI through untouched and exists to be looked at.

| | |
| --- | --- |
| `Source/ScaleModel.h` | Scales, roots, the spelling engine and chord naming. **No JUCE, no host** - keep it that way, it is what makes the musical core testable in seconds. |
| `Source/HeldNotes.h` | What is sounding (channels, the sustain pedal) and when a chord has settled. **No JUCE, no host**; Kalibre's built-in ScaleView uses the same file. |
| `Source/PluginProcessor.*` | Passthrough, note tracking, state |
| `Source/PluginEditor.*` | The icon, its two menus, the 60Hz look |
| `Tests/TestScaleModel.cpp` | The musical core. No JUCE. |
| `Tests/TestChordCases.cpp` | Pro's `tests/chord_cases.tsv`, copied byte for byte: port a naming change, then copy the file. No JUCE. |
| `Tests/TestProcessorMidi.cpp` | The MIDI path, state round trip, editor paint. Needs JUCE. |

## Working in this repo

```sh
# model tests only - no JUCE downloaded, a couple of seconds
cmake -B build-tests -DSCALEVIEW_BUILD_PLUGIN=OFF && cmake --build build-tests
ctest --test-dir build-tests --output-on-failure

# everything, including the plugin and the JUCE-linked tests
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build
ctest --test-dir build --output-on-failure
```

- **When fixing a bug, confirm the new test fails on the old code first.** A
  test that passes against the bug is worthless.
- The editor can be rendered headlessly - no X server, no host. The processor
  test paints it into an image and asserts the rings are drawn; set
  `SCALEVIEW_RENDER_TO=/path/out.png` to also write it out. That is how the
  README screenshot was made and how to eyeball a drawing change.
- Linux builds VST3, CLAP and Standalone, which is enough to verify everything
  but the AU. The AU can only be built on macOS with Xcode, and nothing here
  can sign anything.
- **The Mac plugins are built on CI** (`.github/workflows/build.yml`, from
  October 2026): every push builds the VST3, AU and CLAP universal on
  `macos-15`, runs every test binary, checks the AU's main type is `'aumf'`,
  ad-hoc signs each bundle, runs Apple's `auval` on the AU, and uploads
  `ScaleView-macOS.zip` with `docs/INSTALL-MAC.txt` inside. A `v*` tag also
  makes a Release. After pushing, check the run (GitHub MCP `actions_list` /
  `get_job_logs`). The user tests on an M1 Mac in REAPER.

## Traps, each of which cost time or nearly shipped broken

- **Do not set `AU_MAIN_TYPE`.** JUCE only chooses a type when the property is
  unset, and with `NEEDS_MIDI_INPUT TRUE` it chooses `kAudioUnitType_MusicEffect`
  - which is what makes Logic send MIDI to an effect at all. An earlier
  hardcoded `kAudioUnitType_Effect` would have validated cleanly and shown a
  permanently blank chord display in Logic. Check with
  `grep JucePlugin_AUMainType` in the generated `Defs.txt`: it must be `'aumf'`.
- **JUCE is pinned to 8.0.15 and the CLAP wrapper to a commit, not its 0.26.0
  release.** That release includes
  `juce_audio_processors/format_types/juce_LegacyAudioParameter.cpp`, a path
  JUCE dropped in 8.0.12 when it moved the file into the new headless module,
  so it will not compile against the pinned JUCE. The pinned commit handles
  both layouts. Bump the wrapper, not JUCE, if this breaks again.
- **JUCE's recommended warning flags are strict** - `-Wsign-conversion`,
  `-Wshadow`, `-Woverloaded-virtual`. Index `std::array` with `size_t`, and
  note that overriding only the float `processBlock` hides the double one:
  both are implemented here through one `passThrough` template, which also
  means 64-bit hosts work.
- **Audio thread rules.** `processBlock` must not allocate or lock. `HeldNotes`
  keeps each channel's keys and pedal in plain arrays only it touches, and
  publishes what is sounding as two `std::atomic<uint64>` masks (notes 0-63 and
  64-127) the editor reads, looking at 60Hz and repainting only on a change.
  Do not replace this with a callback from the audio thread.
- **The name waits, the rings don't.** `ChordSettle` names a chord once its
  notes have been still 50 ms, or 150 ms after they began to change. The tests
  pass their own time to `ScaleViewEditor::look`.
- **The pedals lift when the transport stops**, and on a panic: a clip cut short
  may never send its pedal-up, and a pedal stuck down would keep every note.
- **MIDI is read and passed on, never consumed** - the buffer is left alone so
  the plugin is transparent in a chain.
- **Plugin state is stored by name, not index** (`"Gb"`, `"Major"`, `"Teal"`),
  so reordering a table cannot repoint a saved choice. There is a test for the
  round trip.
- The editor keeps a fixed 2:1 aspect through its constrainer, and centres the
  icon in whatever space the host gives it.
- **Menu words are ScaleView Pro's**, which follow Apple's writing guidelines
  (ScaleView for REAPER's decision 0012, after Noterator's 0053): title-style
  items, a verb first where they act ("Clear Scale", "Choose a Random Scale",
  "Show Note Names"). Change a word in Pro first, then here. Text beyond ASCII
  goes through `juce::String::fromUTF8`. Scale, root and colour names and the
  chord symbols are not menu prose and stay as they are.

## Parity with the ReaScript

The ReaScript - the **`reaper` branch of this repository**, which until
October 2026 was the separate repository `KallumS/ScaleView-for-Reaper`
(`git fetch origin reaper`; the two branches share no history and are never
merged) - is the original, in Lua, and **ScaleView Pro
(`reascripts/ScaleView Pro.lua`) is the reference** - the user's word is that
it is the definitive chord detector. The musical core here is a port and
**must stay in step**: a naming change is made and measured in Pro first, then
ported here, and parity is checked against Pro's output, never the other way
round. The chord engine in `ScaleModel.h` is a line-for-line
port of that branch's, and every weight in it was arrived at by breaking a
test there - read its CLAUDE.md before touching one.

Parity is verified by **diffing output**, which is the technique to reuse rather
than eyeballing cases. Write a dumper on each side that prints one line per
case, run both, `diff`:

- **Spelling:** all 288 root/scale combinations, lit notes and every note name
  including the ones outside the scale. Byte-identical.
- **Chords:** 36,283 voicings with no scale selected - every distinct sonority
  from the Bach chorales, the Beethoven quartets, the Chopin mazurkas, the jazz
  standards vocabulary and every three-to-five-note pitch class set - plus
  1,679 voicings in each of ten keys including ones whose notes need double
  accidentals. Byte-identical, about 53,000 names.
- **The doubled-root bass rule:** a sweep cannot test it, because no voicing in
  one doubles a note. It went through 97,346 real voicings taken from the
  corpora - 51,248 of them doubling a pitch class - in six keys: 584,076 names,
  byte-identical.
- **Costing the fifth rather than guessing it.** The held ring is **always
  white**: making it depend on the circle underneath was tried and looked
  broken, because the ring is drawn outside the fill and so contrasts with the
  background rather than with the highlight.
- **October 2026: two changes ported from Pro** - an altered dominant on its
  own root keeps its alterations whatever the fifth (C7#5b9 is `Caug7b9`, not
  `A#min9b5/C`), and a draw at equal cost and key fit goes to the reading with
  no slash before the commoner quality (C D G Bb over C is `C7sus2`). Diffed
  against `ScaleView Pro.lua` at `f9e2691`: 60,212 voicings - the 17,688
  sweep, every one- and two-note chord, and all 37,106 distinct sonorities of
  music21's core corpus, doublings included - in no key and eight keys
  (C, Gb, F#, Cb major, A minor, D Dorian, Eb harmonic minor, Gb minor blues):
  541,908 names, byte-identical. The same rig against the *previous* Pro
  reports 1,231 differences, so it can see one.
- **October 2026: Starting Blocks decided which roots a chord can have**
  (Pro's `df4ea43`, its decision 0011; ported here in `b34d6f7`) - **and
  November 2026: it is gone again.** Pro reversed 0011 in `f13f8a6` (1.3.0):
  Blocks lists only complete chords, so a voicing with a note left out lost
  its root to a complete chord with the same notes (C D E G A B read
  `Amin11/C`, C D Bb `A#add9/C`). `b34d6f7` is reversed here, `Key` no longer
  carries the key's Blocks chords, and the five pins Pro added for the names
  0011 got wrong are in `TestScaleModel.cpp`. Diffed against Pro 1.3.0 over
  every one- to seven-note voicing on every bass, plain and with the bass or
  the top note doubled, in no key and seven keys: 427,776 names,
  byte-identical; the copy with the dictionary differs on 25,824 of them.
- **December 2026: Pro's 0015 and 0016** - a draw nothing else settles goes to
  the first root up from the key's own, not from C, and a scale's 3rd and 5th
  are found by letter, so they are right in the five-note scales. Diffed
  against Pro over 53,484 voicings, plain and with the bass or top note
  doubled, in no key and eleven keys, four of them on five- and six-note
  scales: 641,808 names, byte-identical. No name moved in C major or no key.
- **The four naming changes from the Scaler comparison** (dim9, two-note chords
  named by their third, the minor sixth against the half-diminished, and a
  third beating a shape with none): 82,478 voicings in six keys, **every
  two-note pair included**, byte-identical. A sweep of three-note-and-up
  voicings cannot reach the two-note rule at all.

The ReaScript's `tools/runner.lua` reads MIDI note numbers on stdin and writes
the name; a twenty-line C++ file doing the same against `chordName` is the other
half. Watch out for `Root::name` being `const char*`: comparing it to `argv[1]`
with `==` compares pointers, which cost a confusing five minutes.

## How the musical core works

Each scale carries `intervals` (semitones from the root) alongside
`letterSteps` (how many letter names each degree sits above the root letter).
A seven-note scale walks the letters in order, so each degree takes the next
letter and whatever accidental it then needs: C# major reads C# D# E# F# G# A# B#
while Db major, the same seven notes, reads Db Eb F Gb Ab Bb C. Scales that
cannot take one letter per degree keep their conventional spelling, so major
blues repeats a letter for its b3 and 3 and the diminished scales repeat one.

Chords are **read, not looked up**. A table is matched exactly, so a voicing it
does not hold reads out as a list of notes, and lengthening it never ends - a
chord is a quality with any number of tones stacked on top. The old table here
named 28% of all three-to-five-note voicings; this names all of them.

The symbol splits in two. The **third, fifth and seventh** are a closed
vocabulary - about thirty combinations, each with an agreed name - so that half
is a table, `coreRank`, ordered by how common the quality is. Everything above
it is **described**: whatever the core did not consume is read off as a sixth,
ninth, eleventh or thirteenth, altered or not. Every candidate root is costed
and the cheapest wins, where the cost covers how unusual the quality is, what
its extensions cost, and whether the root had to be named after a slash - which
is what keeps C E A as `Amin/C` rather than a C6 missing its fifth.

The bass is found separately from the root, which is what makes inversions come
out as slash chords. It is the lowest note sounding, with one exception
(`readAsRootPosition`): a root sounding in more than one octave that is a
first, third or fifth degree of the key reads as root position and loses the
slash, so E G C C is `C` rather than `C/E`. That is how Scaler reads a doubled
root, and it was the last disagreement with it. The rule can only ever remove a
slash, never invent one, and it leaves the cost model alone - the reading is
still chosen with the lowest note as the bass. The degrees come off the
selected scale (`Key::tonic`), so F A D D is `Dmin/F` in C major and `Dmin` in
D minor.

With no scale selected the naming assumes C major (`assumedKey`, and
`assumedTonic` for the rule above) rather than going quiet; the assumption is
invisible, because no circle lights and choosing C major explicitly gives
identical names.

`chordNoteName` is the one place the two spellings diverge on purpose. Circles
follow the key; a chord symbol is written with the eighteen spellings real keys
are built on, the ones in `roots`. Anything else falls back to a plain name
leaning the way the key does - the double accidentals Gb minor blues produces,
because nobody writes `Bbbmin`, and the theoretical spellings nobody builds a
chord on, B# among them.

**Simplify Note Names** is one function, `simplified()`, which overwrites a
key's twelve names with the plain sharp table and clears `usesFlats`. It is
applied in exactly one place - `PluginProcessor::getKey()` - so everything
downstream, circles and chord symbols alike, follows without knowing about it.
Which notes light and what the scale label says are unaffected, because both
come from the root and scale indices rather than from the names. Chord
*detection* is untouched by it; only the names it prints change.

## The house colour scheme

The colours come from a scheme the user is standardising across their projects;
**it is written out in full in the `reaper` branch's CLAUDE.md**, and this file
records only what the plugin has to honour.

Carriers: Accent `#FFF200` (`colourHeld`), Ground `#23272E` (`colourBackground`),
Ink `#14171C` (`colourNameLit`), Controls `#A9AFBA` (not used here yet).
`colourLabel` is `#BFC5CE` and `colourChord` is `#F2F4F7`, both ramp entries.

Two rules travel with it: every button needs `#14171C` ink, the unselected ones
included; and hover/held states are derived from the base by +/-18% toward white
and black rather than stored separately. The grey ramp's load-bearing property
is **R < G < B** on every entry - a neutral grey reads flat beside the yellow,
so a new grey has to be picked from the ramp, not mixed.

`colourUnlit` and `colourNameUnlit` are a dark fill with light letters, where
the scheme's unchosen button is light with dark ink; inverting them would make
the notes outside the key the brightest thing in the icon, and that decision is
still open on the `reaper` branch. Since October 2026 both are ramp entries,
`#3A404A` and `#DDE1E7` (8.0:1; `#4D4F59` and `#9EA3B3` were 3.2:1), after
the `reaper` branch's decision 0013.

## Apple's HIG Foundations

Ported from the `reaper` branch's decision 0013 (its `docs/apple-hig-review.md`
is the review): every letter 7:1 on what it sits on; no text under
`minimumTextSize` (10 points), so a circle under `minimumNameRadius` shows no
name; **S** or **Return** opens the scale list and **O** the options
(`menuForKey`, a static function so the tests need no desktop), the editor
taking keyboard focus; and, which the ReaScripts cannot do, the editor is an
`image` to accessibility whose title is "ScaleView: <key>, playing <chord>",
so VoiceOver can read it. `TestProcessorMidi.cpp` checks each. Whether a host
passes S, O and Return to a plugin window, and whether VoiceOver reaches into
it, is the host's business and unverified.

**The final sweep** (21 October 2026, version 1.1.0, `docs/apple-hig-review.md`):
an unlit circle has a `#6D7581` rim (`colourEdge`, 3.2:1 on the background),
drawn as a filled circle under the fill so the only stroke is still the
played-note ring; the face is `pickFace(installed, systemFaces())` - Segoe UI
on Windows, JUCE's default elsewhere, because the Mac's San Francisco cannot
be named safely through `Font`; the menus, being JUCE's drawing, take
`MenuLook` - `#2A2F37` with a `#3A404A` edge, no stripes, words 7:1. New
code: every `Font` through `textFont()`, every text colour 7:1, every shape
that means something 3:1 on what it sits on.

## Environment

- `raw.githubusercontent.com` is reachable, so JUCE, CLAP, the VST3 SDK and
  Apple's developer docs can be fetched directly. `reaper.fm` and `juce.com`
  are blocked by the sandbox's egress proxy.
- A built CLAP can be checked without a DAW by `dlopen`ing it, resolving
  `clap_entry`, and walking the factory - the same thing a host does when
  scanning. That caught nothing so far but proves the module is well formed.
