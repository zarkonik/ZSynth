/* Copyright 2026 Zarko Nikolic
 *
 * ZSynth is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * ZSynth is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with ZSynth.  If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include "JuceHeader.h"
#include "open_gl_image_component.h"
#include "synth_button.h"
#include "synth_section.h"

class EnvelopeEditor;
class FilterResponse;
class LfoEditor;
class OscillatorSection;
class SynthSlider;
class Wavetable3d;
struct SynthGuiData;

// One titled box of the EASY page. Controls that are not synth parameters are handed to the owner
// through the handlers before the default parameter handling runs.
class EasyPanel : public SynthSection {
  public:
    EasyPanel(const String& name, const String& title, Skin::SectionOverride skin_override);

    void paintBackground(Graphics& g) override;
    void sliderValueChanged(Slider* moved_slider) override;
    void buttonClicked(Button* clicked_button) override;
    void mouseDown(const MouseEvent& e) override;
    void loadFile(const File& file) override;
    File getCurrentFile() override;
    std::string getFileAuthor() override;

    void addPanelSlider(SynthSlider* slider) { addSlider(slider); }
    void addPanelButton(OpenGlToggleButton* button) { addButton(button); }
    void addPanelButton(OpenGlShapeButton* button) { addButton(button); }
    void addPanelComponent(OpenGlComponent* component) { addOpenGlComponent(component); }
    void addLabel(Component* component, const String& text) { labels_.push_back({ component, text }); }
    void setLabel(Component* component, const String& text);
    void removeLabel(Component* component);
    void addCaption(Component* component, const String& text) { captions_.push_back({ component, text }); }
    void setPowerButton(Component* power_button) { power_button_ = power_button; }
    void setInlineTitle(bool inline_title) { inline_title_ = inline_title; }

    // A framed selector: a caption over a menu button, outlined in the accent colour while in use.
    void addSelectorFrame(Component* button, const String& caption) { frames_.push_back({ button, caption }); }
    void setSelectorFrameBounds(Component* button, Rectangle<int> bounds);
    void setSelectorFrameActive(Component* button, bool active);

    int getTitleHeight() { return getTitleWidth(); }

    std::function<bool(Slider*)> slider_handler;
    std::function<bool(Button*)> button_handler;
    std::function<void(Button*)> button_changed;
    std::function<void(const MouseEvent&)> mouse_down;
    std::function<void()> file_loaded;
    SynthSection* file_owner = nullptr;

  private:
    struct SelectorFrame {
      Component* button;
      String caption;
      Rectangle<int> bounds;
      bool active = false;
    };

    void paintSelectorFrames(Graphics& g);

    String title_;
    bool inline_title_ = false;
    Component* power_button_;
    std::vector<std::pair<Component*, String>> labels_;
    std::vector<std::pair<Component*, String>> captions_;
    std::vector<SelectorFrame> frames_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EasyPanel)
};

// The EASY page: one screen with the essential controls of the synth. Every knob drives the same
// engine parameter as its ADVANCED counterpart, so presets behave the same in both modes.
class EasyInterface : public SynthSection, public TextEditor::Listener {
  public:
    static constexpr int kNumOscillators = 3;
    static constexpr int kNumEffects = 9;
    static constexpr int kNumFilterTypes = 3;
    static constexpr int kNumLfoShapes = 4;
    static constexpr int kNumLfos = 2;
    static constexpr int kNumMacros = 4;

    EasyInterface(SynthGuiData* synth_data);
    ~EasyInterface();

    void paintBackground(Graphics& g) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;
    void reset() override;
    void setAllValues(vital::control_map& controls) override;
    void setValue(const std::string& name, vital::mono_float value, NotificationType notification) override;
    void setSkinValues(const Skin& skin, bool top_level) override;

    void textEditorReturnKeyPressed(TextEditor& editor) override;
    void textEditorFocusLost(TextEditor& editor) override;
    void textEditorEscapeKeyPressed(TextEditor& editor) override;

    void setOscillatorSections(OscillatorSection* first, OscillatorSection* second, OscillatorSection* third);
    void updateModulations(bool keep_selection = true);

  private:
    struct OscillatorControls {
      std::unique_ptr<EasyPanel> panel;
      std::unique_ptr<SynthButton> on;
      std::unique_ptr<SynthSlider> transpose;
      std::unique_ptr<SynthSlider> detune;
      std::unique_ptr<SynthSlider> voices;
      std::unique_ptr<SynthSlider> level;
      std::unique_ptr<SynthSlider> wave_frame;
      std::unique_ptr<SynthSlider> spectral_morph;
      std::unique_ptr<SynthSlider> distortion;
      std::unique_ptr<SynthSlider> distortion_phase;
      // Warp (phase distortion) and morph (spectral) types, chosen from menus.
      std::unique_ptr<SynthSlider> distortion_type;
      std::unique_ptr<SynthSlider> spectral_morph_type;
      std::unique_ptr<OpenGlToggleButton> shape_button;
      std::unique_ptr<OpenGlToggleButton> warp_button;
      std::unique_ptr<OpenGlToggleButton> morph_button;
      std::unique_ptr<OpenGlToggleButton> voices_button;
      std::unique_ptr<OpenGlShapeButton> octave_down;
      std::unique_ptr<OpenGlShapeButton> octave_up;
      std::unique_ptr<PlainTextComponent> octave_label;
      std::unique_ptr<Wavetable3d> wavetable;
      std::unique_ptr<PlainTextComponent> name;
      std::unique_ptr<OpenGlShapeButton> prev;
      std::unique_ptr<OpenGlShapeButton> next;
      OscillatorSection* section = nullptr;
    };

    struct EnvelopeControls {
      std::unique_ptr<EasyPanel> panel;
      std::unique_ptr<SynthSlider> delay;
      std::unique_ptr<SynthSlider> attack;
      std::unique_ptr<SynthSlider> attack_power;
      std::unique_ptr<SynthSlider> hold;
      std::unique_ptr<SynthSlider> decay;
      std::unique_ptr<SynthSlider> decay_power;
      std::unique_ptr<SynthSlider> sustain;
      std::unique_ptr<SynthSlider> release;
      std::unique_ptr<SynthSlider> release_power;
      std::unique_ptr<EnvelopeEditor> editor;
    };

    struct ModulationTarget {
      String name;
      String label; // Name inside its menu group.
      // More than one destination when a target drives both oscillators at once.
      std::vector<std::string> destinations;
      int group;
    };

    // Everything worth modulating on oscillator A, B, both together, plus the filter.
    static std::vector<ModulationTarget> getModulationTargets();

    // A source driving one chosen destination with a single amount knob, like a classic mod envelope or LFO.
    struct SimpleModulation {
      std::string source;
      std::vector<ModulationTarget> targets;
      int target_index = -1;
      std::string other_destination;
      int extra_connections = 0;
      String text_prefix = "TO: ";
      std::unique_ptr<SynthSlider> amount;
      std::unique_ptr<OpenGlToggleButton> target_button;
    };

    // One effect of the EASY effects panel: its on button, its name that selects it, and its controls.
    struct EffectControls {
      std::unique_ptr<SynthButton> on;
      std::unique_ptr<OpenGlToggleButton> select;
      std::vector<std::unique_ptr<SynthSlider>> knobs;
      std::vector<SynthSlider*> layout;
      // A rate or time knob shows seconds or a tempo division, depending on the effect's sync setting.
      std::unique_ptr<SynthSlider> rate_frequency;
      std::unique_ptr<SynthSlider> rate_tempo;
      std::unique_ptr<SynthSlider> rate_sync;
    };

    struct LfoControls {
      std::string prefix;
      std::unique_ptr<EasyPanel> panel;
      std::unique_ptr<SynthSlider> frequency;
      std::unique_ptr<SynthSlider> tempo;
      std::unique_ptr<SynthSlider> sync;
      std::unique_ptr<OpenGlToggleButton> sync_button;
      std::unique_ptr<OpenGlToggleButton> shapes[kNumLfoShapes];
      std::unique_ptr<LfoEditor> editor;
      SimpleModulation modulation;
    };

    std::unique_ptr<EasyPanel> createPanel(const String& name, const String& title,
                                           Skin::SectionOverride skin_override);
    void createKnob(std::unique_ptr<SynthSlider>& slider, EasyPanel* panel, const std::string& name, const String& label);
    void createHiddenSlider(std::unique_ptr<SynthSlider>& slider, EasyPanel* panel, const std::string& name);
    void createPowerButton(std::unique_ptr<SynthButton>& button, EasyPanel* panel, const std::string& name);
    void createOscillator(int index, const vital::output_map& mono_modulations,
                          const vital::output_map& poly_modulations);
    void createEnvelope(EnvelopeControls& envelope, const std::string& prefix, const String& title,
                        const vital::output_map& mono_modulations, const vital::output_map& poly_modulations);
    void createModulation(SimpleModulation& modulation, EasyPanel* panel, const std::string& source,
                          std::vector<ModulationTarget> targets);
    void createLfo(int index, SynthGuiData* synth_data, const vital::output_map& mono_modulations,
                   const vital::output_map& poly_modulations);
    void createEffect(int index);
    void createVoicePanel();
    void createMacroPanel();

    void layoutTitleRow(EasyPanel* panel, Component* power_button, Component* right_component, int right_width);
    Rectangle<int> getDisplayBounds(EasyPanel* panel);
    Rectangle<int> getKnobRowBounds(EasyPanel* panel);
    void layoutOscillator(OscillatorControls& oscillator);
    void layoutEnvelope(EnvelopeControls& envelope, std::vector<Component*> extra_knobs);
    void layoutLfo(LfoControls& lfo);
    void layoutEffects();
    void layoutStrip(int height);

    bool handleSlider(Slider* slider);
    bool handleButton(Button* button);

    std::vector<SimpleModulation*> getSimpleModulations();
    std::vector<std::string> getModulationDestinations(const SimpleModulation& modulation);
    bool isDestinationActive(const std::string& destination);
    void updateTargetTexts();
    void syncModulation(SimpleModulation& modulation, bool keep_selection);
    void setModulationAmount(SimpleModulation& modulation);
    void selectModulationTarget(SimpleModulation& modulation, int index);
    void showTargetMenu(SimpleModulation& modulation);
    void updateTargetText(SimpleModulation& modulation);

    void updateFilterType();
    void showFilterModelMenu();
    void selectFilterModel(int model);
    void updateFilterModel();
    void updateNoise();
    void updateLfoRate(LfoControls& lfo);
    void updateWavetableNames();
    void updateActiveDisplays();
    void updateEffects();

    void showWarpMenu(int oscillator_index);
    void showMorphMenu(int oscillator_index);
    void selectWarp(int oscillator_index, int type);
    void selectMorph(int oscillator_index, int type);
    void updateOscillatorTypes();

    void showVoicesMenu(int oscillator_index);
    void shiftOctave(int oscillator_index, int octaves);
    void updateOctaves();
    void showWavetableBrowser(int oscillator_index);
    void showShapeMenu(int oscillator_index);
    void selectShape(int oscillator_index, int shape_index);
    void updateVoices();
    void updateMacroNames();
    void startMacroNameEdit(int index);
    void saveMacroName();

    bool changing_modulation_ = false;
    OscillatorControls oscillators_[kNumOscillators];

    std::unique_ptr<EasyPanel> filter_panel_;
    std::unique_ptr<SynthButton> filter_on_;
    std::unique_ptr<SynthSlider> cutoff_;
    std::unique_ptr<SynthSlider> resonance_;
    std::unique_ptr<SynthSlider> drive_;
    std::unique_ptr<SynthSlider> blend_;
    std::unique_ptr<SynthSlider> filter_mix_;
    std::unique_ptr<SynthSlider> formant_x_;
    std::unique_ptr<SynthSlider> formant_y_;
    std::unique_ptr<SynthSlider> blend_transpose_;
    std::unique_ptr<SynthSlider> formant_transpose_;
    std::unique_ptr<SynthSlider> formant_resonance_;
    std::unique_ptr<SynthSlider> formant_spread_;
    std::unique_ptr<FilterResponse> filter_response_;
    std::unique_ptr<OpenGlToggleButton> filter_types_[kNumFilterTypes];
    std::unique_ptr<OpenGlToggleButton> filter_model_button_;
    std::unique_ptr<SynthSlider> filter_model_;
    std::unique_ptr<SynthSlider> filter_style_;

    EnvelopeControls amp_envelope_;
    EnvelopeControls mod_envelope_;
    SimpleModulation envelope_modulation_;

    LfoControls lfos_[kNumLfos];

    std::unique_ptr<EasyPanel> effects_panel_;
    EffectControls effects_[kNumEffects];
    int selected_effect_ = kNumEffects - 1;

    std::unique_ptr<EasyPanel> voice_panel_;
    std::unique_ptr<OpenGlToggleButton> mono_button_;
    std::unique_ptr<SynthButton> legato_;
    std::unique_ptr<SynthSlider> polyphony_;
    std::unique_ptr<SynthSlider> glide_;
    std::unique_ptr<SynthSlider> volume_;
    std::unique_ptr<SynthSlider> noise_level_;
    std::unique_ptr<SynthSlider> noise_on_;
    int last_polyphony_ = 8;

    std::unique_ptr<EasyPanel> macro_panel_;
    std::unique_ptr<SynthSlider> macros_[kNumMacros];
    SimpleModulation macro_modulations_[kNumMacros];
    std::unique_ptr<OpenGlToggleButton> macro_name_buttons_[kNumMacros];
    std::unique_ptr<OpenGlTextEditor> macro_name_editor_;
    int editing_macro_ = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EasyInterface)
};
