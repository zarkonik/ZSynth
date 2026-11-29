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

#include "easy_interface.h"

#include "envelope_editor.h"
#include "filter_response.h"
#include "fonts.h"
#include "full_interface.h"
#include "lfo_editor.h"
#include "load_save.h"
#include "wave_frame.h"
#include "line_generator.h"
#include "modulation_connection_processor.h"
#include "oscillator_section.h"
#include "paths.h"
#include "producers_module.h"
#include "skin.h"
#include "synth_oscillator.h"
#include "synth_strings.h"
#include "synth_base.h"
#include "synth_gui_interface.h"
#include "synth_slider.h"
#include "wavetable_3d.h"

namespace {
  struct EasyEffectKnob {
    const char* parameter;  // nullptr marks the effect's synced rate or time knob.
    const char* label;
  };

  struct EasyEffectDefinition {
    const char* name;
    const char* on_parameter;
    std::vector<EasyEffectKnob> knobs;
    const char* frequency_parameter;
    const char* tempo_parameter;
    const char* sync_parameter;
  };

  const EasyEffectDefinition kEasyEffects[EasyInterface::kNumEffects] = {
    { "DIST", "distortion_on",
      { { "distortion_type", "TYPE" }, { "distortion_drive", "DRIVE" }, { "distortion_mix", "MIX" } },
      nullptr, nullptr, nullptr },
    { "OTT", "compressor_on",
      { { "compressor_mix", "DEPTH" }, { "compressor_attack", "ATTACK" }, { "compressor_release", "RELEASE" },
        { "compressor_low_gain", "LOW" }, { "compressor_band_gain", "MID" }, { "compressor_high_gain", "HIGH" } },
      nullptr, nullptr, nullptr },
    { "EQ", "eq_on",
      { { "eq_low_gain", "LOW" }, { "eq_low_cutoff", "LO FREQ" }, { "eq_band_gain", "MID" },
        { "eq_band_cutoff", "MID FREQ" }, { "eq_high_gain", "HIGH" }, { "eq_high_cutoff", "HI FREQ" } },
      nullptr, nullptr, nullptr },
    { "FILTER", "filter_fx_on",
      { { "filter_fx_cutoff", "CUTOFF" }, { "filter_fx_resonance", "RESONANCE" }, { "filter_fx_drive", "DRIVE" },
        { "filter_fx_mix", "MIX" } },
      nullptr, nullptr, nullptr },
    { "CHORUS", "chorus_on",
      { { "chorus_voices", "VOICES" }, { nullptr, "RATE" }, { "chorus_mod_depth", "DEPTH" },
        { "chorus_feedback", "FEEDBACK" }, { "chorus_dry_wet", "MIX" } },
      "chorus_frequency", "chorus_tempo", "chorus_sync" },
    { "FLANGER", "flanger_on",
      { { nullptr, "RATE" }, { "flanger_mod_depth", "DEPTH" }, { "flanger_center", "CENTER" },
        { "flanger_feedback", "FEEDBACK" }, { "flanger_dry_wet", "MIX" } },
      "flanger_frequency", "flanger_tempo", "flanger_sync" },
    { "PHASER", "phaser_on",
      { { nullptr, "RATE" }, { "phaser_mod_depth", "DEPTH" }, { "phaser_center", "CENTER" },
        { "phaser_feedback", "FEEDBACK" }, { "phaser_dry_wet", "MIX" } },
      "phaser_frequency", "phaser_tempo", "phaser_sync" },
    { "DELAY", "delay_on",
      { { nullptr, "TIME" }, { "delay_feedback", "FEEDBACK" }, { "delay_filter_cutoff", "TONE" },
        { "delay_dry_wet", "MIX" } },
      "delay_frequency", "delay_tempo", "delay_sync" },
    { "REVERB", "reverb_on",
      { { "reverb_size", "SIZE" }, { "reverb_decay_time", "DECAY" }, { "reverb_high_shelf_gain", "BRIGHT" },
        { "reverb_dry_wet", "MIX" } },
      nullptr, nullptr, nullptr }
  };

  const char* kEasyFilterTypeNames[EasyInterface::kNumFilterTypes] = { "LP", "BP", "HP" };

  // Short morph names that fit the type button; the menu shows the full names.
  const char* kEasyMorphShortNames[vital::SynthOscillator::kNumSpectralMorphTypes] = {
    "NONE", "VOCODE", "FORMANT", "HARM STRETCH", "INHARM STRETCH", "SMEAR",
    "RANDOM AMP", "LOW PASS", "HIGH PASS", "DISPERSE", "SHEPARD", "TIME SKEW"
  };

  String getEasyOscillatorLetter(int oscillator_index) {
    return String::charToString(static_cast<juce_wchar>('A' + oscillator_index));
  }

  String getEasyWarpName(int type, int oscillator_index) {
    String name = strings::kPhaseDistortionNames[type];
    if (type == vital::SynthOscillator::kFmOscillatorA || type == vital::SynthOscillator::kRmOscillatorA)
      name += " " + getEasyOscillatorLetter(vital::ProducersModule::getFirstModulationIndex(oscillator_index));
    else if (type == vital::SynthOscillator::kFmOscillatorB || type == vital::SynthOscillator::kRmOscillatorB)
      name += " " + getEasyOscillatorLetter(vital::ProducersModule::getSecondModulationIndex(oscillator_index));
    return name;
  }
  const char* kEasyLfoShapeNames[EasyInterface::kNumLfoShapes] = { "SINE", "TRI", "SAW", "SQR" };

  const char* kEasyTargetGroupNames[] = { "OSC A", "OSC B", "OSC C", "OSC A+B", "ALL OSC", "FILTER", "FX" };
  constexpr int kEasyBothOscillatorsGroup = 3;
  constexpr int kEasyAllOscillatorsGroup = 4;
  constexpr int kEasyFilterGroup = 5;
  constexpr int kEasyEffectsGroup = 6;

  const char* kEasyFilterModelNames[] = {
    "ANALOG", "DIRTY", "LADDER", "DIGITAL", "DIODE", "FORMANT", "COMB", "PHASER"
  };
  const int kEasyFilterStyleCounts[] = { 5, 5, 5, 5, 2, 2, 6, 2 };
  constexpr int kEasyNumFilterModels = sizeof(kEasyFilterStyleCounts) / sizeof(kEasyFilterStyleCounts[0]);
  constexpr int kEasyBlendModels = 4;
  constexpr int kEasyFormantModel = 5;
  constexpr int kEasyEffectTabsPerRow = 5;
  constexpr float kEasyEffectFontSize = 10.0f;

  const std::pair<const char*, const char*> kEasyModuleSwitches[] = {
    { "osc_1_", "osc_1_on" }, { "osc_2_", "osc_2_on" }, { "osc_3_", "osc_3_on" },
    { "filter_1_", "filter_1_on" }, { "filter_2_", "filter_2_on" }, { "filter_fx_", "filter_fx_on" },
    { "distortion_", "distortion_on" }, { "compressor_", "compressor_on" }, { "chorus_", "chorus_on" },
    { "delay_", "delay_on" }, { "reverb_", "reverb_on" }, { "flanger_", "flanger_on" },
    { "phaser_", "phaser_on" }, { "eq_", "eq_on" }
  };

  const std::vector<float> kEasyTopRowWeights = { 255.0f, 255.0f, 255.0f, 275.0f, 290.0f };
  const std::vector<float> kEasyBottomRowWeights = { 300.0f, 330.0f, 330.0f, 370.0f };

  // Warp and morph selectors under the wavetable, relative to the panel's title height.
  constexpr float kEasyTypeBlockRatio = 1.7f;
  constexpr float kEasyTypeCaptionRatio = 0.4f;
  constexpr float kEasyTypeButtonFontSize = 10.0f;
  constexpr float kEasyEffectTabRatio = 0.8f;
  constexpr float kEasyVoiceStripRatio = 0.34f;
  constexpr float kEasyMacroKnobRatio = 1.25f;
  constexpr float kEasyStripTitleRatio = 2.6f;
  constexpr int kEasyMaxUnisonVoices = 16;
  constexpr float kEasyOctaveTextRatio = 1.9f;
  constexpr int kEasyMaxTranspose = 48;
  constexpr int kEasyBrowserWidth = 600;
  constexpr int kEasyBrowserHeight = 400;

  struct EasyShape {
    const char* name;
    const char* short_name;
    vital::PredefinedWaveFrames::Shape shape;
  };

  const EasyShape kEasyShapes[] = {
    { "Sine", "SINE", vital::PredefinedWaveFrames::kSin },
    { "Triangle", "TRIANGLE", vital::PredefinedWaveFrames::kTriangle },
    { "Saw", "SAW", vital::PredefinedWaveFrames::kSaw },
    { "Square", "SQUARE", vital::PredefinedWaveFrames::kSquare },
    { "Pulse", "PULSE", vital::PredefinedWaveFrames::kPulse },
    { "Saturated Sine", "SAT SINE", vital::PredefinedWaveFrames::kSaturatedSin }
  };
  constexpr int kEasyNumShapes = sizeof(kEasyShapes) / sizeof(kEasyShapes[0]);
  constexpr int kEasyBrowseWavetablesId = 100;
  constexpr float kEasyEffectKnobSlotRatio = 1.4f;
  constexpr float kEasyTitleTextRatio = 0.45f;
  constexpr float kEasyPowerButtonRatio = 0.5f;
  constexpr float kEasyTitleButtonRatio = 0.7f;
}

EasyPanel::EasyPanel(const String& name, const String& title, Skin::SectionOverride skin_override) :
    SynthSection(name), title_(title), power_button_(nullptr) {
  setSkinOverride(skin_override);
}

