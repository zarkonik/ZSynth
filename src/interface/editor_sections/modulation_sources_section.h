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
#include "modulation_tab_selector.h"
#include "synth_section.h"

// Column of draggable modulation sources (envelopes, LFOs, randoms, keyboard).
// Selecting a source tells listeners which editor to show.
class ModulationSourcesSection : public SynthSection, public ModulationTabSelector::Listener {
  public:
    enum SourceType {
      kEnvelope,
      kLfo,
      kRandom
    };

    class Listener {
      public:
        virtual ~Listener() = default;
        virtual void modulationSourceSelected(SourceType type, int index) = 0;
    };

    static constexpr int kMinEnvelopeModulationsToShow = 3;
    static constexpr int kMinLfoModulationsToShow = 4;
    static constexpr int kMinRandomModulationsToShow = 2;
    static constexpr int kNumKeyboardModulations = 8;

    ModulationSourcesSection();
    ~ModulationSourcesSection();

    void paintBackground(Graphics& g) override;
    void paintBackgroundShadow(Graphics& g) override;
    void resized() override;
    void reset() override;

    void checkNumShown();
    void modulationSelected(ModulationTabSelector* selector, int index) override;
    void addListener(Listener* listener) { listeners_.push_back(listener); }

  private:
    std::unique_ptr<ModulationTabSelector> envelope_tab_selector_;
    std::unique_ptr<ModulationTabSelector> lfo_tab_selector_;
    std::unique_ptr<ModulationTabSelector> random_tab_selector_;
    std::unique_ptr<ModulationTabSelector> keyboard_modulations_;
    std::vector<Listener*> listeners_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModulationSourcesSection)
};
