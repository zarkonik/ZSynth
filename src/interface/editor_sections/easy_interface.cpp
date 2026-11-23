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
#include "lfo_editor.h"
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
    { "CHORUS", "chorus_on",
      { { "chorus_voices", "VOICES" }, { nullptr, "RATE" }, { "chorus_mod_depth", "DEPTH" },
        { "chorus_feedback", "FEEDBACK" }, { "chorus_dry_wet", "MIX" } },
      "chorus_frequency", "chorus_tempo", "chorus_sync" },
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

  // FM and RM types name the oscillator they read from: A and B on the EASY page, C on ADVANCED only.
  String getEasyWarpName(int type, int oscillator_index) {
    String name = strings::kPhaseDistortionNames[type];
    if (type == vital::SynthOscillator::kFmOscillatorA || type == vital::SynthOscillator::kRmOscillatorA)
      name += " " + getEasyOscillatorLetter(vital::ProducersModule::getFirstModulationIndex(oscillator_index));
    else if (type == vital::SynthOscillator::kFmOscillatorB || type == vital::SynthOscillator::kRmOscillatorB)
      name += " " + getEasyOscillatorLetter(vital::ProducersModule::getSecondModulationIndex(oscillator_index));
    return name;
  }
  const char* kEasyLfoShapeNames[EasyInterface::kNumLfoShapes] = { "SINE", "TRI", "SAW", "SQR" };

  // Groups of the modulation target menu.
  const char* kEasyTargetGroupNames[] = { "OSC A", "OSC B", "OSC A+B", "FILTER" };
  constexpr int kEasyBothOscillatorsGroup = 2;
  constexpr int kEasyFilterGroup = 3;

  // Column widths of the two rows, relative to each other.
  const std::vector<float> kEasyTopRowWeights = { 315.0f, 315.0f, 330.0f, 370.0f };
  const std::vector<float> kEasyBottomRowWeights = { 300.0f, 330.0f, 330.0f, 370.0f };

  // Warp and morph selectors under the wavetable, relative to the panel's title height.
  constexpr float kEasyTypeBlockRatio = 1.7f;
  constexpr float kEasyTypeCaptionRatio = 0.4f;
  constexpr float kEasyTypeButtonFontSize = 11.0f;
  constexpr float kEasyEffectTabRatio = 0.8f;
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
  g.drawText(title_, title_x, 0, getWidth() - title_x, title_height, Justification::centredLeft);

  paintSelectorFrames(g);

  setLabelFont(g);
  for (auto& label : labels_) {
    if (label.first->isVisible())
      drawLabelForComponent(g, label.second, label.first);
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

void EasyPanel::sliderValueChanged(Slider* moved_slider) {
  if (slider_handler && slider_handler(moved_slider))
    return;
  SynthSection::sliderValueChanged(moved_slider);
}

void EasyPanel::buttonClicked(Button* clicked_button) {
  if (button_handler && button_handler(clicked_button))
    return;
  SynthSection::buttonClicked(clicked_button);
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
  createHiddenSlider(formant_x_, filter_panel, "filter_1_formant_x");
  createHiddenSlider(formant_y_, filter_panel, "filter_1_formant_y");
  createHiddenSlider(blend_transpose_, filter_panel, "filter_1_blend_transpose");
  createHiddenSlider(formant_transpose_, filter_panel, "filter_1_formant_transpose");
  createHiddenSlider(formant_resonance_, filter_panel, "filter_1_formant_resonance");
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

  createEnvelope(amp_envelope_, "env_1", "AMP ENV", mono_modulations, poly_modulations);
  createEnvelope(mod_envelope_, "env_2", "MOD ENV", mono_modulations, poly_modulations);
  createModulation(envelope_modulation_, mod_envelope_.panel.get(), "env_2", getModulationTargets(),
                   "filter_1_cutoff");

  // One LFO per oscillator by default; either can be pointed at any target.
  createLfo(0, synth_data, mono_modulations, poly_modulations, "osc_1_transpose");
  createLfo(1, synth_data, mono_modulations, poly_modulations, "osc_2_transpose");

  effects_panel_ = createPanel("easy_effects", "EFFECTS", Skin::kAllEffects);
  for (int i = 0; i < kNumEffects; ++i)
    createEffect(i);
  updateEffects();
  updateOscillatorTypes();

  setOpaque(false);
}

EasyInterface::~EasyInterface() { }

std::unique_ptr<EasyPanel> EasyInterface::createPanel(const String& name, const String& title,
                                                      Skin::SectionOverride skin_override) {
  std::unique_ptr<EasyPanel> panel = std::make_unique<EasyPanel>(name, title, skin_override);
  addSubSection(panel.get());
  panel->slider_handler = [this](Slider* slider) { return handleSlider(slider); };
  panel->button_handler = [this](Button* button) { return handleButton(button); };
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
  oscillator.panel = createPanel("easy_" + prefix, index == 0 ? "OSC A" : "OSC B", Skin::kOscillator);
  EasyPanel* panel = oscillator.panel.get();

  createPowerButton(oscillator.on, panel, prefix + "_on");
  panel->setPowerButton(oscillator.on.get());
  createKnob(oscillator.transpose, panel, prefix + "_transpose", "PITCH");
  createKnob(oscillator.detune, panel, prefix + "_unison_detune", "DETUNE");
  createKnob(oscillator.voices, panel, prefix + "_unison_voices", "VOICES");
  createKnob(oscillator.level, panel, prefix + "_level", "LEVEL");
  createKnob(oscillator.distortion, panel, prefix + "_distortion_amount", "WARP");
  createKnob(oscillator.spectral_morph, panel, prefix + "_spectral_morph_amount", "MORPH");
  createHiddenSlider(oscillator.wave_frame, panel, prefix + "_wave_frame");
  createHiddenSlider(oscillator.distortion_phase, panel, prefix + "_distortion_phase");
  createHiddenSlider(oscillator.distortion_type, panel, prefix + "_distortion_type");
  createHiddenSlider(oscillator.spectral_morph_type, panel, prefix + "_spectral_morph_type");

  // Not synth parameters: they open the type menus. They light up while a type other than None is chosen.
  oscillator.warp_button = std::make_unique<OpenGlToggleButton>("easy_" + prefix + "_warp_type");
  oscillator.morph_button = std::make_unique<OpenGlToggleButton>("easy_" + prefix + "_morph_type");
  for (OpenGlToggleButton* button : { oscillator.warp_button.get(), oscillator.morph_button.get() }) {
    button->setClickingTogglesState(false);
    panel->addPanelButton(button);
  }
  panel->addSelectorFrame(oscillator.warp_button.get(), "WARP");
  panel->addSelectorFrame(oscillator.morph_button.get(), "MORPH");

  oscillator.wavetable = std::make_unique<Wavetable3d>(index, mono_modulations, poly_modulations);
  panel->addPanelComponent(oscillator.wavetable.get());
  oscillator.wavetable->setFrameSlider(oscillator.wave_frame.get());
  oscillator.wavetable->setSpectralMorphSlider(oscillator.spectral_morph.get());
  oscillator.wavetable->setDistortionSlider(oscillator.distortion.get());
  oscillator.wavetable->setDistortionPhaseSlider(oscillator.distortion_phase.get());
  oscillator.wavetable->setRenderType(Wavetable3d::kWave2d);

  oscillator.name = std::make_unique<PlainTextComponent>("wavetable_name", "");
  oscillator.name->setFontType(PlainTextComponent::kLight);
  panel->addPanelComponent(oscillator.name.get());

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
    for (int i = 0; i < kNumOscillators; ++i)
      destinations.push_back("osc_" + std::to_string(i + 1) + "_" + target.second);
    targets.push_back({ String("Osc A+B ") + target.first, target.first, destinations, kEasyBothOscillatorsGroup });
  }

  targets.push_back({ "Filter Cutoff", "Cutoff", { "filter_1_cutoff" }, kEasyFilterGroup });
  targets.push_back({ "Filter Resonance", "Resonance", { "filter_1_resonance" }, kEasyFilterGroup });
  return targets;
}