void EasyPanel::paintBackground(Graphics& g) {
  paintBody(g);

  int margin = findValue(Skin::kWidgetMargin);
  int title_height = getTitleHeight();
  int title_x = power_button_ ? power_button_->getRight() + margin : 2 * margin;
  g.setColour(findColour(Skin::kHeadingText, true));
  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(title_height * kEasyTitleTextRatio));
  g.drawText(title_, title_x, 0, getWidth() - title_x, inline_title_ ? getHeight() : title_height,
             Justification::centredLeft);

  paintSelectorFrames(g);

  setLabelFont(g);
  for (auto& label : labels_) {
    if (label.first->isVisible())
      drawLabelForComponent(g, label.second, label.first);
  }

  int caption_height = findValue(Skin::kLabelHeight) + margin;
  g.setColour(findColour(Skin::kBodyText, true).withMultipliedAlpha(0.6f));
  for (auto& caption : captions_) {
    Rectangle<int> bounds = caption.first->getBounds();
    g.drawText(caption.second, bounds.getX(), bounds.getY() - caption_height, bounds.getWidth(), caption_height,
               Justification::centred, false);
  }

  paintKnobShadows(g);
  paintChildrenBackgrounds(g);
  paintBorder(g);
}

void EasyPanel::paintSelectorFrames(Graphics& g) {
  float rounding = findValue(Skin::kLabelBackgroundRounding);
  Colour accent = findColour(Skin::kWidgetPrimary1, true);
  Colour idle = findColour(Skin::kLightenScreen, true);

  for (const SelectorFrame& frame : frames_) {
    if (frame.bounds.isEmpty())
      continue;

    Rectangle<float> bounds = frame.bounds.toFloat().reduced(0.5f);
    g.setColour(frame.active ? accent.withAlpha(0.12f) : findColour(Skin::kTextComponentBackground, true));
    g.fillRoundedRectangle(bounds, rounding);
    g.setColour(frame.active ? accent : idle);
    g.drawRoundedRectangle(bounds, rounding, frame.active ? 1.5f : 1.0f);

    int caption_height = frame.button->getY() - frame.bounds.getY();
    g.setColour(frame.active ? accent : findColour(Skin::kBodyText, true));
    g.setFont(Fonts::instance()->proportional_regular().withPointHeight(caption_height * 0.6f));
    g.drawText(frame.caption, frame.bounds.getX(), frame.bounds.getY(), frame.bounds.getWidth(), caption_height,
               Justification::centred);
  }
}

void EasyPanel::setLabel(Component* component, const String& text) {
  for (auto& label : labels_) {
    if (label.first == component && label.second != text) {
      label.second = text;
      repaintBackground();
    }
  }
}

void EasyPanel::removeLabel(Component* component) {
  labels_.erase(std::remove_if(labels_.begin(), labels_.end(),
                               [component](const std::pair<Component*, String>& label) {
                                 return label.first == component;
                               }), labels_.end());
}

void EasyPanel::setSelectorFrameBounds(Component* button, Rectangle<int> bounds) {
  for (SelectorFrame& frame : frames_) {
    if (frame.button == button)
      frame.bounds = bounds;
  }
}

void EasyPanel::setSelectorFrameActive(Component* button, bool active) {
  for (SelectorFrame& frame : frames_) {
    if (frame.button == button && frame.active != active) {
      frame.active = active;
      repaintBackground();
    }
  }
}

void EasyPanel::mouseDown(const MouseEvent& e) {
  if (mouse_down)
    mouse_down(e);
  else
    SynthSection::mouseDown(e);
}

void EasyPanel::loadFile(const File& file) {
  if (file_owner)
    file_owner->loadFile(file);
  if (file_loaded)
    file_loaded();
}

File EasyPanel::getCurrentFile() {
  return file_owner ? file_owner->getCurrentFile() : File();
}

std::string EasyPanel::getFileAuthor() {
  return file_owner ? file_owner->getFileAuthor() : "";
}

void EasyPanel::sliderValueChanged(Slider* moved_slider) {
  if (slider_handler && slider_handler(moved_slider))
    return;
  SynthSection::sliderValueChanged(moved_slider);
}

void EasyPanel::buttonClicked(Button* clicked_button) {
  if (button_handler && button_handler(clicked_button))
    return;
  SynthSection::buttonClicked(clicked_button);
  if (button_changed)
    button_changed(clicked_button);
}

EasyInterface::EasyInterface(SynthGuiData* synth_data) : SynthSection("easy_interface") {
  const vital::output_map& mono_modulations = synth_data->mono_modulations;
  const vital::output_map& poly_modulations = synth_data->poly_modulations;

  for (int i = 0; i < kNumOscillators; ++i)
    createOscillator(i, mono_modulations, poly_modulations);

  filter_panel_ = createPanel("easy_filter", "FILTER", Skin::kFilter);
  EasyPanel* filter_panel = filter_panel_.get();
  createPowerButton(filter_on_, filter_panel, "filter_1_on");
  filter_panel->setPowerButton(filter_on_.get());
  createKnob(cutoff_, filter_panel, "filter_1_cutoff", "CUTOFF");
  createKnob(resonance_, filter_panel, "filter_1_resonance", "RESONANCE");
  createKnob(drive_, filter_panel, "filter_1_drive", "DRIVE");
  createHiddenSlider(blend_, filter_panel, "filter_1_blend");
  createHiddenSlider(filter_mix_, filter_panel, "filter_1_mix");
  createKnob(formant_x_, filter_panel, "filter_1_formant_x", "VOWEL X");
  createKnob(formant_y_, filter_panel, "filter_1_formant_y", "VOWEL Y");
  createHiddenSlider(blend_transpose_, filter_panel, "filter_1_blend_transpose");
  createHiddenSlider(formant_transpose_, filter_panel, "filter_1_formant_transpose");
  createKnob(formant_resonance_, filter_panel, "filter_1_formant_resonance", "RESONANCE");
  createHiddenSlider(filter_model_, filter_panel, "filter_1_model");
  createHiddenSlider(filter_style_, filter_panel, "filter_1_style");
  createHiddenSlider(formant_spread_, filter_panel, "filter_1_formant_spread");

  filter_response_ = std::make_unique<FilterResponse>(1, mono_modulations, poly_modulations);
  filter_panel->addPanelComponent(filter_response_.get());
  filter_response_->setCutoffSlider(cutoff_.get());
  filter_response_->setResonanceSlider(resonance_.get());
  filter_response_->setFormantXSlider(formant_x_.get());
  filter_response_->setFormantYSlider(formant_y_.get());
  filter_response_->setBlendSlider(blend_.get());
  filter_response_->setTransposeSlider(blend_transpose_.get());
  filter_response_->setFormantTransposeSlider(formant_transpose_.get());
  filter_response_->setFormantResonanceSlider(formant_resonance_.get());
  filter_response_->setFormantSpreadSlider(formant_spread_.get());
  filter_response_->setFilterMixSlider(filter_mix_.get());

  for (int i = 0; i < kNumFilterTypes; ++i) {
    filter_types_[i] = std::make_unique<OpenGlToggleButton>(String("easy_filter_type_") + kEasyFilterTypeNames[i]);
    filter_types_[i]->setText(kEasyFilterTypeNames[i]);
    filter_types_[i]->setClickingTogglesState(false);
    filter_panel->addPanelButton(filter_types_[i].get());
  }

  filter_model_button_ = std::make_unique<OpenGlToggleButton>("easy_filter_model");
  filter_model_button_->setClickingTogglesState(false);
  filter_panel->addPanelButton(filter_model_button_.get());

  createEnvelope(amp_envelope_, "env_1", "AMP ENV", mono_modulations, poly_modulations);
  createEnvelope(mod_envelope_, "env_2", "MOD ENV", mono_modulations, poly_modulations);
  createModulation(envelope_modulation_, mod_envelope_.panel.get(), "env_2", getModulationTargets());

  // One LFO per oscillator by default; either can be pointed at any target.
  for (int i = 0; i < kNumLfos; ++i)
    createLfo(i, synth_data, mono_modulations, poly_modulations);

  effects_panel_ = createPanel("easy_effects", "EFFECTS", Skin::kAllEffects);
  for (int i = 0; i < kNumEffects; ++i)
    createEffect(i);
  createVoicePanel();
  createMacroPanel();
  updateEffects();
  updateOscillatorTypes();
  updateVoices();
  updateFilterModel();
  updateNoise();
  updateOctaves();

  setOpaque(false);
}

EasyInterface::~EasyInterface() { }

std::unique_ptr<EasyPanel> EasyInterface::createPanel(const String& name, const String& title,
                                                      Skin::SectionOverride skin_override) {
  std::unique_ptr<EasyPanel> panel = std::make_unique<EasyPanel>(name, title, skin_override);
  addSubSection(panel.get());
  panel->slider_handler = [this](Slider* slider) { return handleSlider(slider); };
  panel->button_handler = [this](Button* button) { return handleButton(button); };
  panel->button_changed = [this](Button*) { updateTargetTexts(); };
  return panel;
}

void EasyInterface::createKnob(std::unique_ptr<SynthSlider>& slider, EasyPanel* panel,
                               const std::string& name, const String& label) {
  slider = std::make_unique<SynthSlider>(name);
  panel->addPanelSlider(slider.get());
  slider->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  slider->setPopupPlacement(BubbleComponent::below);
  panel->addLabel(slider.get(), label);
}

void EasyInterface::createHiddenSlider(std::unique_ptr<SynthSlider>& slider, EasyPanel* panel,
                                       const std::string& name) {
  // Displays read these values; the controls themselves live on the ADVANCED page.
  slider = std::make_unique<SynthSlider>(name);
  panel->addPanelSlider(slider.get());
  slider->setVisible(false);
}

void EasyInterface::createPowerButton(std::unique_ptr<SynthButton>& button, EasyPanel* panel,
                                      const std::string& name) {
  button = std::make_unique<SynthButton>(name);
  button->setPowerButton();
  panel->addPanelButton(button.get());
}

