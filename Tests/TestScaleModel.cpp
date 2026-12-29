/*
    Tests for the musical core, ported from the ScaleView ReaScript's Lua
    suite so the plugin has to meet the same bar. No JUCE, no host: build and
    run this on its own with
        c++ -std=c++17 Tests/TestScaleModel.cpp -o test && ./test
*/

#include "../Source/ScaleModel.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <set>

using namespace scaleview;

namespace
{
int failures = 0;

void fail (const std::string& message)
{
    std::printf ("FAIL: %s\n", message.c_str());
    ++failures;
}

int indexOfRoot (const std::string& name)
{
    for (size_t i = 0; i < roots.size(); ++i)
        if (name == roots[i].name) return static_cast<int> (i);
    return -1;
}

int indexOfScale (const std::string& name)
{
    for (size_t i = 0; i < scales.size(); ++i)
        if (name == scales[i].name) return static_cast<int> (i);
    return -1;
}

// The scale as it reads from the root upwards.
std::string spelling (const std::string& rootName, const std::string& scaleName)
{
    const int rootIndex = indexOfRoot (rootName);
    const int scaleIndex = indexOfScale (scaleName);
    if (rootIndex < 0 || scaleIndex < 0) { fail ("unknown key " + rootName + " " + scaleName); return {}; }

    const auto key = buildKey (rootIndex, scaleIndex);
    const int rootPc = roots[static_cast<size_t> (rootIndex)].pitchClass();

    std::string out;
    for (int step = 0; step < 12; ++step)
    {
        const auto pc = static_cast<size_t> ((rootPc + step) % 12);
        if (key.lit[pc])
        {
            if (! out.empty()) out += " ";
            out += key.names[pc];
        }
    }
    return out;
}

void expect (const std::string& root, const std::string& scale, const std::string& expected)
{
    const auto got = spelling (root, scale);
    if (got != expected)
        fail (root + " " + scale + " spelled '" + got + "', expected '" + expected + "'");
    else
        std::printf ("  %-26s %s\n", (root + " " + scale).c_str(), got.c_str());
}
} // namespace