void EasyInterface::createModulation(SimpleModulation& modulation, EasyPanel* panel, const std::string& source,
                                     std::vector<ModulationTarget> targets, const std::string& default_destination) {
  modulation.source = source;
  modulation.targets = std::move(targets);
  for (int i = 0; i < modulation.targets.size(); ++i) {
    const std::vector<std::string>& destinations = modulation.targets[i].destinations;
    if (destinations.size() == 1 && destinations[0] == default_destination)
      modulation.target_index = i;
  }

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
                              const vital::output_map& poly_modulations, const std::string& default_destination) {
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

  createModulation(lfo.modulation, panel, lfo.prefix, getModulationTargets(), default_destination);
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
  int group_width = panel->getWidth() * 0.6f;
  int group_x = panel->getWidth() - 2 * margin - group_width;
  int button_y = (title_height - button_size) / 2;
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

  int half_width = (display.getWidth() - margin) / 2;
  int caption_height = block_height * kEasyTypeCaptionRatio;
  Rectangle<int> warp_frame(display.getX(), block_y, half_width, block_height);
  Rectangle<int> morph_frame(display.getRight() - half_width, block_y, half_width, block_height);
  oscillator.warp_button->setBounds(warp_frame.withTrimmedTop(caption_height).reduced(margin));
  oscillator.morph_button->setBounds(morph_frame.withTrimmedTop(caption_height).reduced(margin));
  panel->setSelectorFrameBounds(oscillator.warp_button.get(), warp_frame);
  panel->setSelectorFrameBounds(oscillator.morph_button.get(), morph_frame);

  placeKnobsInArea(getKnobRowBounds(panel), { oscillator.transpose.get(), oscillator.detune.get(),
                                              oscillator.voices.get(), oscillator.level.get(),
                                              oscillator.distortion.get(), oscillator.spectral_morph.get() });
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
  float tab_width = (area.getWidth() - (kNumEffects - 1) * margin) / static_cast<float>(kNumEffects);
  int power_size = tab_height * 0.5f;
  for (int i = 0; i < kNumEffects; ++i) {
    int x = area.getX() + std::round(i * (tab_width + margin));
    int right = area.getX() + std::round(i * (tab_width + margin) + tab_width);
    effects_[i].on->setBounds(x, area.getY() + (tab_height - power_size) / 2, power_size, power_size);
    int select_x = effects_[i].on->getRight() + margin;
    effects_[i].select->setBounds(select_x, area.getY(), right - select_x, tab_height);
  }

  Rectangle<int> controls_area = area.withTrimmedTop(tab_height + margin);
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

void EasyInterface::resized() {
  int padding = findValue(Skin::kLargePadding);
  int row_height = (getHeight() - padding) / 2;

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

  place_row({ oscillators_[0].panel.get(), oscillators_[1].panel.get(), filter_panel_.get(),
              amp_envelope_.panel.get() }, kEasyTopRowWeights, 0, row_height);
  place_row({ mod_envelope_.panel.get(), lfos_[0].panel.get(), lfos_[1].panel.get(), effects_panel_.get() },
            kEasyBottomRowWeights, row_height + padding, getHeight() - row_height - padding);

  for (OscillatorControls& oscillator : oscillators_)
    layoutOscillator(oscillator);

  // Filter: on, type buttons, response and the three main knobs.
  EasyPanel* filter_panel = filter_panel_.get();
  int filter_margin = filter_panel->findValue(Skin::kWidgetMargin);
  int type_width = filter_panel->getTitleHeight() * 1.2f;
  int types_width = kNumFilterTypes * type_width + (kNumFilterTypes - 1) * filter_margin;
  layoutTitleRow(filter_panel, filter_on_.get(), filter_types_[0].get(), types_width);
  filter_types_[0]->setSize(type_width, filter_types_[0]->getHeight());
  for (int i = 1; i < kNumFilterTypes; ++i)
    filter_types_[i]->setBounds(filter_types_[i - 1]->getBounds().translated(type_width + filter_margin, 0));
  filter_response_->setBounds(getDisplayBounds(filter_panel));
  placeKnobsInArea(getKnobRowBounds(filter_panel), { cutoff_.get(), resonance_.get(), drive_.get() });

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
}

void EasyInterface::visibilityChanged() {
  // Wavetables can change on the ADVANCED page while this one is hidden.
  if (isShowing())
    updateWavetableNames();
}

void EasyInterface::reset() {
  SynthSection::reset();
  amp_envelope_.editor->resetPositions();
  mod_envelope_.editor->resetPositions();
  for (LfoControls& lfo : lfos_)
    lfo.editor->resetPositions();
  updateWavetableNames();
  updateModulations();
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
  for (LfoControls& lfo : lfos_)
    updateLfoRate(lfo);
  updateEffects();
  updateOscillatorTypes();
  updateActiveDisplays();
  updateModulations();
}

void EasyInterface::setValue(const std::string& name, vital::mono_float value, NotificationType notification) {
  // Panels are registered before their controls exist, so this section's merged lookup is empty.
  for (SynthSection* panel : sub_sections_)
    panel->setValue(name, value, notification);

  for (int i = 0; i < kNumOscillators; ++i) {
    std::string prefix = "osc_" + std::to_string(i + 1);
    if (name == prefix + "_spectral_morph_type" || name == prefix + "_distortion_type")
      updateOscillatorTypes();
  }

  if (name == "filter_1_model")
    filter_response_->setModel(static_cast<vital::constants::FilterModel>(static_cast<int>(value)));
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

  updateActiveDisplays();
}

void EasyInterface::setSkinValues(const Skin& skin, bool top_level) {
  SynthSection::setSkinValues(skin, top_level);

  for (OscillatorControls& oscillator : oscillators_) {
    // The oscillator skin's large button font doesn't fit the warp and morph type names.
    oscillator.panel->setSkinValue(Skin::kButtonFontSize, kEasyTypeButtonFontSize);
    oscillator.wavetable->setViewSettings(skin.getValue(Skin::kWavetableHorizontalAngle),
                                          skin.getValue(Skin::kWavetableVerticalAngle),
                                          skin.getValue(Skin::kWavetableDrawWidth),
                                          skin.getValue(Skin::kWavetableWaveHeight),
                                          skin.getValue(Skin::kWavetableYOffset));
  }
}

void EasyInterface::setOscillatorSections(OscillatorSection* first, OscillatorSection* second) {
  oscillators_[0].section = first;
  oscillators_[1].section = second;
  updateWavetableNames();
}

void EasyInterface::updateModulations() {
  syncModulation(envelope_modulation_);
  for (LfoControls& lfo : lfos_)
    syncModulation(lfo.modulation);
}

bool EasyInterface::handleSlider(Slider* slider) {
  if (slider == envelope_modulation_.amount.get()) {
    setModulationAmount(envelope_modulation_);
    return true;
  }
  for (LfoControls& lfo : lfos_) {
    if (slider == lfo.modulation.amount.get()) {
      setModulationAmount(lfo.modulation);
      return true;
    }
  }

  // Parameter sliders: update the display, then let the panel send the value to the synth.
  if (slider == blend_.get())
    updateFilterType();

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

    if (button == lfo.modulation.target_button.get()) {
      showTargetMenu(lfo.modulation);
      return true;
    }
  }

  for (int i = 0; i < kNumOscillators; ++i) {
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

  if (button == envelope_modulation_.target_button.get()) {
    showTargetMenu(envelope_modulation_);
    return true;
  }

  return false;
}

void EasyInterface::syncModulation(SimpleModulation& modulation) {
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent == nullptr || changing_modulation_)
    return;

  // The connected target with the most destinations wins, so A+B shows as A+B and not as A alone.
  SynthBase* synth = parent->getSynth();
  float amount = 0.0f;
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
      modulation.target_index = i;
      best_size = destinations.size();
    }
  }

  modulation.amount->setValue(amount, dontSendNotification);
  modulation.amount->redoImage();
  updateTargetText(modulation);
}