void EasyInterface::createOscillator(int index, const vital::output_map& mono_modulations,
                                     const vital::output_map& poly_modulations) {
  OscillatorControls& oscillator = oscillators_[index];
  std::string prefix = "osc_" + std::to_string(index + 1);
  oscillator.panel = createPanel("easy_" + prefix, "OSC " + getEasyOscillatorLetter(index), Skin::kOscillator);
  EasyPanel* panel = oscillator.panel.get();

  createPowerButton(oscillator.on, panel, prefix + "_on");
  panel->setPowerButton(oscillator.on.get());
  createKnob(oscillator.transpose, panel, prefix + "_transpose", "PITCH");
  createHiddenSlider(oscillator.wave_frame, panel, prefix + "_wave_frame");
  createKnob(oscillator.detune, panel, prefix + "_unison_detune", "DETUNE");
  createKnob(oscillator.level, panel, prefix + "_level", "LEVEL");
  createKnob(oscillator.distortion, panel, prefix + "_distortion_amount", "WARP");
  createKnob(oscillator.spectral_morph, panel, prefix + "_spectral_morph_amount", "MORPH");
  createHiddenSlider(oscillator.voices, panel, prefix + "_unison_voices");

  oscillator.voices_button = std::make_unique<OpenGlToggleButton>("easy_" + prefix + "_voices");
  oscillator.voices_button->setClickingTogglesState(false);
  panel->addPanelButton(oscillator.voices_button.get());
  createHiddenSlider(oscillator.distortion_phase, panel, prefix + "_distortion_phase");
  createHiddenSlider(oscillator.distortion_type, panel, prefix + "_distortion_type");
  createHiddenSlider(oscillator.spectral_morph_type, panel, prefix + "_spectral_morph_type");

  // Not synth parameters: they open the type menus. They light up while a type other than None is chosen.
  oscillator.shape_button = std::make_unique<OpenGlToggleButton>("easy_" + prefix + "_shape");
  oscillator.warp_button = std::make_unique<OpenGlToggleButton>("easy_" + prefix + "_warp_type");
  oscillator.morph_button = std::make_unique<OpenGlToggleButton>("easy_" + prefix + "_morph_type");
  for (OpenGlToggleButton* button : { oscillator.shape_button.get(), oscillator.warp_button.get(),
                                      oscillator.morph_button.get() }) {
    button->setClickingTogglesState(false);
    panel->addPanelButton(button);
  }
  oscillator.shape_button->setToggleState(true, dontSendNotification);
  panel->addSelectorFrame(oscillator.shape_button.get(), "SHAPE");
  panel->setSelectorFrameActive(oscillator.shape_button.get(), true);
  panel->addSelectorFrame(oscillator.warp_button.get(), "WARP");
  panel->addSelectorFrame(oscillator.morph_button.get(), "MORPH");

  oscillator.wavetable = std::make_unique<Wavetable3d>(index, mono_modulations, poly_modulations);
  panel->addPanelComponent(oscillator.wavetable.get());
  oscillator.wavetable->setFrameSlider(oscillator.wave_frame.get());
  oscillator.wavetable->setSpectralMorphSlider(oscillator.spectral_morph.get());
  oscillator.wavetable->setDistortionSlider(oscillator.distortion.get());
  oscillator.wavetable->setDistortionPhaseSlider(oscillator.distortion_phase.get());
  oscillator.wavetable->setRenderType(Wavetable3d::kWave2d);

  oscillator.octave_down = std::make_unique<OpenGlShapeButton>("easy_" + prefix + "_octave_down");
  panel->addPanelButton(oscillator.octave_down.get());
  oscillator.octave_down->setShape(Paths::prev());
  oscillator.octave_up = std::make_unique<OpenGlShapeButton>("easy_" + prefix + "_octave_up");
  panel->addPanelButton(oscillator.octave_up.get());
  oscillator.octave_up->setShape(Paths::next());
  oscillator.octave_label = std::make_unique<PlainTextComponent>("octave_label", "OCT 0");
  oscillator.octave_label->setFontType(PlainTextComponent::kLight);
  oscillator.octave_label->setInterceptsMouseClicks(false, false);
  panel->addPanelComponent(oscillator.octave_label.get());

  oscillator.name = std::make_unique<PlainTextComponent>("wavetable_name", "");
  oscillator.name->setFontType(PlainTextComponent::kLight);
  oscillator.name->setInterceptsMouseClicks(false, false);
  panel->addPanelComponent(oscillator.name.get());
  panel->file_loaded = [this]() { updateWavetableNames(); };
  panel->mouse_down = [this, index](const MouseEvent& e) {
    if (oscillators_[index].name->getBounds().contains(e.getPosition()))
      showWavetableBrowser(index);
  };

  oscillator.prev = std::make_unique<OpenGlShapeButton>("easy_prev_wavetable");
  panel->addPanelButton(oscillator.prev.get());
  oscillator.prev->setShape(Paths::prev());

  oscillator.next = std::make_unique<OpenGlShapeButton>("easy_next_wavetable");
  panel->addPanelButton(oscillator.next.get());
  oscillator.next->setShape(Paths::next());
}

void EasyInterface::createEnvelope(EnvelopeControls& envelope, const std::string& prefix, const String& title,
                                   const vital::output_map& mono_modulations,
                                   const vital::output_map& poly_modulations) {
  envelope.panel = createPanel("easy_" + prefix, title, Skin::kEnvelope);
  EasyPanel* panel = envelope.panel.get();

  createHiddenSlider(envelope.delay, panel, prefix + "_delay");
  createKnob(envelope.attack, panel, prefix + "_attack", "ATTACK");
  createHiddenSlider(envelope.attack_power, panel, prefix + "_attack_power");
  createHiddenSlider(envelope.hold, panel, prefix + "_hold");
  createKnob(envelope.decay, panel, prefix + "_decay", "DECAY");
  createHiddenSlider(envelope.decay_power, panel, prefix + "_decay_power");
  createKnob(envelope.sustain, panel, prefix + "_sustain", "SUSTAIN");
  createKnob(envelope.release, panel, prefix + "_release", "RELEASE");
  createHiddenSlider(envelope.release_power, panel, prefix + "_release_power");

  envelope.editor = std::make_unique<EnvelopeEditor>(prefix, mono_modulations, poly_modulations);
  panel->addPanelComponent(envelope.editor.get());
  envelope.editor->setName(prefix);
  envelope.editor->setDelaySlider(envelope.delay.get());
  envelope.editor->setAttackSlider(envelope.attack.get());
  envelope.editor->setAttackPowerSlider(envelope.attack_power.get());
  envelope.editor->setHoldSlider(envelope.hold.get());
  envelope.editor->setDecaySlider(envelope.decay.get());
  envelope.editor->setDecayPowerSlider(envelope.decay_power.get());
  envelope.editor->setSustainSlider(envelope.sustain.get());
  envelope.editor->setReleaseSlider(envelope.release.get());
  envelope.editor->setReleasePowerSlider(envelope.release_power.get());
  envelope.editor->resetEnvelopeLine(-1);
}

std::vector<EasyInterface::ModulationTarget> EasyInterface::getModulationTargets() {
  static const std::pair<const char*, const char*> kOscillatorTargets[] = {
    { "Pitch", "transpose" },
    { "Fine Tune", "tune" },
    { "Wavetable", "wave_frame" },
    { "Level", "level" },
    { "Pan", "pan" },
    { "Detune", "unison_detune" },
    { "Width", "stereo_spread" },
    { "Warp", "distortion_amount" },
    { "Morph", "spectral_morph_amount" }
  };

  std::vector<ModulationTarget> targets;
  for (int i = 0; i < kNumOscillators; ++i) {
    String name_prefix = "Osc " + getEasyOscillatorLetter(i) + " ";
    std::string parameter_prefix = "osc_" + std::to_string(i + 1) + "_";
    for (const auto& target : kOscillatorTargets)
      targets.push_back({ name_prefix + target.first, target.first, { parameter_prefix + target.second }, i });
  }

  for (const auto& target : kOscillatorTargets) {
    std::vector<std::string> destinations;
    for (int i = 0; i < 2; ++i)
      destinations.push_back("osc_" + std::to_string(i + 1) + "_" + target.second);
    targets.push_back({ String("Osc A+B ") + target.first, target.first, destinations, kEasyBothOscillatorsGroup });
  }

  for (const auto& target : kOscillatorTargets) {
    std::vector<std::string> destinations;
    for (int i = 0; i < kNumOscillators; ++i)
      destinations.push_back("osc_" + std::to_string(i + 1) + "_" + target.second);
    targets.push_back({ String("All Osc ") + target.first, target.first, destinations, kEasyAllOscillatorsGroup });
  }

  targets.push_back({ "Filter Cutoff", "Cutoff", { "filter_1_cutoff" }, kEasyFilterGroup });
  targets.push_back({ "Filter Resonance", "Resonance", { "filter_1_resonance" }, kEasyFilterGroup });
  targets.push_back({ "Filter Drive", "Drive", { "filter_1_drive" }, kEasyFilterGroup });

  static const std::pair<const char*, const char*> kEffectTargets[] = {
    { "Dist Drive", "distortion_drive" },
    { "Dist Mix", "distortion_mix" },
    { "OTT Mix", "compressor_mix" },
    { "Chorus Mix", "chorus_dry_wet" },
    { "Delay Mix", "delay_dry_wet" },
    { "Delay Feedback", "delay_feedback" },
    { "Reverb Mix", "reverb_dry_wet" },
    { "Reverb Size", "reverb_size" }
  };
  for (const auto& target : kEffectTargets)
    targets.push_back({ target.first, target.first, { target.second }, kEasyEffectsGroup });
  return targets;
}

void EasyInterface::createModulation(SimpleModulation& modulation, EasyPanel* panel, const std::string& source,
                                     std::vector<ModulationTarget> targets) {
  modulation.source = source;
  modulation.targets = std::move(targets);

  // Not a synth parameter: it sets the amount of the source -> target connection.
  modulation.amount = std::make_unique<SynthSlider>("easy_" + source + "_amount");
  panel->addPanelSlider(modulation.amount.get());
  modulation.amount->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  modulation.amount->setPopupPlacement(BubbleComponent::below);
  modulation.amount->setRange(-1.0, 1.0);
  modulation.amount->setValue(0.0, dontSendNotification);
  modulation.amount->setDoubleClickReturnValue(true, 0.0);
  modulation.amount->setRotaryParameters(2.0f * vital::kPi - SynthSlider::kRotaryAngle,
                                         2.0f * vital::kPi + SynthSlider::kRotaryAngle, true);
  modulation.amount->setBipolar(true);
  panel->addLabel(modulation.amount.get(), "AMOUNT");

  modulation.target_button = std::make_unique<OpenGlToggleButton>("easy_" + source + "_target");
  modulation.target_button->setClickingTogglesState(false);
  panel->addPanelButton(modulation.target_button.get());
  updateTargetText(modulation);
}

