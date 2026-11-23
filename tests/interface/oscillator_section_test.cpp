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

#include "oscillator_section_test.h"
#include "oscillator_section.h"
#include "popup_browser.h"
#include "synth_gui_interface.h"

namespace {
  class UnpaintedSynthGui : public Component, public SynthGuiInterface {
    public:
      UnpaintedSynthGui(SynthBase* synth) : SynthGuiInterface(synth, false) { }
  };
}

void OscillatorSectionTest::runTest() {
  vital::SoundEngine* engine = createSynthEngine();
  MessageManager::getInstance();
  std::unique_ptr<MessageManagerLock> lock = std::make_unique<MessageManagerLock>();
  OscillatorSection oscillator_section(nullptr, 1, engine->getMonoModulations(), engine->getPolyModulations());

  beginTest("Wavetable metadata is safe before painting or attachment");
  expect(oscillator_section.getFileName().empty());
  expect(oscillator_section.getFileAuthor().empty());
  {
    // EASY delegates its wavetable arrows to an ADVANCED oscillator that has never been painted.
    UnpaintedSynthGui gui(getSynthBase());
    gui.addChildComponent(oscillator_section);
    vital::Wavetable* wavetable = getSynthBase()->getWavetable(1);
    wavetable->setName("Unpainted wavetable");
    wavetable->setAuthor("Metadata regression");
    expect(!oscillator_section.isVisible());
    expectEquals(String(oscillator_section.getFileName()), String("Unpainted wavetable"));
    expectEquals(String(oscillator_section.getFileAuthor()), String("Metadata regression"));

    PopupBrowser browser;
    browser.setOwner(&oscillator_section);
    gui.removeChildComponent(&oscillator_section);
  }
  lock.reset();

  runStressRandomTest(&oscillator_section);
  deleteSynthEngine();
}

static OscillatorSectionTest oscillator_section_test;
