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

#include "modulation_overview_section.h"

#include "fonts.h"
#include "modulation_connection_processor.h"
#include "modulation_matrix.h"
#include "skin.h"
#include "synth_gui_interface.h"
#include "synth_parameters.h"

namespace {
  constexpr int kOverviewRowsShown = 7;
  constexpr float kOverviewTextHeightRatio = 0.4f;
  constexpr float kOverviewRowGapRatio = 0.12f;

  const String kOverviewTitle = "MODULATIONS";
  const String kOverviewEmptyText = "Drag a source onto a knob to modulate it";

  String getOverviewDestinationText(const std::string& destination) {
    if (vital::Parameters::isParameter(destination))
      return vital::Parameters::getDisplayName(destination);
    return destination;
  }

  String getOverviewAmountText(float amount) {
    int percent = std::round(amount * 100.0f);
    return (percent > 0 ? "+" : "") + String(percent) + "%";
  }
}

void ModulationOverviewSection::ConnectionList::paint(Graphics& g) {
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent == nullptr || getWidth() <= 0 || getHeight() <= 0)
    return;

  vital::ModulationConnectionBank& bank = parent->getSynth()->getModulationBank();
  std::vector<vital::ModulationConnection*> connections;
  for (int i = 0; i < vital::kMaxModulationConnections; ++i) {
    vital::ModulationConnection* connection = bank.atIndex(i);
    if (!connection->source_name.empty() && !connection->destination_name.empty())
      connections.push_back(connection);
  }

  Colour source_color = findColour(Skin::kWidgetPrimary1, true);
  Colour text_color = findColour(Skin::kBodyText, true);
  Colour row_color = findColour(Skin::kTextComponentBackground, true);
  Colour track_color = findColour(Skin::kWidgetBackground, true);
  Colour center_color = findColour(Skin::kLightenScreen, true);

  float width = getWidth();
  float row_height = getHeight() / (1.0f * kOverviewRowsShown);
  float row_gap = row_height * kOverviewRowGapRatio;
  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(row_height * kOverviewTextHeightRatio));

  if (connections.empty()) {
    g.setColour(text_color.withMultipliedAlpha(0.6f));
    g.drawText(kOverviewEmptyText, getLocalBounds(), Justification::centred);
    return;
  }

  float padding = row_height * 0.3f;
  float source_width = width * 0.24f;
  float bar_width = width * 0.2f;
  float value_width = width * 0.13f;
  float destination_x = padding + source_width;
  float bar_x = width - padding - value_width - bar_width;
  float destination_width = bar_x - destination_x - padding;
  float bar_height = row_height * 0.18f;

  int num_connections = static_cast<int>(connections.size());
  int rows_with_connections = num_connections > kOverviewRowsShown ? kOverviewRowsShown - 1 : num_connections;

  for (int i = 0; i < rows_with_connections; ++i) {
    vital::ModulationConnection* connection = connections[i];
    float amount = std::max(-1.0f, std::min(1.0f, connection->modulation_processor->currentBaseValue()));
    float alpha = connection->modulation_processor->isBypassed() ? 0.4f : 1.0f;

    Rectangle<float> row(0.0f, i * row_height, width, row_height - row_gap);
    g.setColour(row_color);
    g.fillRoundedRectangle(row, row_gap);

    float text_y = row.getY();
    float text_height = row.getHeight();
    g.setColour(source_color.withMultipliedAlpha(alpha));
    g.drawText(ModulationMatrix::getUiSourceDisplayName(connection->source_name),
               Rectangle<float>(padding, text_y, source_width, text_height), Justification::centredLeft, true);

    g.setColour(text_color.withMultipliedAlpha(alpha));
    g.drawText(getOverviewDestinationText(connection->destination_name),
               Rectangle<float>(destination_x, text_y, destination_width, text_height), Justification::centredLeft, true);

    // Amount is shown as a bar growing from the center, like a bipolar knob.
    float bar_y = row.getCentreY() - bar_height / 2.0f;
    float center_x = bar_x + bar_width / 2.0f;
    g.setColour(track_color);
    g.fillRoundedRectangle(bar_x, bar_y, bar_width, bar_height, bar_height / 2.0f);
    g.setColour(source_color.withMultipliedAlpha(alpha));
    float fill_width = std::abs(amount) * bar_width / 2.0f;
    float fill_x = amount >= 0.0f ? center_x : center_x - fill_width;
    g.fillRoundedRectangle(fill_x, bar_y, fill_width, bar_height, bar_height / 2.0f);
    g.setColour(center_color);
    g.fillRect(center_x - 0.5f, bar_y - bar_height / 2.0f, 1.0f, 2.0f * bar_height);

    g.setColour(text_color.withMultipliedAlpha(alpha));
    g.drawText(getOverviewAmountText(amount), Rectangle<float>(width - padding - value_width, text_y, value_width, text_height),
               Justification::centredRight, false);
  }

  if (num_connections > rows_with_connections) {
    int hidden = num_connections - rows_with_connections;
    Rectangle<float> row(0.0f, rows_with_connections * row_height, width, row_height - row_gap);
    g.setColour(text_color.withMultipliedAlpha(0.6f));
    g.drawText("+" + String(hidden) + " more on the MATRIX page", row, Justification::centred, true);
  }
}

ModulationOverviewSection::ModulationOverviewSection() : SynthSection("modulation_overview") {
  connection_list_ = std::make_unique<ConnectionList>();
  addOpenGlComponent(connection_list_.get());

  setSkinOverride(Skin::kModulationMatrix);
  setOpaque(false);
}

ModulationOverviewSection::~ModulationOverviewSection() { }

int ModulationOverviewSection::getTitleHeight() {
  return getTitleWidth();
}

void ModulationOverviewSection::paintBackground(Graphics& g) {
  paintBody(g);
  paintBorder(g);

  int widget_margin = findValue(Skin::kWidgetMargin);
  g.setColour(findColour(Skin::kHeadingText, true));
  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(getTitleHeight() * 0.4f));
  g.drawText(kOverviewTitle, 2 * widget_margin, 0, getWidth() - 4 * widget_margin, getTitleHeight(), Justification::centredLeft);

  paintOpenGlChildrenBackgrounds(g);
}

void ModulationOverviewSection::resized() {
  int widget_margin = findValue(Skin::kWidgetMargin);
  int title_height = getTitleHeight();
  connection_list_->setBounds(widget_margin, title_height, getWidth() - 2 * widget_margin,
                              getHeight() - title_height - widget_margin);
  SynthSection::resized();
  updateModulations();
}

void ModulationOverviewSection::updateModulations() {
  connection_list_->redrawImage(true);
}