void EasyInterface::createLfo(int index, SynthGuiData* synth_data, const vital::output_map& mono_modulations,
                              const vital::output_map& poly_modulations) {
  LfoControls& lfo = lfos_[index];
  lfo.prefix = "lfo_" + std::to_string(index + 1);
  lfo.panel = createPanel("easy_" + lfo.prefix, "LFO " + String(index + 1), Skin::kLfo);
  EasyPanel* panel = lfo.panel.get();
  createKnob(lfo.frequency, panel, lfo.prefix + "_frequency", "RATE");
  createKnob(lfo.tempo, panel, lfo.prefix + "_tempo", "RATE");
  createHiddenSlider(lfo.sync, panel, lfo.prefix + "_sync");

  lfo.sync_button = std::make_unique<OpenGlToggleButton>("easy_" + lfo.prefix + "_sync");
  lfo.sync_button->setText("SYNC");
  panel->addPanelButton(lfo.sync_button.get());

  for (int i = 0; i < kNumLfoShapes; ++i) {
    lfo.shapes[i] = std::make_unique<OpenGlToggleButton>("easy_" + lfo.prefix + "_shape_" + kEasyLfoShapeNames[i]);
    lfo.shapes[i]->setText(kEasyLfoShapeNames[i]);
    lfo.shapes[i]->setClickingTogglesState(false);
    panel->addPanelButton(lfo.shapes[i].get());
  }

  lfo.editor = std::make_unique<LfoEditor>(synth_data->synth->getLfoSource(index), lfo.prefix,
                                           mono_modulations, poly_modulations);
  panel->addPanelComponent(lfo.editor.get());
  panel->addPanelComponent(lfo.editor->getTextEditorComponent());

  createModulation(lfo.modulation, panel, lfo.prefix, getModulationTargets());
}

void EasyInterface::createEffect(int index) {
  const EasyEffectDefinition& definition = kEasyEffects[index];
  EffectControls& effect = effects_[index];
  EasyPanel* panel = effects_panel_.get();

  createPowerButton(effect.on, panel, definition.on_parameter);

  // Not a synth parameter: clicking the name shows that effect's controls.
  effect.select = std::make_unique<OpenGlToggleButton>(String("easy_effect_") + definition.name);
  effect.select->setText(definition.name);
  effect.select->setClickingTogglesState(false);
  panel->addPanelButton(effect.select.get());

  for (const EasyEffectKnob& knob : definition.knobs) {
    if (knob.parameter == nullptr) {
      createKnob(effect.rate_frequency, panel, definition.frequency_parameter, knob.label);
      createKnob(effect.rate_tempo, panel, definition.tempo_parameter, knob.label);
      createHiddenSlider(effect.rate_sync, panel, definition.sync_parameter);
      effect.layout.push_back(effect.rate_frequency.get());
    }
    else {
      effect.knobs.emplace_back();
      createKnob(effect.knobs.back(), panel, knob.parameter, knob.label);
      effect.layout.push_back(effect.knobs.back().get());
    }
  }
}

void EasyInterface::createVoicePanel() {
  voice_panel_ = createPanel("easy_voice", "VOICE", Skin::kVoice);
  EasyPanel* panel = voice_panel_.get();
  panel->setInlineTitle(true);

  mono_button_ = std::make_unique<OpenGlToggleButton>("easy_mono");
  mono_button_->setText("MONO");
  panel->addPanelButton(mono_button_.get());

  legato_ = std::make_unique<SynthButton>("legato");
  legato_->setText("LEGATO");
  panel->addPanelButton(legato_.get());

  createHiddenSlider(polyphony_, panel, "polyphony");
  createKnob(glide_, panel, "portamento_time", "GLIDE");
  createKnob(noise_level_, panel, "sample_level", "NOISE");
  createHiddenSlider(noise_on_, panel, "sample_on");
  createKnob(volume_, panel, "volume", "VOLUME");
}

void EasyInterface::createMacroPanel() {
  macro_panel_ = createPanel("easy_macros", "MACROS", Skin::kVoice);
  EasyPanel* panel = macro_panel_.get();
  panel->setInlineTitle(true);

  for (int i = 0; i < kNumMacros; ++i) {
    std::string source = "macro_control_" + std::to_string(i + 1);
    createKnob(macros_[i], panel, source, "MACRO " + String(i + 1));
    macro_modulations_[i].text_prefix = "";
    createModulation(macro_modulations_[i], panel, source, getModulationTargets());
    panel->removeLabel(macro_modulations_[i].amount.get());
    panel->removeLabel(macros_[i].get());
    panel->addCaption(macros_[i].get(), "Macro name");

    macro_name_buttons_[i] = std::make_unique<OpenGlToggleButton>("easy_macro_name_" + std::to_string(i + 1));
    macro_name_buttons_[i]->setClickingTogglesState(false);
    macro_name_buttons_[i]->setText("MACRO " + String(i + 1));
    panel->addPanelButton(macro_name_buttons_[i].get());
  }

#if !defined(NO_TEXT_ENTRY)
  macro_name_editor_ = std::make_unique<OpenGlTextEditor>("easy_macro_name");
  macro_name_editor_->addListener(this);
  macro_name_editor_->setSelectAllWhenFocused(true);
  macro_name_editor_->setMultiLine(false, false);
  macro_name_editor_->setJustification(Justification::centred);
  panel->addChildComponent(macro_name_editor_.get());
  panel->addPanelComponent(macro_name_editor_->getImageComponent());
#endif
}

void EasyInterface::startMacroNameEdit(int index) {
  if (macro_name_editor_ == nullptr)
    return;

  EasyPanel* panel = macro_panel_.get();
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  String name = parent ? parent->getSynth()->getMacroName(index) : String();

  editing_macro_ = index;
  float text_height = panel->findValue(Skin::kLabelHeight);
  macro_name_editor_->setFont(Fonts::instance()->proportional_regular().withPointHeight(text_height));
  macro_name_editor_->setText(name);
  macro_name_editor_->setBounds(macro_name_buttons_[index]->getBounds());
  macro_name_editor_->setVisible(true);
  macro_name_editor_->grabKeyboardFocus();
}

void EasyInterface::saveMacroName() {
  if (macro_name_editor_ == nullptr || editing_macro_ < 0)
    return;

  int index = editing_macro_;
  editing_macro_ = -1;
  macro_name_editor_->setVisible(false);

  String text = macro_name_editor_->getText().trim().toUpperCase();
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (text.isEmpty() || parent == nullptr)
    return;

  parent->getSynth()->setMacroName(index, text);
  updateMacroNames();
}

void EasyInterface::textEditorReturnKeyPressed(TextEditor& editor) {
  saveMacroName();
}

void EasyInterface::textEditorFocusLost(TextEditor& editor) {
  saveMacroName();
}

void EasyInterface::textEditorEscapeKeyPressed(TextEditor& editor) {
  editing_macro_ = -1;
  macro_name_editor_->setVisible(false);
}

void EasyInterface::paintBackground(Graphics& g) {
  paintChildrenBackgrounds(g);
}

void EasyInterface::layoutTitleRow(EasyPanel* panel, Component* power_button,
                                   Component* right_component, int right_width) {
  int title_height = panel->getTitleHeight();
  int margin = panel->findValue(Skin::kWidgetMargin);

  if (power_button) {
    int size = title_height * kEasyPowerButtonRatio;
    power_button->setBounds(2 * margin, (title_height - size) / 2, size, size);
  }

  if (right_component) {
    int height = title_height * kEasyTitleButtonRatio;
    right_component->setBounds(panel->getWidth() - 2 * margin - right_width, (title_height - height) / 2,
                               right_width, height);
  }
}

Rectangle<int> EasyInterface::getDisplayBounds(EasyPanel* panel) {
  int margin = panel->findValue(Skin::kWidgetMargin);
  int title_height = panel->getTitleHeight();
  int knob_height = panel->getKnobSectionHeight();
  return Rectangle<int>(2 * margin, title_height, panel->getWidth() - 4 * margin,
                        panel->getHeight() - title_height - knob_height - margin);
}

Rectangle<int> EasyInterface::getKnobRowBounds(EasyPanel* panel) {
  int margin = panel->findValue(Skin::kWidgetMargin);
  int knob_height = panel->getKnobSectionHeight();
  return Rectangle<int>(margin, panel->getHeight() - knob_height - margin, panel->getWidth() - 2 * margin, knob_height);
}

void EasyInterface::layoutOscillator(OscillatorControls& oscillator) {
  EasyPanel* panel = oscillator.panel.get();
  int title_height = panel->getTitleHeight();
  int margin = panel->findValue(Skin::kWidgetMargin);
  layoutTitleRow(panel, oscillator.on.get(), nullptr, 0);

  int button_size = title_height * 0.6f;
  int button_y = (title_height - button_size) / 2;
  Font title_font = Fonts::instance()->proportional_regular().withPointHeight(title_height * kEasyTitleTextRatio);
  int title_right = oscillator.on->getRight() + margin + title_font.getStringWidth("OSC W");

  int voices_width = title_height * 1.2f;
  int voices_height = title_height * kEasyTitleButtonRatio;
  oscillator.voices_button->setBounds(title_right + 2 * margin, (title_height - voices_height) / 2,
                                      voices_width, voices_height);
  int group_x = oscillator.voices_button->getRight() + margin;
  int group_width = panel->getWidth() - 2 * margin - group_x;
  oscillator.prev->setBounds(group_x, button_y, button_size, button_size);
  oscillator.next->setBounds(group_x + group_width - button_size, button_y, button_size, button_size);
  oscillator.name->setBounds(oscillator.prev->getRight(), 0,
                             oscillator.next->getX() - oscillator.prev->getRight(), title_height);
  oscillator.name->setTextSize(title_height * 0.4f);

  // Framed warp and morph selectors under a smaller wavetable: caption on top, the type menu below.
  Rectangle<int> display = getDisplayBounds(panel);
  int block_height = title_height * kEasyTypeBlockRatio;
  int block_y = display.getBottom() - block_height;
  oscillator.wavetable->setBounds(display.withBottom(block_y - margin));

  int octave_height = title_height * kEasyTitleButtonRatio;
  int octave_arrow = octave_height * 0.8f;
  int octave_text = title_height * kEasyOctaveTextRatio;
  int octave_x = display.getX() + margin;
  int octave_y = display.getY() + margin;
  oscillator.octave_down->setBounds(octave_x, octave_y + (octave_height - octave_arrow) / 2, octave_arrow, octave_arrow);
  oscillator.octave_label->setBounds(oscillator.octave_down->getRight(), octave_y, octave_text, octave_height);
  oscillator.octave_label->setTextSize(octave_height * 0.55f);
  oscillator.octave_up->setBounds(oscillator.octave_label->getRight(), oscillator.octave_down->getY(),
                                  octave_arrow, octave_arrow);

  int caption_height = block_height * kEasyTypeCaptionRatio;
  float frame_width = (display.getWidth() - 2.0f * margin) / 3.0f;
  OpenGlToggleButton* frame_buttons[] = { oscillator.shape_button.get(), oscillator.warp_button.get(),
                                          oscillator.morph_button.get() };
  for (int i = 0; i < 3; ++i) {
    int x = display.getX() + std::round(i * (frame_width + margin));
    int right = display.getX() + std::round(i * (frame_width + margin) + frame_width);
    Rectangle<int> frame(x, block_y, right - x, block_height);
    frame_buttons[i]->setBounds(frame.withTrimmedTop(caption_height).reduced(margin));
    panel->setSelectorFrameBounds(frame_buttons[i], frame);
  }

  placeKnobsInArea(getKnobRowBounds(panel), { oscillator.transpose.get(), oscillator.detune.get(),
                                              oscillator.level.get(), oscillator.distortion.get(),
                                              oscillator.spectral_morph.get() });
}

