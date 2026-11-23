/* Copyright 2013-2019 Matt Tytel
 *
 * vital is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * vital is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with vital.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "modulation_interface.h"

#include "envelope_section.h"
#include "lfo_section.h"
#include "random_section.h"
#include "synth_gui_interface.h"

ModulationInterface::ModulationInterface(SynthGuiData* synth_data) : SynthSection("modulation") {
  for (int i = 0; i < vital::kNumEnvelopes; ++i) {
    std::string string_num = std::to_string(i + 1);
    std::string prefix = "env_" + string_num;
    envelopes_[i] = std::make_unique<EnvelopeSection>("ENVELOPE " + string_num, prefix,
                                                      synth_data->mono_modulations, synth_data->poly_modulations);
    addSubSection(envelopes_[i].get());
    envelopes_[i]->setVisible(i == 0);
  }

  for (int i = 0; i < vital::kNumLfos; ++i) {
    std::string string_num = std::to_string(i + 1);
    std::string prefix = "lfo_" + string_num;
    lfos_[i] = std::make_unique<LfoSection>("LFO " + string_num, prefix, synth_data->synth->getLfoSource(i),
                                            synth_data->mono_modulations, synth_data->poly_modulations);
    addSubSection(lfos_[i].get());
    lfos_[i]->setVisible(false);
  }

  for (int i = 0; i < vital::kNumRandomLfos; ++i) {
    std::string string_num = std::to_string(i + 1);
    std::string prefix = "random_" + string_num;
    random_lfos_[i] = std::make_unique<RandomSection>("RANDOM " + string_num, prefix,
                                                      synth_data->mono_modulations, synth_data->poly_modulations);
    addSubSection(random_lfos_[i].get());
    random_lfos_[i]->setVisible(false);
  }

  setOpaque(false);
}

ModulationInterface::~ModulationInterface() { }

void ModulationInterface::paintBackground(Graphics& g) {
  paintBody(g);
  paintChildrenBackgrounds(g);
  paintBorder(g);
}

void ModulationInterface::paintBackgroundShadow(Graphics& g) {
  paintTabShadow(g, getLocalBounds());
}

void ModulationInterface::resized() {
  Rectangle<int> bounds = getLocalBounds();
  for (int i = 0; i < vital::kNumEnvelopes; ++i)
    envelopes_[i]->setBounds(bounds);
  for (int i = 0; i < vital::kNumLfos; ++i)
    lfos_[i]->setBounds(bounds);
  for (int i = 0; i < vital::kNumRandomLfos; ++i)
    random_lfos_[i]->setBounds(bounds);

  SynthSection::resized();
}

void ModulationInterface::reset() {
  for (int i = 0; i < vital::kNumEnvelopes; ++i) {
    if (envelopes_[i]->isVisible())
      envelopes_[i]->reset();
  }
  for (int i = 0; i < vital::kNumLfos; ++i) {
    if (lfos_[i]->isVisible())
      lfos_[i]->reset();
  }
  for (int i = 0; i < vital::kNumRandomLfos; ++i) {
    if (random_lfos_[i]->isVisible())
      random_lfos_[i]->reset();
  }
}

void ModulationInterface::modulationSourceSelected(ModulationSourcesSection::SourceType type, int index) {
  for (int i = 0; i < vital::kNumEnvelopes; ++i)
    envelopes_[i]->setVisible(type == ModulationSourcesSection::kEnvelope && i == index);
  for (int i = 0; i < vital::kNumLfos; ++i)
    lfos_[i]->setVisible(type == ModulationSourcesSection::kLfo && i == index);
  for (int i = 0; i < vital::kNumRandomLfos; ++i)
    random_lfos_[i]->setVisible(type == ModulationSourcesSection::kRandom && i == index);

  SynthSection* selected = nullptr;
  if (type == ModulationSourcesSection::kEnvelope)
    selected = envelopes_[index].get();
  else if (type == ModulationSourcesSection::kLfo)
    selected = lfos_[index].get();
  else
    selected = random_lfos_[index].get();

  Image image(Image::ARGB, 1, 1, false);
  Graphics g(image);
  selected->paintOpenGlChildrenBackgrounds(g);
  selected->reset();

  // Editors of different types draw different backgrounds in the same area.
  repaintBackground();
}
