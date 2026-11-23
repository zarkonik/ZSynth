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

#include "effects_strip_section.h"

#include "fonts.h"
#include "skin.h"

namespace {
  struct StripEffectInfo {
    const char* parameter;
    const char* label;
  };

  const StripEffectInfo kStripEffects[EffectsStripSection::kNumEffects] = {
    { "chorus_on", "CHORUS" },
    { "compressor_on", "COMP" },
    { "delay_on", "DELAY" },
    { "distortion_on", "DIST" },
    { "eq_on", "EQ" },
    { "filter_fx_on", "FILTER" },
    { "flanger_on", "FLANGER" },
    { "phaser_on", "PHASER" },
    { "reverb_on", "REVERB" }
  };

  const String kEffectsStripTitle = "FX";
}

EffectsStripSection::EffectsStripSection() : SynthSection("effects_strip") {
  for (int i = 0; i < kNumEffects; ++i) {
    targets_[i] = nullptr;

    // Not registered with addButton: these names are not parameters, the targets are.
    toggles_[i] = std::make_unique<OpenGlToggleButton>(String("effects_strip_") + kStripEffects[i].parameter);
    toggles_[i]->setText(kStripEffects[i].label);
    toggles_[i]->addListener(this);
    addAndMakeVisible(toggles_[i].get());
    addOpenGlComponent(toggles_[i]->getGlComponent());
  }

  setOpaque(false);
}

EffectsStripSection::~EffectsStripSection() {
  for (ToggleButton* target : targets_) {
    if (target)
      target->removeListener(this);
  }
}

void EffectsStripSection::setTargets(const std::map<std::string, ToggleButton*>& effect_buttons) {
  for (int i = 0; i < kNumEffects; ++i) {
    auto found = effect_buttons.find(kStripEffects[i].parameter);
    if (found == effect_buttons.end())
      continue;

    targets_[i] = found->second;
    targets_[i]->addListener(this);
    toggles_[i]->setToggleState(targets_[i]->getToggleState(), dontSendNotification);
  }
}

void EffectsStripSection::paintBackground(Graphics& g) {
  paintBody(g);
  paintChildrenBackgrounds(g);

  int title_width = toggles_[0]->getX();
  g.setColour(findColour(Skin::kHeadingText, true));
  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(findValue(Skin::kButtonFontSize) * 1.2f));
  g.drawText(kEffectsStripTitle, 0, 0, title_width, getHeight(), Justification::centred);
}

void EffectsStripSection::resized() {
  int widget_margin = findValue(Skin::kWidgetMargin);
  int title_width = 3 * getHeight() / 2;
  int button_height = getHeight() - 2 * widget_margin;
  float button_width = (getWidth() - title_width - widget_margin) / (1.0f * kNumEffects);

  for (int i = 0; i < kNumEffects; ++i) {
    int x = title_width + std::round(i * button_width);
    int right = title_width + std::round((i + 1) * button_width);
    toggles_[i]->setBounds(x, widget_margin, right - x - widget_margin, button_height);
  }

  SynthSection::resized();
}

void EffectsStripSection::buttonClicked(Button* clicked_button) {
  for (int i = 0; i < kNumEffects; ++i) {
    if (clicked_button == toggles_[i].get()) {
      // Behaves like clicking the effect's own power button.
      if (targets_[i])
        targets_[i]->setToggleState(toggles_[i]->getToggleState(), sendNotificationSync);
      return;
    }
    if (clicked_button == targets_[i]) {
      toggles_[i]->setToggleState(targets_[i]->getToggleState(), dontSendNotification);
      return;
    }
  }
}