void EasyInterface::layoutEnvelope(EnvelopeControls& envelope, std::vector<Component*> extra_knobs) {
  EasyPanel* panel = envelope.panel.get();
  envelope.editor->setBounds(getDisplayBounds(panel));
  envelope.editor->setSizeRatio(getSizeRatio());

  std::vector<Component*> knobs = { envelope.attack.get(), envelope.decay.get(),
                                    envelope.sustain.get(), envelope.release.get() };
  knobs.insert(knobs.end(), extra_knobs.begin(), extra_knobs.end());
  placeKnobsInArea(getKnobRowBounds(panel), knobs);
}

void EasyInterface::layoutLfo(LfoControls& lfo) {
  // Shape and sync buttons above the editable shape, rate and amount below.
  EasyPanel* panel = lfo.panel.get();
  int margin = panel->findValue(Skin::kWidgetMargin);
  layoutTitleRow(panel, nullptr, lfo.modulation.target_button.get(), panel->getWidth() * 0.62f);
  Rectangle<int> display = getDisplayBounds(panel);
  int shape_height = panel->getTitleHeight() * kEasyTitleButtonRatio;
  float shape_width = (display.getWidth() - kNumLfoShapes * margin) / (kNumLfoShapes + 1.0f);
  for (int i = 0; i <= kNumLfoShapes; ++i) {
    Component* button = i < kNumLfoShapes ? static_cast<Component*>(lfo.shapes[i].get()) : lfo.sync_button.get();
    int x = display.getX() + std::round(i * (shape_width + margin));
    button->setBounds(x, display.getY(), std::round(shape_width), shape_height);
  }
  lfo.editor->setBounds(display.withTrimmedTop(shape_height + margin));
  lfo.editor->setSizeRatio(getSizeRatio());
  placeKnobsInArea(getKnobRowBounds(panel), { lfo.frequency.get(), lfo.modulation.amount.get() });
  lfo.tempo->setBounds(lfo.frequency->getBounds());
}

void EasyInterface::layoutEffects() {
  // A tab per effect (its on light and name) across the top, the selected effect's knobs centered below.
  EasyPanel* panel = effects_panel_.get();
  int margin = panel->findValue(Skin::kWidgetMargin);
  int title_height = panel->getTitleHeight();
  int knob_height = panel->getKnobSectionHeight();
  Rectangle<int> area(2 * margin, title_height, panel->getWidth() - 4 * margin,
                      panel->getHeight() - title_height - margin);

  int tab_height = title_height * kEasyEffectTabRatio;
  int num_rows = (kNumEffects + kEasyEffectTabsPerRow - 1) / kEasyEffectTabsPerRow;
  float tab_width = (area.getWidth() - (kEasyEffectTabsPerRow - 1) * margin) /
                    static_cast<float>(kEasyEffectTabsPerRow);
  int power_size = tab_height * 0.45f;
  for (int i = 0; i < kNumEffects; ++i) {
    int column = i % kEasyEffectTabsPerRow;
    int y = area.getY() + (i / kEasyEffectTabsPerRow) * (tab_height + margin);
    int x = area.getX() + std::round(column * (tab_width + margin));
    int right = area.getX() + std::round(column * (tab_width + margin) + tab_width);
    effects_[i].on->setBounds(x, y + (tab_height - power_size) / 2, power_size, power_size);
    int select_x = effects_[i].on->getRight() + margin / 2;
    effects_[i].select->setBounds(select_x, y, right - select_x, tab_height);
  }

  Rectangle<int> controls_area = area.withTrimmedTop(num_rows * (tab_height + margin));
  int knob_slot = knob_height * kEasyEffectKnobSlotRatio;
  for (EffectControls& effect : effects_) {
    // Knobs keep a steady spacing and are centered, so effects with few controls don't spread out.
    int width = std::min<int>(controls_area.getWidth(), knob_slot * effect.layout.size());
    Rectangle<int> controls(controls_area.getX() + (controls_area.getWidth() - width) / 2,
                            controls_area.getCentreY() - knob_height / 2, width, knob_height);
    placeKnobsInArea(controls, std::vector<Component*>(effect.layout.begin(), effect.layout.end()));
    if (effect.rate_tempo)
      effect.rate_tempo->setBounds(effect.rate_frequency->getBounds());
  }
}

void EasyInterface::layoutStrip(int height) {
  int padding = findValue(Skin::kLargePadding);
  int voice_width = getWidth() * kEasyVoiceStripRatio;
  voice_panel_->setBounds(0, 0, voice_width, height);
  macro_panel_->setBounds(voice_width + padding, 0, getWidth() - voice_width - padding, height);

  EasyPanel* voice = voice_panel_.get();
  int margin = voice->findValue(Skin::kWidgetMargin);
  int knob_height = voice->getKnobSectionHeight();
  int title_width = voice->getTitleHeight() * kEasyStripTitleRatio;
  int button_width = voice->getTitleHeight() * 2.0f;
  int button_height = voice->getTitleHeight() * kEasyTitleButtonRatio;
  int button_y = (height - button_height) / 2;
  mono_button_->setBounds(title_width, button_y, button_width, button_height);
  legato_->setBounds(mono_button_->getRight() + margin, button_y, button_width, button_height);
  int knob_slot = knob_height * kEasyEffectKnobSlotRatio;
  int knobs_x = legato_->getRight() + 2 * margin;
  int knobs_width = std::min(voice->getWidth() - knobs_x - margin, 3 * knob_slot);
  placeKnobsInArea(Rectangle<int>(knobs_x, (height - knob_height) / 2, knobs_width, knob_height),
                   { glide_.get(), noise_level_.get(), volume_.get() });

  EasyPanel* macros = macro_panel_.get();
  int macro_title_width = macros->getTitleHeight() * kEasyStripTitleRatio;
  int macro_knob_height = macros->getKnobSectionHeight();
  int macro_caption_height = macros->findValue(Skin::kLabelHeight) + margin;
  int macro_y = macro_caption_height + (height - macro_caption_height - macro_knob_height) / 2;
  float slot_width = (macros->getWidth() - macro_title_width - margin) / static_cast<float>(kNumMacros);
  int knob_width = macro_knob_height * kEasyMacroKnobRatio;
  for (int i = 0; i < kNumMacros; ++i) {
    int x = macro_title_width + std::round(i * slot_width);
    int right = macro_title_width + std::round((i + 1) * slot_width) - margin;
    placeKnobsInArea(Rectangle<int>(x, macro_y, knob_width, macro_knob_height), { macros_[i].get() });
    int amount_x = macros_[i]->getRight();
    placeKnobsInArea(Rectangle<int>(amount_x, macro_y, right - amount_x, macro_knob_height),
                     { macro_modulations_[i].amount.get() });
    macro_modulations_[i].target_button->setBounds(macros->getLabelBackgroundBounds(
        macro_modulations_[i].amount.get()));
    macro_name_buttons_[i]->setBounds(macros->getLabelBackgroundBounds(macros_[i].get()));
  }
}

void EasyInterface::resized() {
  int padding = findValue(Skin::kLargePadding);
  int strip_margin = voice_panel_->findValue(Skin::kWidgetMargin);
  int caption_height = macro_panel_->findValue(Skin::kLabelHeight) + strip_margin;
  int strip_height = std::max(voice_panel_->getKnobSectionHeight(), macro_panel_->getKnobSectionHeight()) +
                     2 * strip_margin + caption_height;
  layoutStrip(strip_height);

  int rows_y = strip_height + padding;
  int row_height = (getHeight() - rows_y - padding) / 2;

  auto place_row = [this, padding](std::vector<EasyPanel*> panels, const std::vector<float>& weights,
                                   int y, int height) {
    float total_weight = 0.0f;
    for (float weight : weights)
      total_weight += weight;

    float available = getWidth() - (panels.size() - 1) * padding;
    float x = 0.0f;
    for (int i = 0; i < panels.size(); ++i) {
      float width = available * weights[i] / total_weight;
      panels[i]->setBounds(std::round(x), y, std::round(x + width) - std::round(x), height);
      x += width + padding;
    }
  };

  place_row({ oscillators_[0].panel.get(), oscillators_[1].panel.get(), oscillators_[2].panel.get(),
              filter_panel_.get(), amp_envelope_.panel.get() }, kEasyTopRowWeights, rows_y, row_height);
  place_row({ mod_envelope_.panel.get(), lfos_[0].panel.get(), lfos_[1].panel.get(), effects_panel_.get() },
            kEasyBottomRowWeights, rows_y + row_height + padding, getHeight() - rows_y - row_height - padding);

  for (OscillatorControls& oscillator : oscillators_)
    layoutOscillator(oscillator);

  EasyPanel* filter_panel = filter_panel_.get();
  int filter_margin = filter_panel->findValue(Skin::kWidgetMargin);
  int type_width = filter_panel->getTitleHeight() * 1.05f;
  int types_width = kNumFilterTypes * type_width + (kNumFilterTypes - 1) * filter_margin;
  layoutTitleRow(filter_panel, filter_on_.get(), filter_types_[0].get(), types_width);
  filter_types_[0]->setSize(type_width, filter_types_[0]->getHeight());
  for (int i = 1; i < kNumFilterTypes; ++i)
    filter_types_[i]->setBounds(filter_types_[i - 1]->getBounds().translated(type_width + filter_margin, 0));
  int model_width = filter_panel->getTitleHeight() * 2.4f;
  filter_model_button_->setBounds(filter_types_[0]->getX() - filter_margin - model_width, filter_types_[0]->getY(),
                                  model_width, filter_types_[0]->getHeight());
  filter_response_->setBounds(getDisplayBounds(filter_panel));
  placeKnobsInArea(getKnobRowBounds(filter_panel), { cutoff_.get(), resonance_.get(), drive_.get() });
  placeKnobsInArea(getKnobRowBounds(filter_panel), { formant_x_.get(), formant_y_.get(),
                                                     formant_resonance_.get() });

  layoutEnvelope(amp_envelope_, {});
  layoutEnvelope(mod_envelope_, { envelope_modulation_.amount.get() });
  EasyPanel* mod_panel = mod_envelope_.panel.get();
  layoutTitleRow(mod_panel, nullptr, envelope_modulation_.target_button.get(), mod_panel->getWidth() * 0.6f);

  for (LfoControls& lfo : lfos_)
    layoutLfo(lfo);
  layoutEffects();

  SynthSection::resized();
}

