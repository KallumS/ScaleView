/*
    Which notes are sounding, and when a chord has settled enough to name.
    No JUCE and no host, like ScaleModel.h, so both can be tested in seconds.
    Kalibre's built-in ScaleView uses this same file.
*/

#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace scaleview
{

/*  The notes sounding: the keys that are down, and the ones let go while
    their channel's sustain pedal was held.

    Each channel is kept apart, so two parts holding the same note are two
    notes: one letting go leaves the other's sounding, and a panic on one
    channel clears that channel alone.

    The audio thread calls everything but `sounding`. It writes plain arrays
    nobody else reads and publishes the result as two atomics, so nothing is
    allocated or locked.
*/
class HeldNotes
{
public:
    /// One MIDI message as its bytes. Anything that is not about notes is ignored.
    void take (const std::uint8_t* data, int size) noexcept
    {
        if (data == nullptr || size < 3) return;

        auto& channel = channels[data[0] & 0x0f];
        const auto command = data[0] & 0xf0;
        const auto first = data[1] & 0x7f, second = data[2] & 0x7f;

        if (command == 0x90 && second > 0)          channel.press (first);
        else if (command == 0x80 || command == 0x90) channel.release (first);
        else if (command == 0xb0)
        {
            if (first == 64)                         channel.setPedal (second >= 64);
            else if (first == 121)                   channel.setPedal (false);   // reset all controllers
            else if (first == 120 || first == 123)   channel = {};               // all sound off, all notes off
            else return;
        }
        else return;

        publish();
    }

    /*  The transport stopped. A clip cut short may never send its pedal-up,
        and a pedal stuck down would keep every note played after it, so the
        pedals come up. Keys still down stay: someone may be playing. */
    void liftPedals() noexcept
    {
        for (auto& channel : channels) channel.setPedal (false);
        publish();
    }

    void clear() noexcept
    {
        channels = {};
        publish();
    }

    /// Notes 0-63 and 64-127, a bit each. Safe from any thread.
    std::pair<std::uint64_t, std::uint64_t> sounding() const noexcept
    {
        return { low.load (std::memory_order_relaxed), high.load (std::memory_order_relaxed) };
    }

private:
    using Mask = std::array<std::uint64_t, 2>;

    struct Channel
    {
        Mask down {}, sustained {};
        bool pedal = false;

        static std::uint64_t bit (int note) noexcept { return std::uint64_t (1) << (note % 64); }

        void press (int note) noexcept { down[note < 64 ? 0 : 1] |= bit (note); }

        void release (int note) noexcept
        {
            const auto half = note < 64 ? 0u : 1u;
            if (pedal) sustained[half] |= down[half] & bit (note);
            down[half] &= ~bit (note);
        }

        void setPedal (bool isDown) noexcept
        {
            pedal = isDown;
            if (! isDown) sustained = {};
        }
    };

    void publish() noexcept
    {
        Mask all {};
        for (const auto& channel : channels)
            for (size_t half = 0; half < 2; ++half)
                all[half] |= channel.down[half] | channel.sustained[half];

        low.store (all[0], std::memory_order_relaxed);
        high.store (all[1], std::memory_order_relaxed);
    }

    std::array<Channel, 16> channels {};
    std::atomic<std::uint64_t> low { 0 }, high { 0 };
};

/*  Fingers never land together, and never lift together either, so naming
    every set of notes on the way flashes chords nobody played: C E G B passes
    through Cmaj(no5) and C. This says when to name: once the notes have been
    still for `settleMs`, or `longestMs` after they began to change, so that a
    run or a trill is still named as it goes.

    Only the name waits. The rings round the notes are drawn at once.
*/
class ChordSettle
{
public:
    static constexpr double settleMs = 50.0;
    static constexpr double longestMs = 150.0;

    using Notes = std::pair<std::uint64_t, std::uint64_t>;

    /// Tell it what is sounding now, as often as the window looks. True when
    /// `settled()` has changed and the chord wants naming again.
    bool look (const Notes& sounding, double nowMs) noexcept
    {
        if (sounding != latest)
        {
            if (! waiting) began = nowMs;
            latest = sounding;
            changed = nowMs;
            waiting = true;
        }

        if (! waiting || (nowMs - changed < settleMs && nowMs - began < longestMs))
            return false;

        waiting = false;
        if (latest == named) return false;   // a slip, already put right
        named = latest;
        return true;
    }

    /// No waiting: for a window just opened, onto notes already sounding.
    void settleAt (const Notes& sounding) noexcept
    {
        latest = named = sounding;
        waiting = false;
    }

    const Notes& settled() const noexcept { return named; }

private:
    Notes latest { 0, 0 }, named { 0, 0 };
    double began = 0.0, changed = 0.0;
    bool waiting = false;
};

} // namespace scaleview
