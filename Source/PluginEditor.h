#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"

/*  The icon: twelve circles, five on the top row for the black keys of an
    octave and seven on the bottom for the white keys, with the notes of the
    selected scale lit. Left-click for the scale list, right-click for the
    options.
*/
class ScaleViewEditor final : public juce::AudioProcessorEditor,
                              private juce::ChangeListener,
                              private juce::Timer
{
public:
    explicit ScaleViewEditor (ScaleViewProcessor&);
    ~ScaleViewEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    /*  Which menu a key opens (ScaleView for REAPER's decision 0013): S or
        Return the scale list, O the options. A free function of the key, so
        the tests can ask it without a desktop to open a menu on. */
    enum class KeyMenu { none, scales, options };
    static KeyMenu menuForKey (const juce::KeyPress&);

    // Nothing under this many points (Apple's smallest on the Mac); a circle
    // too small to hold a name at that size shows none.
    static constexpr float minimumTextSize = 10.0f;
    static constexpr float minimumNameRadius = 9.0f;

    /*  The system's own face where it can be had by name (Apple's Typography
        page): the first of `wanted` that is installed, else empty for JUCE's
        default sans-serif. Free functions, so the tests can ask them. */
    static juce::StringArray systemFaces();
    static juce::String pickFace (const juce::StringArray& installed,
                                  const juce::StringArray& wanted);
    const juce::String& getFace() const noexcept { return face; }

    /*  See what is sounding at this moment, in milliseconds. A note's ring
        comes and goes at once; the chord's name waits for the notes to settle
        (HeldNotes.h). Repaints only when something changed. The timer calls
        it; public so the tests can keep the time. */
    void look (double nowMs);
    const juce::String& getChordLabel() const noexcept { return chordLabel; }

    /*  The menus are JUCE's own drawing, not the system's, so they take the
        house colours: a surface a step lighter than the icon (#2A2F37) with a
        #3A404A edge and no stripes, words 7:1 and up. */
    struct MenuLook final : public juce::LookAndFeel_V4
    {
        MenuLook();
        void drawPopupMenuBackgroundWithOptions (juce::Graphics&, int width, int height,
                                                 const juce::PopupMenu::Options&) override;
        juce::Font getPopupMenuFont() override;

        juce::String face;   // the editor's, so the menus are set in it too
    };

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        nameChord();   // the chord is spelled for the key, so it changes with it
        repaint();
    }

    /*  The audio thread cannot tell the editor anything safely, so the editor
        watches instead, 60 times a second. */
    void timerCallback() override;
    void ringNotes (const ScaleViewProcessor::HeldMask&);
    void nameChord();   // from the notes that have settled
    void updateAccessibleTitle();   // what VoiceOver reads: the key, or the chord

    void showScaleMenu();
    void showOptionsMenu();

    struct Layout
    {
        float originX, step, radius, topY, bottomY, labelY, labelHeight, boxWidth;
    };

    Layout getLayout() const;
    void drawCircle (juce::Graphics&, float centreX, float centreY, float radius,
                     int pitchClass, const scaleview::Key&, juce::Colour highlight) const;

    juce::Font textFont (float height) const;

    MenuLook menuLook;   // first, so it outlives everything that uses it
    ScaleViewProcessor& processor;
    juce::String face;   // picked once, in the constructor

    ScaleViewProcessor::HeldMask lastHeldMask { 0, 0 };
    scaleview::ChordSettle settle;
    std::array<bool, 12> heldClasses {};   // which circles to ring
    juce::String chordLabel;               // empty when nothing is held

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScaleViewEditor)
};