void EasyInterface::parentHierarchyChanged() {
  SynthSection::parentHierarchyChanged();
  updateWavetableNames();
  updateMacroNames();
}

void EasyInterface::visibilityChanged() {
  // Wavetables can change on the ADVANCED page while this one is hidden.
  if (isShowing()) {
    updateWavetableNames();
    updateMacroNames();
  }
}

void EasyInterface::reset() {
  SynthSection::reset();
  amp_envelope_.editor->resetPositions();
  mod_envelope_.editor->resetPositions();
  for (LfoControls& lfo : lfos_)
    lfo.editor->resetPositions();
  updateWavetableNames();
  updateModulations(false);
}

void EasyInterface::setAllValues(vital::control_map& controls) {
  SynthSection::setAllValues(controls);

  for (int i = 0; i < kNumOscillators; ++i) {
    std::string prefix = "osc_" + std::to_string(i + 1);
    auto morph = controls.find(prefix + "_spectral_morph_type");
    if (morph != controls.end())
      oscillators_[i].wavetable->setSpectralMorphType(static_cast<int>(morph->second->value()));
    auto distortion = controls.find(prefix + "_distortion_type");
    if (distortion != controls.end())
      oscillators_[i].wavetable->setDistortionType(static_cast<int>(distortion->second->value()));
  }

  if (controls.count("filter_1_model"))
    filter_response_->setModel(static_cast<vital::constants::FilterModel>((int)controls["filter_1_model"]->value()));
  if (controls.count("filter_1_style"))
    filter_response_->setStyle(controls["filter_1_style"]->value());

  updateFilterType();
  updateFilterModel();
  updateNoise();
  updateOctaves();
  for (LfoControls& lfo : lfos_)
    updateLfoRate(lfo);
  updateEffects();
  updateOscillatorTypes();
  updateVoices();
  updateMacroNames();
  updateActiveDisplays();
  updateModulations(false);
}

void EasyInterface::setValue(const std::string& name, vital::mono_float value, NotificationType notification) {
  // Panels are registered before their controls exist, so this section's merged lookup is empty.
  for (SynthSection* panel : sub_sections_)
    panel->setValue(name, value, notification);

  for (int i = 0; i < kNumOscillators; ++i) {
    std::string prefix = "osc_" + std::to_string(i + 1);
    if (name == prefix + "_spectral_morph_type" || name == prefix + "_distortion_type")
      updateOscillatorTypes();
    else if (name == prefix + "_unison_voices")
      updateVoices();
    else if (name == prefix + "_transpose")
      updateOctaves();
  }

  if (name == "polyphony")
    updateVoices();

  if (name == "sample_on" || name == "sample_level")
    updateNoise();

  if (name == "filter_1_model") {
    filter_response_->setModel(static_cast<vital::constants::FilterModel>(static_cast<int>(value)));
    updateFilterModel();
  }
  else if (name == "filter_1_style")
    filter_response_->setStyle(static_cast<int>(value));
  else if (name == "filter_1_blend")
    updateFilterType();

  for (LfoControls& lfo : lfos_) {
    if (name == lfo.prefix + "_sync")
      updateLfoRate(lfo);
  }

  for (const EasyEffectDefinition& definition : kEasyEffects) {
    if (definition.sync_parameter && name == definition.sync_parameter)
      updateEffects();
  }

  if (name.size() > 3 && name.compare(name.size() - 3, 3, "_on") == 0)
    updateTargetTexts();

  updateActiveDisplays();
}

void EasyInterface::setSkinValues(const Skin& skin, bool top_level) {
  SynthSection::setSkinValues(skin, top_level);

  for (OscillatorControls& oscillator : oscillators_) {
    // The oscillator skin's large button font doesn't fit the warp and morph type names.
    oscillator.panel->setSkinValue(Skin::kButtonFontSize, kEasyTypeButtonFontSize);
    effects_panel_->setSkinValue(Skin::kButtonFontSize, kEasyEffectFontSize);
    oscillator.wavetable->setViewSettings(skin.getValue(Skin::kWavetableHorizontalAngle),
                                          skin.getValue(Skin::kWavetableVerticalAngle),
                                          skin.getValue(Skin::kWavetableDrawWidth),
                                          skin.getValue(Skin::kWavetableWaveHeight),
                                          skin.getValue(Skin::kWavetableYOffset));
  }
}

void EasyInterface::setOscillatorSections(OscillatorSection* first, OscillatorSection* second,
                                          OscillatorSection* third) {
  OscillatorSection* sections[] = { first, second, third };
  for (int i = 0; i < kNumOscillators; ++i) {
    oscillators_[i].section = sections[i];
    oscillators_[i].panel->file_owner = sections[i];
  }
  updateWavetableNames();
}

void EasyInterface::updateModulations(bool keep_selection) {
  for (SimpleModulation* modulation : getSimpleModulations())
    syncModulation(*modulation, keep_selection);
}

std::vector<std::string> EasyInterface::getModulationDestinations(const SimpleModulation& modulation) {
  if (!modulation.other_destination.empty())
    return { modulation.other_destination };
  if (modulation.target_index >= 0)
    return modulation.targets[modulation.target_index].destinations;
  return {};
}

bool EasyInterface::isDestinationActive(const std::string& destination) {
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent == nullptr)
    return true;

  vital::control_map& controls = parent->getSynth()->getControls();
  for (const auto& module : kEasyModuleSwitches) {
    if (destination.rfind(module.first, 0) == 0) {
      auto control = controls.find(module.second);
      return control == controls.end() || control->second->value() != 0.0f;
    }
  }
  return true;
}

void EasyInterface::updateTargetTexts() {
  for (SimpleModulation* modulation : getSimpleModulations())
    updateTargetText(*modulation);
}

std::vector<EasyInterface::SimpleModulation*> EasyInterface::getSimpleModulations() {
  std::vector<SimpleModulation*> modulations = { &envelope_modulation_ };
  for (LfoControls& lfo : lfos_)
    modulations.push_back(&lfo.modulation);
  for (SimpleModulation& modulation : macro_modulations_)
    modulations.push_back(&modulation);
  return modulations;
}

bool EasyInterface::handleSlider(Slider* slider) {
  for (SimpleModulation* modulation : getSimpleModulations()) {
    if (slider == modulation->amount.get()) {
      setModulationAmount(*modulation);
      return true;
    }
  }

  // Parameter sliders: update the display, then let the panel send the value to the synth.
  if (slider == blend_.get())
    updateFilterType();

  for (OscillatorControls& oscillator : oscillators_) {
    if (slider == oscillator.transpose.get())
      updateOctaves();
  }

  if (slider == noise_level_.get()) {
    noise_on_->setValue(noise_level_->getValue() > 0.0 ? 1.0 : 0.0, sendNotificationSync);
    updateNoise();
  }

  for (LfoControls& lfo : lfos_) {
    if (slider == lfo.sync.get())
      updateLfoRate(lfo);
  }

  for (EffectControls& effect : effects_) {
    if (slider == effect.rate_sync.get())
      updateEffects();
  }
  return false;
}

