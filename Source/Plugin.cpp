#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

class MidiBridgeProcessor : public juce::AudioProcessor
{
public:
    MidiBridgeProcessor()
        : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }

    void processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override
    {
        audio.clear();

        const juce::ScopedTryLock sl (logLock);
        if (! sl.isLocked())
            return;

        for (const auto meta : midi)
            if (pending.size() < 500)
                pending.add (describe (meta.getMessage()));
    }

    juce::StringArray fetchLines()
    {
        const juce::ScopedLock sl (logLock);
        auto copy = pending;
        pending.clear();
        return copy;
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MidiBridge"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    static juce::String describe (const juce::MidiMessage& m)
    {
        const auto ch = juce::String (m.getChannel());

        if (m.isNoteOn())
            return "Note an, Kanal " + ch + ", "
                   + juce::MidiMessage::getMidiNoteName (m.getNoteNumber(), true, true, 4)
                   + ", Velocity " + juce::String (m.getVelocity());
        if (m.isNoteOff())
            return "Note aus, Kanal " + ch + ", "
                   + juce::MidiMessage::getMidiNoteName (m.getNoteNumber(), true, true, 4);
        if (m.isController())
            return "Controller " + juce::String (m.getControllerNumber())
                   + " = " + juce::String (m.getControllerValue()) + ", Kanal " + ch;
        if (m.isProgramChange())
            return "Programmwechsel " + juce::String (m.getProgramChangeNumber()) + ", Kanal " + ch;
        if (m.isPitchWheel())
            return "Pitch Bend " + juce::String (m.getPitchWheelValue()) + ", Kanal " + ch;
        if (m.isChannelPressure())
            return "Kanaldruck " + juce::String (m.getChannelPressureValue()) + ", Kanal " + ch;
        if (m.isAftertouch())
            return "Polydruck Note " + juce::String (m.getNoteNumber())
                   + " = " + juce::String (m.getAfterTouchValue());
        if (m.isSysEx())
            return "SysEx, " + juce::String (m.getSysExDataSize()) + " Bytes";

        return "Sonstiges: " + m.getDescription();
    }

    juce::CriticalSection logLock;
    juce::StringArray pending;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiBridgeProcessor)
};

class MidiBridgeEditor : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit MidiBridgeEditor (MidiBridgeProcessor& p)
        : AudioProcessorEditor (&p), proc (p)
    {
        setSize (460, 340);

        logView.setMultiLine (true);
        logView.setReadOnly (true);
        logView.setScrollbarsShown (true);
        addAndMakeVisible (logView);

        clearButton.onClick = [this] { logView.clear(); };
        addAndMakeVisible (clearButton);

        startTimerHz (20);
    }

    ~MidiBridgeEditor() override { stopTimer(); }

    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::darkgrey); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (12);
        clearButton.setBounds (area.removeFromBottom (28).removeFromRight (90));
        area.removeFromBottom (8);
        logView.setBounds (area);
    }

private:
    void timerCallback() override
    {
        auto lines = proc.fetchLines();
        if (lines.isEmpty())
            return;

        for (auto& line : lines)
        {
            logView.moveCaretToEnd();
            logView.insertTextAtCaret (line + "\n");
        }

        if (logView.getTotalNumChars() > 60000)
            logView.setText (logView.getText().substring (30000));

        logView.moveCaretToEnd();
    }

    MidiBridgeProcessor& proc;
    juce::TextEditor logView;
    juce::TextButton clearButton { "Leeren" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiBridgeEditor)
};

juce::AudioProcessorEditor* MidiBridgeProcessor::createEditor()
{
    return new MidiBridgeEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MidiBridgeProcessor();
}
