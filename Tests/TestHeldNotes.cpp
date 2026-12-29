/*
    Which notes are sounding - channels, the sustain pedal, panics - and when a
    chord has settled enough to name. No JUCE, no host.
*/

#include "../Source/HeldNotes.h"

#include <cstdio>
#include <vector>

using namespace scaleview;

namespace
{
int failures = 0;

void check (bool condition, const char* what)
{
    std::printf ("%s%s\n", condition ? "  " : "FAIL: ", what);
    if (! condition) ++failures;
}

struct Player
{
    HeldNotes held;

    void send (int status, int channel, int first, int second)
    {
        const std::uint8_t bytes[] { (std::uint8_t) (status | (channel - 1)), (std::uint8_t) first, (std::uint8_t) second };
        held.take (bytes, 3);
    }
    void on (int note, int channel = 1)      { send (0x90, channel, note, 100); }
    void off (int note, int channel = 1)     { send (0x80, channel, note, 0); }
    void pedal (int value, int channel = 1)  { send (0xb0, channel, 64, value); }

    std::vector<int> now() const
    {
        const auto [low, high] = held.sounding();
        std::vector<int> notes;
        for (int n = 0; n < 128; ++n)
            if ((n < 64 ? low : high) >> (n % 64) & 1) notes.push_back (n);
        return notes;
    }
    bool sounds (std::vector<int> notes) const { return now() == notes; }
};

ChordSettle::Notes notes (std::uint64_t n) { return { n, 0 }; }
} // namespace

int main()
{
    std::printf ("the sustain pedal:\n");
    {
        Player p;
        p.pedal (127);
        for (int n : { 60, 64, 67 }) p.on (n);
        for (int n : { 67, 64, 60 }) p.off (n);
        check (p.sounds ({ 60, 64, 67 }), "keys let go with the pedal down go on sounding");
        p.on (71);
        check (p.sounds ({ 60, 64, 67, 71 }), "and later notes join them");
        p.pedal (0);
        check (p.sounds ({ 71 }), "the pedal up leaves the keys still down");
        p.off (71);
        check (p.sounds ({}), "and with it up a key let go stops");

        p.on (60); p.pedal (127); p.off (60);
        check (p.sounds ({ 60 }), "a pedal pressed after the note catches it");
        p.on (60); p.pedal (0);
        check (p.sounds ({ 60 }), "a caught note played again is a key down when the pedal lifts");
        p.off (60);
        p.pedal (63); p.on (60); p.off (60);
        check (p.sounds ({}), "63 is up");
        p.pedal (64); p.on (60); p.off (60);
        check (p.sounds ({ 60 }), "64 is down");
        p.off (72);
        check (p.sounds ({ 60 }), "a note-off for a note never played adds nothing");
        p.send (0xb0, 1, 121, 0);
        check (p.sounds ({}), "reset all controllers lifts it");
    }

    std::printf ("channels:\n");
    {
        Player p;
        p.on (60, 1); p.on (60, 2); p.off (60, 1);
        check (p.sounds ({ 60 }), "one channel letting go leaves the other's note");
        p.off (60, 2);
        check (p.sounds ({}), "until it lets go too");
        p.pedal (127, 1); p.on (64, 2); p.off (64, 2);
        check (p.sounds ({}), "a pedal holds its own channel only");
        p.on (60, 1); p.on (67, 16); p.send (0xb0, 1, 123, 0);
        check (p.sounds ({ 67 }), "all notes off clears its own channel only");
        p.on (60, 1); p.off (60, 1);
        check (p.sounds ({ 67 }), "and forgets its pedal, so none is left stuck");
        p.send (0xb0, 16, 120, 0);
        check (p.sounds ({}), "so does all sound off");
    }

    std::printf ("stopping:\n");
    {
        Player p;
        p.pedal (127); p.on (60); p.on (64); p.off (60);
        p.held.liftPedals();
        check (p.sounds ({ 64 }), "the transport stopping lifts the pedal and keeps the keys down");
        p.on (127); p.on (0); p.on (63);
        check (p.sounds ({ 0, 63, 64, 127 }), "both ends of both halves");
        p.held.clear();
        check (p.sounds ({}), "clear clears");
        p.send (0xe0, 1, 0, 64); p.send (0xb0, 1, 1, 100);
        const std::uint8_t two[] { 0xc0, 5 };
        p.held.take (two, 2);
        check (p.sounds ({}), "other messages are ignored");
    }

    std::printf ("a chord settling:\n");
    {
        ChordSettle s;
        check (! s.look (notes (1), 0) && ! s.look (notes (3), 15) && ! s.look (notes (7), 30) && ! s.look (notes (7), 70),
               "a chord rolled on isn't named on the way");
        check (s.look (notes (7), 80) && s.settled() == notes (7), "it's named once, 50 ms after the last note");
        check (! s.look (notes (7), 500), "and not again");

        check (! s.look (notes (6), 1000) && ! s.look (notes (7), 1020) && ! s.look (notes (7), 1100),
               "a slip put right changes nothing");
        check (! s.look (notes (3), 2000) && ! s.look (notes (0), 2020) && s.look (notes (0), 2070) && s.settled() == notes (0),
               "keys lifted unevenly pass no names on the way");

        int named = 0;
        for (int t = 0; t <= 600; t += 20) named += s.look (notes ((std::uint64_t) (t / 20 + 1)), 3000 + t) ? 1 : 0;
        check (named >= 3, "notes that never stop changing are still named as they go");

        s.settleAt (notes (9));
        check (s.settled() == notes (9) && ! s.look (notes (9), 9000), "a window opened on notes sounding names them at once");
    }

    if (failures > 0) { std::printf ("%d FAILURE(S)\n", failures); return 1; }
    std::printf ("PASS\n");
    return 0;
}