bool EasyInterface::handleButton(Button* button) {
  for (OscillatorControls& oscillator : oscillators_) {
    if (button == oscillator.prev.get() || button == oscillator.next.get()) {
      if (oscillator.section) {
        if (button == oscillator.prev.get())
          oscillator.section->prevClicked();
        else
          oscillator.section->nextClicked();
      }
      updatePopupBrowser(oscillator.panel.get());
      updateWavetableNames();
      return true;
    }
    if (button == oscillator.on.get()) {
      oscillator.wavetable->setActive(button->getToggleState());
      return false;
    }
  }

  if (button == filter_on_.get()) {
    filter_response_->setActive(button->getToggleState());
    return false;
  }

  for (int i = 0; i < kNumFilterTypes; ++i) {
    if (button == filter_types_[i].get()) {
      blend_->setValue(i, sendNotificationSync);
      updateFilterType();
      return true;
    }
  }

  for (LfoControls& lfo : lfos_) {
    if (button == lfo.sync_button.get()) {
      lfo.sync->setValue(button->getToggleState() ? 1.0 : 0.0, sendNotificationSync);
      updateLfoRate(lfo);
      return true;
    }

    for (int i = 0; i < kNumLfoShapes; ++i) {
      if (button == lfo.shapes[i].get()) {
        LineGenerator* model = lfo.editor->getModel();
        if (i == 0)
          model->initSin();
        else if (i == 1)
          model->initTriangle();
        else if (i == 2)
          model->initSawUp();
        else
          model->initSquare();
        lfo.editor->resetPositions();

        for (int shape = 0; shape < kNumLfoShapes; ++shape)
          lfo.shapes[shape]->setToggleState(shape == i, dontSendNotification);
        return true;
      }
    }
  }

  for (int i = 0; i < kNumMacros; ++i) {
    if (button == macro_name_buttons_[i].get()) {
      if (editing_macro_ >= 0)
        saveMacroName();
      else
        startMacroNameEdit(i);
      return true;
    }
  }

  for (SimpleModulation* modulation : getSimpleModulations()) {
    if (button == modulation->target_button.get()) {
      showTargetMenu(*modulation);
      return true;
    }
  }

  if (button == filter_model_button_.get()) {
    showFilterModelMenu();
    return true;
  }

  if (button == mono_button_.get()) {
    int current = std::round(polyphony_->getValue());
    if (current > 1)
      last_polyphony_ = current;
    polyphony_->setValue(button->getToggleState() ? 1 : last_polyphony_, sendNotificationSync);
    updateVoices();
    return true;
  }

  for (int i = 0; i < kNumOscillators; ++i) {
    if (button == oscillators_[i].octave_down.get() || button == oscillators_[i].octave_up.get()) {
      shiftOctave(i, button == oscillators_[i].octave_up.get() ? 1 : -1);
      return true;
    }
    if (button == oscillators_[i].voices_button.get()) {
      showVoicesMenu(i);
      return true;
    }
    if (button == oscillators_[i].shape_button.get()) {
      showShapeMenu(i);
      return true;
    }
    if (button == oscillators_[i].warp_button.get()) {
      showWarpMenu(i);
      return true;
    }
    if (button == oscillators_[i].morph_button.get()) {
      showMorphMenu(i);
      return true;
    }
  }

  for (int i = 0; i < kNumEffects; ++i) {
    if (button == effects_[i].select.get()) {
      selected_effect_ = i;
      updateEffects();
      return true;
    }
  }


  return false;
}

void EasyInterface::syncModulation(SimpleModulation& modulation, bool keep_selection) {
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent == nullptr || changing_modulation_)
    return;

  SynthBase* synth = parent->getSynth();
  std::vector<vital::ModulationConnection*> connections = synth->getSourceConnections(modulation.source);
  float amount = 0.0f;
  int best_index = -1;
  int best_size = 0;
  for (int i = 0; i < modulation.targets.size(); ++i) {
    const std::vector<std::string>& destinations = modulation.targets[i].destinations;
    if (destinations.size() <= best_size)
      continue;

    bool connected = true;
    for (const std::string& destination : destinations)
      connected = connected && synth->getConnectionIndex(modulation.source, destination) >= 0;

    if (connected) {
      int index = synth->getConnectionIndex(modulation.source, destinations[0]);
      amount = synth->getModulationBank().atIndex(index)->modulation_processor->currentBaseValue();
      best_index = i;
      best_size = destinations.size();
    }
  }

  modulation.other_destination.clear();
  if (best_index >= 0)
    modulation.target_index = best_index;
  else if (!connections.empty()) {
    modulation.target_index = -1;
    modulation.other_destination = connections[0]->destination_name;
    amount = connections[0]->modulation_processor->currentBaseValue();
    best_size = 1;
  }
  else if (!keep_selection)
    modulation.target_index = -1;

  modulation.extra_connections = std::max(0, static_cast<int>(connections.size()) - best_size);
  modulation.amount->setValue(amount, dontSendNotification);
  modulation.amount->redoImage();
  updateTargetText(modulation);
}

void EasyInterface::setModulationAmount(SimpleModulation& modulation) {
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent == nullptr)
    return;

  std::vector<std::string> destinations = getModulationDestinations(modulation);
  if (destinations.empty()) {
    modulation.amount->setValue(0.0, dontSendNotification);
    return;
  }

  changing_modulation_ = true;
  SynthBase* synth = parent->getSynth();
  float amount = modulation.amount->getValue();

  for (const std::string& destination : destinations) {
    int index = synth->getConnectionIndex(modulation.source, destination);
    if (amount == 0.0f) {
      if (index >= 0)
        parent->disconnectModulation(modulation.source, destination);
      continue;
    }

    bool bipolar = vital::ModulationConnection::isModulationSourceDefaultBipolar(modulation.source);
    bool stereo = false;
    bool bypass = false;
    if (index < 0) {
      parent->connectModulation(modulation.source, destination);
      index = synth->getConnectionIndex(modulation.source, destination);
    }
    else {
      vital::ModulationConnection* connection = synth->getModulationBank().atIndex(index);
      bipolar = connection->modulation_processor->isBipolar();
      stereo = connection->modulation_processor->isStereo();
      bypass = connection->modulation_processor->isBypassed();
    }

    if (index >= 0) {
      parent->setModulationValues(modulation.source, destination, amount, bipolar, stereo, bypass);
      parent->notifyModulationValueChanged(index);
    }
  }
  changing_modulation_ = false;
}

void EasyInterface::selectModulationTarget(SimpleModulation& modulation, int index) {
  if (index < 0 || index >= modulation.targets.size())
    return;
  if (index == modulation.target_index && modulation.other_destination.empty())
    return;

  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent == nullptr)
    return;

  changing_modulation_ = true;
  for (const std::string& old_destination : getModulationDestinations(modulation)) {
    if (parent->getSynth()->getConnectionIndex(modulation.source, old_destination) >= 0)
      parent->disconnectModulation(modulation.source, old_destination);
  }
  changing_modulation_ = false;

  modulation.target_index = index;
  modulation.other_destination.clear();
  modulation.extra_connections = std::max(0, static_cast<int>(
      parent->getSynth()->getSourceConnections(modulation.source).size()));
  updateTargetText(modulation);
  if (modulation.amount->getValue() != 0.0f)
    setModulationAmount(modulation);
}

void EasyInterface::showTargetMenu(SimpleModulation& modulation) {
  int current_group = modulation.target_index >= 0 ? modulation.targets[modulation.target_index].group : 0;
  PopupItems options;
  for (int group = 0; group < sizeof(kEasyTargetGroupNames) / sizeof(kEasyTargetGroupNames[0]); ++group) {
    PopupItems group_options(kEasyTargetGroupNames[group]);
    group_options.selected = group == current_group;
    for (int i = 0; i < modulation.targets.size(); ++i) {
      if (modulation.targets[i].group == group)
        group_options.addItem(i + 1, modulation.targets[i].label.toStdString(), i == modulation.target_index);
    }
    options.addItem(group_options);
  }

  SimpleModulation* target = &modulation;
  OpenGlToggleButton* button = modulation.target_button.get();
  int width = getDualPopupWidth();
  Point<int> position(button->getRight() - width, button->getBottom());
  position = getLocalPoint(button->getParentComponent(), position);
  showDualPopupSelector(this, position, width, options,
                        [this, target](int selection) { selectModulationTarget(*target, selection - 1); });
}

void EasyInterface::updateTargetText(SimpleModulation& modulation) {
  if (modulation.target_button == nullptr)
    return;

  std::vector<std::string> destinations = getModulationDestinations(modulation);
  String name = "SET TARGET";
  if (!modulation.other_destination.empty())
    name = vital::Parameters::getDisplayName(modulation.other_destination);
  else if (modulation.target_index >= 0)
    name = modulation.targets[modulation.target_index].name;

  bool active = false;
  for (const std::string& destination : destinations)
    active = active || isDestinationActive(destination);

  String text = modulation.text_prefix + name.toUpperCase();
  if (modulation.extra_connections > 0)
    text += " +" + String(modulation.extra_connections);
  if (!destinations.empty() && !active)
    text += " (OFF)";

  modulation.target_button->setText(text);
  modulation.target_button->setToggleState(!destinations.empty() && active, dontSendNotification);
  modulation.amount->setActive(!destinations.empty());
  modulation.amount->redoImage();
}

void EasyInterface::showFilterModelMenu() {
  int current = std::round(filter_model_->getValue());
  PopupItems options;
  for (int i = 0; i < kEasyNumFilterModels; ++i)
    options.addItem(i, kEasyFilterModelNames[i], i == current);

  OpenGlToggleButton* button = filter_model_button_.get();
  showPopupSelector(button, Point<int>(0, button->getHeight()), options,
                    [this](int selection) { selectFilterModel(selection); });
}

void EasyInterface::selectFilterModel(int model) {
  if (model < 0 || model >= kEasyNumFilterModels)
    return;

  if (std::round(filter_style_->getValue()) >= kEasyFilterStyleCounts[model])
    filter_style_->setValue(0.0, sendNotificationSync);
  filter_model_->setValue(model, sendNotificationSync);
  filter_response_->setModel(static_cast<vital::constants::FilterModel>(model));
  filter_response_->setStyle(static_cast<int>(std::round(filter_style_->getValue())));
  updateFilterModel();
}

void EasyInterface::updateFilterModel() {
  int model = std::max(0, std::min<int>(std::round(filter_model_->getValue()), kEasyNumFilterModels - 1));
  filter_model_button_->setText(kEasyFilterModelNames[model]);

  bool formant = model == kEasyFormantModel;
  for (SynthSlider* knob : { cutoff_.get(), resonance_.get(), drive_.get() })
    knob->setVisible(!formant);
  for (SynthSlider* knob : { formant_x_.get(), formant_y_.get(), formant_resonance_.get() })
    knob->setVisible(formant);

  bool blend = model < kEasyBlendModels;
  for (auto& type : filter_types_)
    type->setVisible(blend);
  filter_panel_->repaintBackground();
}

void EasyInterface::updateNoise() {
  noise_level_->setActive(noise_on_->getValue() != 0.0);
  noise_level_->redoImage();
}

void EasyInterface::updateFilterType() {
  int type = std::round(blend_->getValue());
  for (int i = 0; i < kNumFilterTypes; ++i)
    filter_types_[i]->setToggleState(i == type, dontSendNotification);
}

void EasyInterface::updateLfoRate(LfoControls& lfo) {
  bool synced = lfo.sync->getValue() != 0.0;
  lfo.frequency->setVisible(!synced);
  lfo.tempo->setVisible(synced);
  lfo.sync_button->setToggleState(synced, dontSendNotification);
  lfo.panel->repaintBackground();
}