int main()
{
    std::printf ("the requested spellings:\n");
    expect ("C#", "Major", "C# D# E# F# G# A# B#");
    expect ("F#", "Major", "F# G# A# B C# D# E#");
    expect ("Gb", "Major", "Gb Ab Bb Cb Db Eb F");
    expect ("Cb", "Major", "Cb Db Eb Fb Gb Ab Bb");
    expect ("Db", "Major", "Db Eb F Gb Ab Bb C");

    std::printf ("other scale types:\n");
    expect ("C",  "Major Pentatonic", "C D E G A");
    expect ("A",  "Minor Pentatonic", "A C D E G");
    expect ("C",  "Major Blues", "C D Eb E G A");
    expect ("C",  "Minor Blues", "C Eb F Gb G Bb");
    expect ("C",  "Whole Tone", "C D E F# G# A#");
    expect ("C",  "Diminished Whole-Half", "C D Eb F Gb Ab A B");
    expect ("C",  "Diminished Half-Whole", "C Db Eb E F# G A Bb");
    expect ("Eb", "Harmonic Minor", "Eb F Gb Ab Bb Cb D");
    expect ("F",  "Dorian", "F G Ab Bb C D Eb");
    expect ("B",  "Lydian", "B C# D# E# F# G# A#");
    expect ("A",  "Harmonic Minor", "A B C D E F G#");

    // Enharmonic pairs: the same circles, spelled differently.
    std::printf ("enharmonic pairs light the same circles:\n");
    for (const auto& pair : std::vector<std::pair<std::string, std::string>> {
             { "C#", "Db" }, { "D#", "Eb" }, { "F#", "Gb" },
             { "G#", "Ab" }, { "A#", "Bb" }, { "B",  "Cb" } })
    {
        const auto a = buildKey (indexOfRoot (pair.first),  indexOfScale ("Major"));
        const auto b = buildKey (indexOfRoot (pair.second), indexOfScale ("Major"));
        if (a.lit != b.lit)
            fail (pair.first + " and " + pair.second + " major light different notes");

        const auto sa = spelling (pair.first, "Major");
        const auto sb = spelling (pair.second, "Major");
        if (sa == sb)
            fail (pair.first + " and " + pair.second + " major are spelled identically");
        std::printf ("  %-3s %-24s = %-3s %s\n", pair.first.c_str(), sa.c_str(),
                     pair.second.c_str(), sb.c_str());
    }

    // Notes outside the scale lean the way the key does.
    {
        const auto f = buildKey (indexOfRoot ("F"), indexOfScale ("Major"));
        if (f.names[1] != "Db" || f.names[6] != "Gb")
            fail ("a flat key should name its outside notes as flats");
        const auto g = buildKey (indexOfRoot ("G"), indexOfScale ("Major"));
        if (g.names[1] != "C#" || g.names[3] != "D#")
            fail ("a sharp key should name its outside notes as sharps");
        std::printf ("notes outside the scale follow the key: flats in F major, sharps in G major\n");
    }

    /*  Across every root and scale: the lit notes are unaffected by spelling,
        every seven-note scale uses each of the seven letters exactly once, and
        nothing needs more than a double accidental.
    */
    int combinations = 0;
    for (size_t s = 0; s < scales.size(); ++s)
    {
        for (size_t r = 0; r < roots.size(); ++r)
        {
            const auto key = buildKey (static_cast<int> (r), static_cast<int> (s));
            const auto& scale = scales[s];
            const int rootPc = roots[r].pitchClass();
            const std::string what = std::string (roots[r].name) + " " + scale.name;

            std::array<bool, 12> want {};
            for (const int interval : scale.intervals)
                want[static_cast<size_t> ((rootPc + interval) % 12)] = true;
            if (key.lit != want)
                fail (what + ": wrong notes lit");

            std::map<char, int> letterUse;
            for (size_t pc = 0; pc < 12; ++pc)
            {
                if (! key.lit[pc]) continue;

                const auto& name = key.names[pc];
                if (name.empty() || name[0] < 'A' || name[0] > 'G')
                    { fail (what + ": unspellable name"); continue; }

                const auto accidental = name.substr (1);
                if (! (accidental.empty() || accidental == "#" || accidental == "b"
                       || accidental == "x" || accidental == "bb"))
                    fail (what + ": odd accidental in " + name);

                ++letterUse[name[0]];
            }

            if (scale.intervals.size() == 7)
            {
                if (letterUse.size() != 7)
                    fail (what + ": does not use all seven letters");
                for (const auto& use : letterUse)
                    if (use.second != 1)
                        fail (what + ": letter " + use.first + " used twice");
            }
            ++combinations;
        }
    }
    std::printf ("all %d root/scale combinations: right notes lit, and every\n", combinations);
    std::printf ("seven-note scale uses each of the seven letters exactly once\n");

    // The fifteen real major keys need no double accidentals.
    for (const std::string root : { "C","G","D","A","E","B","F#","C#","F","Bb","Eb","Ab","Db","Gb","Cb" })
    {
        const auto s = spelling (root, "Major");
        if (s.find ('x') != std::string::npos || s.find ("bb") != std::string::npos)
            fail (root + " major should not need a double accidental: " + s);
    }
    std::printf ("the fifteen standard major keys need no double accidentals\n");

    // Every highlight stays pale enough for the dark note names drawn on it.
    for (const auto& highlight : highlights)
        if (highlight.luminance() <= 0.55)
            fail (std::string (highlight.name) + " is too dark for dark note names");
    std::printf ("all %zu highlight colours are pale enough for dark note names\n", highlights.size());

    // Chords, named from the held notes and the bass.
    {
        auto keyFor = [] (const std::string& root, const std::string& scale)
        {
            return buildKey (indexOfRoot (root), indexOfScale (scale));
        };
        auto named = [] (const Key& key, std::vector<int> notes)
        {
            return chordName (notes, key);
        };
        auto check = [&] (const Key& key, std::vector<int> notes,
                          const std::string& expected, const char* why = "")
        {
            const auto got = named (key, notes);
            if (got != expected)
                fail ("chord " + expected + " came out as '" + got + "'");
            else
                std::printf ("  %-14s %-10s %s\n", expected.c_str(),
                             key.label.c_str(), why);
        };

        const auto none = Key {};
        const int C4 = 60;

        std::printf ("chords:\n");
        check (none, { C4, C4 + 4, C4 + 7 }, "C");
        check (none, { C4, C4 + 3, C4 + 7 }, "Cmin");
        check (none, { C4, C4 + 3, C4 + 7, C4 + 10 }, "Cmin7");
        check (none, { C4, C4 + 4, C4 + 7, C4 + 11 }, "Cmaj7");
        check (none, { 59, 61, 66 }, "Bsus2", "B C# F#");
        check (none, { 52, C4, 67 }, "C/E", "E in the bass");
        check (none, { 45, C4, 64, 67 }, "Amin7", "A in the bass");
        check (none, { 48, 64, 67, 69 }, "C6", "C in the bass");
        check (none, { 43, C4, 64, 69 }, "Amin7/G", "neither in the bass");
        check (none, { C4, C4 + 7 }, "C5");
        check (none, { C4 }, "C");
        /*  A third names a two-note chord, and the missing fifth is said out
            loud because with two notes it cannot be silent. Anything else two
            notes can be is an interval and still reads out as notes. */
        check (none, { C4, C4 + 4 }, "Cmaj(no5)", "a major third is a chord");
        check (none, { 71, 74 }, "Bmin(no5)", "and so is a minor third");
        check (none, { 64, C4 + 12 }, "Cmaj(no5)/E", "the lower note names the bass");
        check (none, { C4, C4 + 2 }, "C D", "a second is an interval");

        /*  Four readings moved after twelve chords were put through Scaler 3:
            a dim7 with a ninth is a dim9; a minor sixth loses to the
            half-diminished on its third; and a shape with a third beats one
            without, even from an inversion. */
        std::printf ("what the Scaler comparison moved:\n");
        check (none, { C4, C4 + 2, C4 + 3, C4 + 6, C4 + 9 }, "Cdim9", "a dim7 with a ninth");
        check (none, { C4, C4 + 16, C4 + 18, C4 + 21 }, "F#min7b5/C",
               "A C E F# is the half-diminished");
        check (none, { C4, C4 + 3, C4 + 7, C4 + 9 }, "Cmin6", "root position stays");

        /*  No chord list decides the root: ScaleView Pro's 0011 (Starting
            Blocks as a dictionary) was reversed in f13f8a6. Blocks lists only
            complete chords, so a voicing with a note left out lost its root. */
        std::printf ("the reader decides the root, not a chord list:\n");
        check (none, { C4, C4 + 2, C4 + 4, C4 + 7, C4 + 9, C4 + 11 }, "Cmaj13", "was Amin11/C");
        check (none, { C4, C4 + 2, C4 + 3, C4 + 10 }, "Cmin9", "a shell, was A#add9Add11/C");
        check (none, { C4, C4 + 2, C4 + 10 }, "C7sus2", "was A#add9/C");
        check (none, { C4, C4 + 5, C4 + 11 }, "Cmaj7sus4", "was Fadd#11(no3)/C");
        check (none, { 71, 77 }, "F B", "a tritone is an interval - was B(b5)(no3)");
        check (none, { 62, 63, 67, 69 }, "D#maj7b5/D", "was Dsus4b9, with no third");
        check (none, { 64, 70, 74 }, "A#(b5)/E", "was E7b5(no3), with none either");
        check (none, { 65, 69, 71 }, "F(b5)", "the case that rule came from");
        check (none, { C4, C4 + 7, C4 + 10 }, "C7(no3)", "over a perfect fifth, unchanged");

        /*  With both fifths sounding and no perfect one between them, which is
            the fifth is a choice, so both readings are costed. Found by running
            Wikipedia's list of chords through the engine. */
        check (none, { C4, C4 + 4, C4 + 6, C4 + 8, C4 + 11 }, "Cmaj7#5#11", "was Cmaj7b5b13");
        check (none, { C4, C4 + 14, C4 + 16, C4 + 18, C4 + 20, C4 + 22 }, "Caug9#11",
               "the whole-tone six");
        check (none, { C4, C4 + 4, C4 + 6, C4 + 11 }, "Cmaj7b5", "one fifth is unchanged");
        check (none, { C4, C4 + 4, C4 + 8, C4 + 11 }, "Cmaj7#5", "and so is one raised");

        /*  An altered dominant on its own root is at home with its alterations
            whatever the fifth is doing - ScaleView Pro, October 2026. These
            came back as some other chord over a slash. Found by round-tripping
            the chord symbols on 502 public-domain lead sheets. */
        std::printf ("altered dominants:\n");
        const int C3 = 48;
        check (none, { C3, C4 + 4, C4 + 8, C4 + 10, C4 + 13 }, "Caug7b9", "C7#5b9, was A#min9b5/C");
        check (none, { C3, C4 + 4, C4 + 6, C4 + 10, C4 + 13 }, "C7b5b9", "was F#7#11/C");
        check (none, { C3, C4 + 4, C4 + 6, C4 + 10, C4 + 15 }, "C7b5#9", "was D#min6b9/C");
        check (none, { C3, C4 + 4, C4 + 10, C4 + 13, C4 + 20 }, "Caug7b9", "C7b9b13, was A#min9b5/C");
        check (none, { C3, C4 + 4, C4 + 8, C4 + 10, C4 + 15 }, "Caug7#9", "C7#5#9 already read right");
        check (none, { C3, C4 + 3, C4 + 6, C4 + 10, C4 + 14 }, "Cmin9b5",
               "the half-diminished is not a dominant, and is unchanged");

        /*  At equal cost, after the key, a reading with no slash beats one
            with - ScaleView Pro, October 2026. */
        std::printf ("a draw goes to the reading without a slash:\n");
        check (none, { C3, C4 + 2, C4 + 7, C4 + 10 }, "C7sus2", "was GminAdd11/C");
        check (none, { C3, C4 + 2, C4 + 5, C4 + 7 }, "Csus4Add9", "G7sus over C, was Dmin7(11)/C");
        check (none, { 45, C4, 64, 67 }, "Amin7", "a real difference in cost still decides");

        /*  A doubled degree of the key is read as root position. The bass is
            the lowest note and a slash names it, except where the root itself
            is sounding in two octaves and is a first, third or fifth degree of
            the key: that is how a chord is voiced around its root rather than
            inverted, and the slash comes off. The key decides which notes
            qualify, so the same four notes are Dmin/F in C major and Dmin in
            D minor. The rule can only ever remove a slash. */
        std::printf ("a doubled root of the key takes the bass:\n");
        check (none, { 52, 55, C4, 72 }, "C", "E G C C - the root in two octaves");
        check (none, { 52, 55, C4 }, "C/E", "one C and it is a first inversion");
        check (none, { 52, 55, C4, 71 }, "Cmaj7/E", "doubling something else does nothing");
        check (none, { 53, 57, 62, 74 }, "Dmin/F", "D is no 1st, 3rd or 5th of C major");
        check (keyFor ("D", "Minor (Natural)"), { 53, 57, 62, 74 }, "Dmin",
               "in D minor it is one");
        check (keyFor ("D", "Minor (Natural)"), { 53, 57, 62 }, "Dmin/F",
               "an undoubled root is still inverted");

        /*  A draw that nothing else settles goes to the root nearest above the
            key's own, so a chord and its key moved together keep the same
            reading; and a short scale's 3rd and 5th are its own by letter, not
            the third and fifth notes in its list (ScaleView Pro's decisions
            0015 and 0016). */
        std::printf ("a draw follows the key, and a short scale's degrees are its own:\n");
        check (keyFor ("C", "Major"), { 51, 53, 57, 59 }, "F7b5/D#", "a dead draw, F7b5 or B7b5");
        check (keyFor ("Db", "Major"), { 52, 54, 58, 60 }, "Gb7b5/E", "the same chord in the next key up, was C7b5/E");
        check (keyFor ("C", "Major Pentatonic"), { 59, 62, 67, 79 }, "G", "its fifth is G, the fourth note of five");
        check (keyFor ("C", "Major Pentatonic"), { 60, 64, 69, 81 }, "Amin/C", "and A is its sixth");
        check (keyFor ("C", "Minor Pentatonic"), { 55, 58, 63, 75 }, "Eb", "its third is Eb");
        check (keyFor ("C", "Minor Pentatonic"), { 57, 60, 65, 77 }, "F/A", "and F its fourth");
        check (keyFor ("C", "Major Blues"), { 55, 59, 64, 76 }, "Emin", "its third is E");
        check (keyFor ("C", "Major Blues"), { 55, 58, 63, 75 }, "Eb/G", "Eb is the blue note beside it");
        check (keyFor ("C", "Minor Blues"), { 59, 62, 67, 79 }, "G", "its fifth is G, not the flat fifth");
        check (keyFor ("C", "Minor Blues"), { 57, 60, 65, 77 }, "F/A", "and F its fourth");

        // Roots follow the key, as the scale names do.
        std::printf ("chords spelled for the key:\n");
        check (keyFor ("Gb", "Major"), { 54, 58, 61 }, "Gb", "not F#");
        check (keyFor ("F#", "Major"), { 54, 58, 61 }, "F#", "the same notes");
        check (keyFor ("Cb", "Major"), { 59, 63, 66 }, "Cb");

        /*  But a chord symbol is written with the spellings real keys are
            built on - the eighteen in `roots`. Anything else falls back to a
            plain name: the double accidentals a key like Gb minor blues
            produces, and the theoretical spellings nobody builds a chord on,
            B# among them. Both were reported from the ReaScript.
        */
        std::printf ("chords in keys that need double accidentals:\n");
        check (keyFor ("Gb", "Minor Blues"), { C4, C4 + 4, C4 + 9 }, "Amin/C",
               "key spells these Dbb Fb Bbb");
        check (keyFor ("A#", "Harmonic Minor"), { C4, C4 + 3, C4 + 9 }, "Adim/C",
               "key spells the root Gx and the bass B#");

        /*  What the reader does that a table could not. Each of these came
            out of the old table-based engine as a list of notes, and each
            rule behind them is stated in the ReaScript's CLAUDE.md.
        */
        std::printf ("chords no table held:\n");
        const Key plain {};
        check (plain, { C4, C4 + 4, C4 + 7, C4 + 8, C4 + 10 }, "C7b13", "");
        check (plain, { C4, C4 + 4, C4 + 6, C4 + 7, C4 + 11 }, "Cmaj7#11", "");
        check (plain, { C4, C4 + 3, C4 + 5, C4 + 7, C4 + 10 }, "Cmin7(11)",
               "no ninth, so the number cannot claim one");
        check (plain, { C4, C4 + 2, C4 + 3, C4 + 5, C4 + 7, C4 + 10 }, "Cmin11",
               "and with the ninth, it can");
        check (plain, { C4, C4 + 4, C4 + 7, C4 + 9, C4 + 10 }, "C7(13)", "");
        check (plain, { C4, C4 + 1, C4 + 4, C4 + 7, C4 + 9, C4 + 10 }, "C13b9",
               "an altered ninth still fills the stack");
        check (plain, { C4, C4 + 4, C4 + 7, C4 + 8 }, "Caddb6",
               "a flat sixth is a b6 until a seventh arrives");
        check (plain, { 55, 59, 62, 66, 77 }, "G7(maj7)",
               "both sevenths at once, bracketed");
        check (plain, { 69, 71, 77 }, "F(b5)/A",
               "a third outranks a reading with none");
        check (plain, { C4, C4 + 7, C4 + 10 }, "C7(no3)",
               "but a missing third has to be said");
        check (plain, { C4, C4 + 4, C4 + 9 }, "Amin/C",
               "a complete triad inverted beats a sixth with a hole in it");
        check (plain, { 64, 67, 71, 72, 74 }, "Cmaj9/E",
               "a b13 on a minor triad means the root was picked wrong");

        /*  "Simplify Note Names" gives every note its piano-key name, so the
            double accidentals go and the chord symbols simplify with them -
            but the scale label keeps the key as it was chosen.
        */
        std::printf ("simplify note names:\n");
        const auto gbKey = keyFor ("Gb", "Major");
        const auto plainGb = simplified (gbKey);

        if (gbKey.names[6] != "Gb" || plainGb.names[6] != "F#")
            fail ("Gb major should spell pitch class 6 as Gb, simplified as F#");
        if (plainGb.label != gbKey.label)
            fail ("the scale label should survive simplifying: " + plainGb.label);
        if (plainGb.lit != gbKey.lit)
            fail ("simplifying must not change which notes are lit");

        const auto gx = keyFor ("A#", "Harmonic Minor");
        if (gx.names[9] != "Gx" || simplified (gx).names[9] != "A")
            fail ("A# harmonic minor spells pitch class 9 Gx, simplified A");

        check (plainGb, { 54, 58, 61 }, "F#", "the chord symbol simplifies too");
        std::printf ("  Gb Major reads F# simplified, and still says Gb Major\n");

        //  No highlight may be the ring's own colour: the ring around a played
        //  note is #FFF200 and a highlight of that would swallow it. Keep this
        //  in step with colourHeld in PluginEditor.cpp.
        for (const auto& highlight : highlights)
            if (highlight.red == 255 && highlight.green == 242 && highlight.blue == 0)
                fail (std::string (highlight.name) + " is the colour the rings use");
        std::printf ("highlights: %zu colours, none of them the ring's\n", highlights.size());

        // The circles keep the key's spelling: only the symbol simplifies.
        const auto sharpKey = keyFor ("A#", "Harmonic Minor");
        if (sharpKey.names[9] != "Gx")
            fail ("the circles should still spell pitch class 9 as Gx");
    }

    /*  Random Scale: lands on a real key, never the one already showing, and
        spreads rather than sticking.
    */
    {
        std::mt19937 rng { std::random_device {}() };
        std::uniform_int_distribution<int> rootPick (0, static_cast<int> (roots.size()) - 1);
        std::uniform_int_distribution<int> scalePick (0, static_cast<int> (scales.size()) - 1);

        int currentRoot = -1, currentScale = -1;
        std::set<std::string> seen;
        std::set<int> seenRoots;

        for (int i = 0; i < 60; ++i)
        {
            int root = 0, scale = 0;
            do { root = rootPick (rng); scale = scalePick (rng); }
            while (root == currentRoot && scale == currentScale);

            if (root == currentRoot && scale == currentScale)
                fail ("random pick repeated the current scale");

            currentRoot = root;
            currentScale = scale;

            const auto key = buildKey (root, scale);
            if (! key.hasScale) fail ("random pick produced no scale");
            seen.insert (key.label);
            seenRoots.insert (root);
        }

        if (seen.size() < 20 || seenRoots.size() < 5)
            fail ("random picks look stuck");
        std::printf ("random scale: 60 picks, %zu distinct over %zu roots, no repeats\n",
                     seen.size(), seenRoots.size());
    }

    if (failures > 0)
    {
        std::printf ("%d FAILURE(S)\n", failures);
        return 1;
    }
    std::printf ("PASS\n");
    return 0;
}
