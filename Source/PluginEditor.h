#pragma once
#include "PluginProcessor.h"
#include "gui/Skins.h"
#include "gui/Widgets.h"
#include "gui/About.h"

/** Front panel at a fixed design size, drawn with vectors so it scales crisply. */
class DoppelVerbPanel final : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1240, H = 780;

    DoppelVerbPanel (DoppelVerbProcessor&, Neptune::SkinLookAndFeel&);
    ~DoppelVerbPanel() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void applySkin (int index, bool animate);
    void showAbout (bool);

    std::function<void (float)> onScale;

private:
    struct Section { juce::String title; juce::Rectangle<int> area; std::vector<juce::Component*> comps; };
    void timerCallback() override;
    void info (const juce::String& text) { oled.showMessage (text); }
    void roll (Doppel::RandomTarget, const juce::String& name);
    void undo();
    void redo();
    void showMainMenu();
    void showParamMenu (const juce::String& paramId);
    void saveUserPreset();
    void loadUserPreset();

    DoppelVerbProcessor& proc;
    Neptune::SkinLookAndFeel& lnf;
    Neptune::PanelHooks hooks;
    juce::String lastTouched;

    std::vector<std::unique_ptr<juce::Component>> owned;
    template <typename T, typename... Args> T* make (Args&&... args)
    {
        auto c = std::make_unique<T> (std::forward<Args> (args)...);
        auto* rawPtr = c.get();
        addAndMakeVisible (*rawPtr);
        owned.push_back (std::move (c));
        return rawPtr;
    }
    std::vector<Section> sections;

    juce::ComboBox presetBox, skinBox;
    Neptune::EmblemButton emblem;
    juce::TextButton abA { "A" }, abB { "B" }, abCopy { "A>B" }, menuButton { "MENU" };
    juce::TextButton rndReverb { "RANDOMIZE REVERB" }, rndDoppler { "RANDOMIZE DOPPLER" }, rndBoth { "RANDOMIZE DOPPELVERB" },
                     undoButton { "UNDO" }, redoButton { "REDO" };
    Neptune::OledDisplay oled;
    Neptune::MeterBridge meterBridge;
    Neptune::AboutOverlay about;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Image fadeSnapshot, plate;
    float fadeAlpha = 0.f;
};

class DoppelVerbEditor final : public juce::AudioProcessorEditor
{
public:
    explicit DoppelVerbEditor (DoppelVerbProcessor&);
    ~DoppelVerbEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    DoppelVerbPanel& getPanel() noexcept { return panel; }

private:
    DoppelVerbProcessor& proc;
    Neptune::SkinLookAndFeel lnf;
    DoppelVerbPanel panel;
    juce::TooltipWindow tooltips { this, 700 };
};