void EasyInterface::setModulationAmount(SimpleModulation& modulation) {
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent == nullptr)
    return;

  // Connecting and disconnecting notify the GUI, which would otherwise read the amount back mid drag.
  changing_modulation_ = true;
  SynthBase* synth = parent->getSynth();
  float amount = modulation.amount->getValue();

  for (const std::string& destination : modulation.targets[modulation.target_index].destinations) {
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
  if (index < 0 || index >= modulation.targets.size() || index == modulation.target_index)
    return;

  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent == nullptr)
    return;

  // Move the connection: drop the old destinations, then connect the new ones with the same amount.
  changing_modulation_ = true;
  for (const std::string& old_destination : modulation.targets[modulation.target_index].destinations) {
    if (parent->getSynth()->getConnectionIndex(modulation.source, old_destination) >= 0)
      parent->disconnectModulation(modulation.source, old_destination);
  }
  changing_modulation_ = false;

  modulation.target_index = index;
  updateTargetText(modulation);
  if (modulation.amount->getValue() != 0.0f)
    setModulationAmount(modulation);
}

void EasyInterface::showTargetMenu(SimpleModulation& modulation) {
  // Groups on the left (OSC A, OSC B, OSC A+B, FILTER), their targets on the right.
  int current_group = modulation.targets[modulation.target_index].group;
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
  modulation.target_button->setText("TO: " + modulation.targets[modulation.target_index].name.toUpperCase());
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
      oscillators_[i].name->setText(wavetable->getName());
      oscillators_[i].wavetable->invalidateWaveform();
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
