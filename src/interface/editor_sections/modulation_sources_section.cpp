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

#include "modulation_sources_section.h"

#include "synth_constants.h"

namespace {
  const char* kKeyboardModulationStrings[] = {
    "note",
    "velocity",
    "lift",
    "note_in_octave",
    "aftertouch",
    "slide",
    "stereo",
    "random"
  };

  constexpr float kKeyboardRowWeight = 0.7f;
}

ModulationSourcesSection::ModulationSourcesSection() : SynthSection("modulation_sources") {
  envelope_tab_selector_ = std::make_unique<ModulationTabSelector>("env", vital::kNumEnvelopes);
  lfo_tab_selector_ = std::make_unique<ModulationTabSelector>("lfo", vital::kNumLfos);
  random_tab_selector_ = std::make_unique<ModulationTabSelector>("random", vital::kNumRandomLfos);

  envelope_tab_selector_->setMinModulationsShown(kMinEnvelopeModulationsToShow);
  lfo_tab_selector_->setMinModulationsShown(kMinLfoModulationsToShow);
  random_tab_selector_->setMinModulationsShown(kMinRandomModulationsToShow);

  for (ModulationTabSelector* selector : { envelope_tab_selector_.get(), lfo_tab_selector_.get(),
                                           random_tab_selector_.get() }) {
    addSubSection(selector);
    selector->addListener(this);
    selector->registerModulationButtons(this);
    selector->enableSelections();
    selector->drawBorders(true);
    selector->setHorizontalLayout(true);
  }

  keyboard_modulations_ = std::make_unique<ModulationTabSelector>("keyboard", kNumKeyboardModulations,
                                                                  kKeyboardModulationStrings);
  addSubSection(keyboard_modulations_.get());
  keyboard_modulations_->registerModulationButtons(this);
  keyboard_modulations_->getButton(3)->overrideText("OCT NOTE");
  keyboard_modulations_->getButton(4)->overrideText("PRESSURE");
  keyboard_modulations_->drawBorders(true);
  keyboard_modulations_->setHorizontalLayout(true);

  setOpaque(false);
}

ModulationSourcesSection::~ModulationSourcesSection() { }

void ModulationSourcesSection::paintBackground(Graphics& g) {
  paintChildrenBackgrounds(g);
}

void ModulationSourcesSection::paintBackgroundShadow(Graphics& g) {
  for (ModulationTabSelector* selector : { envelope_tab_selector_.get(), lfo_tab_selector_.get(),
                                           random_tab_selector_.get(), keyboard_modulations_.get() }) {
    if (selector->isVisible())
      paintTabShadow(g, selector->getBounds());
  }
}
void ModulationSourcesSection::resized() {
  int padding = getPadding();
  int width = getWidth();
  float total_rows = kMinEnvelopeModulationsToShow + kMinLfoModulationsToShow + kMinRandomModulationsToShow +
                     kKeyboardRowWeight * kNumKeyboardModulations;
  float row_height = (getHeight() - 3 * padding) / total_rows;

  int envelope_height = std::round(row_height * kMinEnvelopeModulationsToShow);
  envelope_tab_selector_->setBounds(0, 0, width, envelope_height);

  int lfo_y = envelope_tab_selector_->getBottom() + padding;
  int lfo_height = std::round(row_height * kMinLfoModulationsToShow);
  lfo_tab_selector_->setBounds(0, lfo_y, width, lfo_height);

  int random_y = lfo_tab_selector_->getBottom() + padding;
  int random_height = std::round(row_height * kMinRandomModulationsToShow);
  random_tab_selector_->setBounds(0, random_y, width, random_height);

  int keyboard_y = random_tab_selector_->getBottom() + padding;
  keyboard_modulations_->setBounds(0, keyboard_y, width, getHeight() - keyboard_y);

  float font_size = getModFontSize();
  envelope_tab_selector_->setFontSize(font_size);
  lfo_tab_selector_->setFontSize(font_size);
  random_tab_selector_->setFontSize(font_size);
  keyboard_modulations_->setFontSize(font_size);

  SynthSection::resized();
}

void ModulationSourcesSection::reset() {
  // Each selector reports its first source as selected, so reset envelopes last to show and highlight ENV 1.
  keyboard_modulations_->reset();
  random_tab_selector_->reset();
  lfo_tab_selector_->reset();
  envelope_tab_selector_->reset();
}

void ModulationSourcesSection::checkNumShown() {
  envelope_tab_selector_->checkNumShown(true);
  lfo_tab_selector_->checkNumShown(true);
  random_tab_selector_->checkNumShown(true);
  keyboard_modulations_->checkNumShown(true);
}

void ModulationSourcesSection::modulationSelected(ModulationTabSelector* selector, int index) {
  SourceType type;
  if (selector == envelope_tab_selector_.get())
    type = kEnvelope;
  else if (selector == lfo_tab_selector_.get())
    type = kLfo;
  else if (selector == random_tab_selector_.get())
    type = kRandom;
  else
    return;

  // Only the source whose editor is showing stays highlighted.
  for (ModulationTabSelector* other : { envelope_tab_selector_.get(), lfo_tab_selector_.get(),
                                        random_tab_selector_.get() }) {
    if (other != selector)
      other->clearSelection();
  }

  for (Listener* listener : listeners_)
    listener->modulationSourceSelected(type, index);
}
