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
#include "synth_button.h"
#include "synth_section.h"

// Row of on/off toggles for every effect, always visible under the synth view.
// The toggles drive the effect sections' own power buttons, so parameter changes,
// presets and automation all go through one place.
class EffectsStripSection : public SynthSection {
  public:
    static constexpr int kNumEffects = 9;

    EffectsStripSection();
    ~EffectsStripSection();

    void paintBackground(Graphics& g) override;
    void resized() override;
    void buttonClicked(Button* clicked_button) override;

    void setTargets(const std::map<std::string, ToggleButton*>& effect_buttons);

  private:
    std::unique_ptr<OpenGlToggleButton> toggles_[kNumEffects];
    ToggleButton* targets_[kNumEffects];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectsStripSection)
};
