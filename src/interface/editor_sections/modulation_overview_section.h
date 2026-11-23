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
#include "synth_section.h"

// Always-visible list of active modulation connections: source, destination and amount.
// Editing still happens on the knobs and on the MATRIX page.
class ModulationOverviewSection : public SynthSection {
  public:
    ModulationOverviewSection();
    ~ModulationOverviewSection();

    void paintBackground(Graphics& g) override;
    void resized() override;

    void updateModulations();

  private:
    class ConnectionList : public OpenGlImageComponent {
      public:
        ConnectionList() : OpenGlImageComponent("connection_list") {
          setInterceptsMouseClicks(false, false);
        }

        void paint(Graphics& g) override;

      private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ConnectionList)
    };

    int getTitleHeight();

    std::unique_ptr<ConnectionList> connection_list_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModulationOverviewSection)
};