void EasyInterface::updateWavetableNames() {
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent == nullptr)
    return;

  for (int i = 0; i < kNumOscillators; ++i) {
    vital::Wavetable* wavetable = parent->getSynth()->getWavetable(i);
    if (wavetable) {
      String name = wavetable->getName();
      oscillators_[i].name->setText(name);
      oscillators_[i].wavetable->invalidateWaveform();

      String shape = name == "Init" ? "SAW" : "WAVETABLE";
      for (const EasyShape& easy_shape : kEasyShapes) {
        if (name == easy_shape.name)
          shape = easy_shape.short_name;
      }
      oscillators_[i].shape_button->setText(shape);
    }
  }
}

void EasyInterface::showWarpMenu(int oscillator_index) {
  OscillatorControls& oscillator = oscillators_[oscillator_index];
  int current = std::round(oscillator.distortion_type->getValue());

  PopupItems options;
  for (int i = 0; i < vital::SynthOscillator::kNumDistortionTypes; ++i) {
    if (i == vital::SynthOscillator::kNone + 1 || i == vital::SynthOscillator::kFmOscillatorA)
      options.addItem(-1, "");
    options.addItem(i, getEasyWarpName(i, oscillator_index).toStdString(), i == current);
  }

  OpenGlToggleButton* button = oscillator.warp_button.get();
  showPopupSelector(button, Point<int>(0, button->getHeight()), options,
                    [this, oscillator_index](int selection) { selectWarp(oscillator_index, selection); });
}

void EasyInterface::showMorphMenu(int oscillator_index) {
  OscillatorControls& oscillator = oscillators_[oscillator_index];
  int current = std::round(oscillator.spectral_morph_type->getValue());

  PopupItems options;
  for (int i = 0; i < vital::SynthOscillator::kNumSpectralMorphTypes; ++i) {
    if (i == vital::SynthOscillator::kNoSpectralMorph + 1)
      options.addItem(-1, "");
    options.addItem(i, strings::kSpectralMorphNames[i], i == current);
  }

  OpenGlToggleButton* button = oscillator.morph_button.get();
  showPopupSelector(button, Point<int>(0, button->getHeight()), options,
                    [this, oscillator_index](int selection) { selectMorph(oscillator_index, selection); });
}

void EasyInterface::selectWarp(int oscillator_index, int type) {
  if (type < 0 || type >= vital::SynthOscillator::kNumDistortionTypes)
    return;

  // Go through the ADVANCED oscillator so FM and RM sources are set up exactly as there.
  OscillatorControls& oscillator = oscillators_[oscillator_index];
  if (oscillator.section)
    oscillator.section->setDistortionSelected(type);
  else
    oscillator.distortion_type->setValue(type, sendNotificationSync);
  oscillator.distortion_type->setValue(type, dontSendNotification);
  updateOscillatorTypes();
}

void EasyInterface::selectMorph(int oscillator_index, int type) {
  if (type < 0 || type >= vital::SynthOscillator::kNumSpectralMorphTypes)
    return;

  OscillatorControls& oscillator = oscillators_[oscillator_index];
  if (oscillator.section)
    oscillator.section->setSpectralMorphSelected(type);
  else
    oscillator.spectral_morph_type->setValue(type, sendNotificationSync);
  oscillator.spectral_morph_type->setValue(type, dontSendNotification);
  updateOscillatorTypes();
}

void EasyInterface::updateOscillatorTypes() {
  for (int i = 0; i < kNumOscillators; ++i) {
    OscillatorControls& oscillator = oscillators_[i];
    int warp = std::max(0, std::min<int>(std::round(oscillator.distortion_type->getValue()),
                                         vital::SynthOscillator::kNumDistortionTypes - 1));
    int morph = std::max(0, std::min<int>(std::round(oscillator.spectral_morph_type->getValue()),
                                          vital::SynthOscillator::kNumSpectralMorphTypes - 1));
    oscillator.warp_button->setText(getEasyWarpName(warp, i).toUpperCase());
    oscillator.morph_button->setText(kEasyMorphShortNames[morph]);
    bool warp_active = warp != vital::SynthOscillator::kNone;
    bool morph_active = morph != vital::SynthOscillator::kNoSpectralMorph;
    oscillator.warp_button->setToggleState(warp_active, dontSendNotification);
    oscillator.morph_button->setToggleState(morph_active, dontSendNotification);
    oscillator.panel->setSelectorFrameActive(oscillator.warp_button.get(), warp_active);
    oscillator.panel->setSelectorFrameActive(oscillator.morph_button.get(), morph_active);
    oscillator.wavetable->setDistortionType(warp);
    oscillator.wavetable->setSpectralMorphType(morph);
  }
}

void EasyInterface::showVoicesMenu(int oscillator_index) {
  OscillatorControls& oscillator = oscillators_[oscillator_index];
  int current = std::round(oscillator.voices->getValue());

  PopupItems options;
  for (int i = 1; i <= kEasyMaxUnisonVoices; ++i)
    options.addItem(i, std::to_string(i) + (i == 1 ? " voice" : " voices"), i == current);

  OpenGlToggleButton* button = oscillator.voices_button.get();
  showPopupSelector(button, Point<int>(0, button->getHeight()), options, [this, oscillator_index](int selection) {
    oscillators_[oscillator_index].voices->setValue(selection, sendNotificationSync);
    updateVoices();
  });
}

void EasyInterface::showWavetableBrowser(int oscillator_index) {
  OscillatorControls& oscillator = oscillators_[oscillator_index];
  if (oscillator.section == nullptr)
    return;

  EasyPanel* panel = oscillator.panel.get();
  Rectangle<int> bounds(0, panel->getTitleHeight(), kEasyBrowserWidth * size_ratio_, kEasyBrowserHeight * size_ratio_);
  showPopupBrowser(panel, bounds, LoadSave::getWavetableDirectories(), vital::kWavetableExtensionsList,
                   LoadSave::kWavetableFolderName, LoadSave::kAdditionalWavetableFoldersName);
}

void EasyInterface::showShapeMenu(int oscillator_index) {
  OscillatorControls& oscillator = oscillators_[oscillator_index];
  String current = oscillator.name->getText();

  PopupItems options;
  for (int i = 0; i < kEasyNumShapes; ++i)
    options.addItem(i, kEasyShapes[i].name, current == kEasyShapes[i].name);
  options.addItem(-1, "");
  options.addItem(kEasyBrowseWavetablesId, "Browse Wavetables...");

  OpenGlToggleButton* button = oscillator.shape_button.get();
  showPopupSelector(button, Point<int>(0, button->getHeight()), options, [this, oscillator_index](int selection) {
    if (selection == kEasyBrowseWavetablesId)
      showWavetableBrowser(oscillator_index);
    else
      selectShape(oscillator_index, selection);
  });
}

void EasyInterface::selectShape(int oscillator_index, int shape_index) {
  if (shape_index < 0 || shape_index >= kEasyNumShapes)
    return;

  FullInterface* parent = findParentComponentOfClass<FullInterface>();
  if (parent == nullptr)
    return;

  const EasyShape& shape = kEasyShapes[shape_index];
  const vital::WaveFrame* frame = vital::PredefinedWaveFrames::getWaveFrame(shape.shape);
  String encoded = Base64::toBase64(frame->time_domain, sizeof(float) * vital::WaveFrame::kWaveformSize);

  json keyframe = { { "position", 0 }, { "wave_data", encoded.toStdString() } };
  json component = { { "type", "Wave Source" }, { "interpolation", 1 }, { "interpolation_style", 1 },
                     { "keyframes", json::array({ keyframe }) } };
  json group = { { "components", json::array({ component }) } };
  json wavetable = { { "name", shape.name }, { "author", "" }, { "version", ProjectInfo::versionString },
                     { "remove_all_dc", true }, { "full_normalize", false },
                     { "groups", json::array({ group }) } };

  parent->loadWavetable(oscillator_index, wavetable);
  oscillators_[oscillator_index].wave_frame->setValue(0.0, sendNotificationSync);
  updateWavetableNames();
}

void EasyInterface::shiftOctave(int oscillator_index, int octaves) {
  SynthSlider* transpose = oscillators_[oscillator_index].transpose.get();
  double value = std::round(transpose->getValue()) + 12.0 * octaves;
  if (value < -kEasyMaxTranspose || value > kEasyMaxTranspose)
    return;

  transpose->setValue(value, sendNotificationSync);
  updateOctaves();
}

void EasyInterface::updateOctaves() {
  for (OscillatorControls& oscillator : oscillators_) {
    int semitones = std::round(oscillator.transpose->getValue());
    int octave = static_cast<int>(std::floor((semitones + 6) / 12.0));
    String text = "OCT " + String(octave > 0 ? "+" : "") + String(octave);
    oscillator.octave_label->setText(text);
  }
}

void EasyInterface::updateVoices() {
  for (OscillatorControls& oscillator : oscillators_) {
    int voices = std::round(oscillator.voices->getValue());
    oscillator.voices_button->setText(String(voices) + "V");
    oscillator.voices_button->setToggleState(voices > 1, dontSendNotification);
  }

  mono_button_->setToggleState(std::round(polyphony_->getValue()) <= 1, dontSendNotification);
}

void EasyInterface::updateMacroNames() {
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent == nullptr)
    return;

  for (int i = 0; i < kNumMacros; ++i) {
    String name = parent->getSynth()->getMacroName(i).toUpperCase();
    if (name.isEmpty())
      name = "MACRO " + String(i + 1);
    macro_name_buttons_[i]->setText(name);
  }
}

void EasyInterface::updateEffects() {
  for (int i = 0; i < kNumEffects; ++i) {
    EffectControls& effect = effects_[i];
    bool selected = i == selected_effect_;
    effect.select->setToggleState(selected, dontSendNotification);
    for (auto& knob : effect.knobs)
      knob->setVisible(selected);

    if (effect.rate_sync) {
      bool synced = effect.rate_sync->getValue() != 0.0;
      effect.rate_frequency->setVisible(selected && !synced);
      effect.rate_tempo->setVisible(selected && synced);
    }
  }
  effects_panel_->repaintBackground();
}

void EasyInterface::updateActiveDisplays() {
  for (OscillatorControls& oscillator : oscillators_)
    oscillator.wavetable->setActive(oscillator.on->getToggleState());
  filter_response_->setActive(filter_on_->getToggleState());
}
