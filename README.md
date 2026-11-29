# ZSynth

**ZSynth** is a free and open-source wavetable synthesizer by **DayGZax**, built for producers who want big sounds without a steep learning curve.

![ZSynth](docs/screenshot.png)

ZSynth is built on a GPL-licensed open-source synthesis engine (see [Credits](#credits)). On top of it, ZSynth has a new one-page interface: every control you need for sound design sits on a single clean screen, with no tabs or hidden pages.

- **Formats:** VST3 plugin and Standalone app
- **Platform:** Windows 10/11, 64-bit
- **License:** GPLv3

## Features

- **3 wavetable oscillators**
  - Sine, Triangle, Saw, Square and Pulse shapes, or any wavetable from your library
  - Octave shift, unison (1–16 voices), pitch, detune and level
  - Warp modes (FM, RM, sync, bend and more) and Morph
- **Filter with 8 models:** Analog, Dirty, Ladder, Digital, Diode, Formant, Comb, Phaser
- **Envelopes:** amp envelope and mod envelope
- **2 LFOs** with drawable shapes and tempo sync
- **4 macros** you can rename and assign to targets in one click
- **9 effects:** Distortion, OTT, EQ, Filter, Chorus, Flanger, Phaser, Delay, Reverb
- **Voice controls:** Mono, Legato and Glide, plus a noise generator
- **Formats for sounds:** presets are saved as `.zspreset` files and banks as `.zsynth` files

## Download

Ready-to-use builds, including the **DayGZax factory soundbank** (40 presets), are available on Gumroad:

**[Get ZSynth on Gumroad](https://zarkon58.gumroad.com/l/zsynth)**

Installation steps are in `INSTALL.txt` inside the download. In short:
1. Copy `ZSynth.vst3` to `C:\Program Files\Common Files\VST3\`.
2. Rescan plugins in your DAW.
3. The presets install themselves the first time ZSynth opens.

## Building from source

### Requirements

- Windows 10/11, 64-bit
- Visual Studio 2026 with the **Desktop development with C++** workload (toolset v145)

JUCE and the VST3 SDK are included in the repository, so no other downloads are needed.

### Build

Open `plugin/builds/vs17/ZSynth.sln` in Visual Studio. Choose **Release | x64** and build the solution.

You can also build from a Developer Command Prompt:

```bat
cd plugin\builds\vs17
msbuild ZSynth_SharedCode.vcxproj /p:Configuration=Release /p:Platform=x64 /m
msbuild ZSynth_StandalonePlugin.vcxproj /p:Configuration=Release /p:Platform=x64 /m
msbuild ZSynth_VST3.vcxproj /p:Configuration=Release /p:Platform=x64 /m
```

The build creates two files:
- `plugin/builds/vs17/x64/Release/VST3/ZSynth.vst3`
- `plugin/builds/vs17/x64/Release/Standalone Plugin/ZSynth.exe`

After the build, the VST3 project tries to copy the plugin to `C:\Program Files\Common Files\VST3\`. That step fails if Visual Studio is not running as administrator, or if a DAW has the plugin loaded. You can ignore the error and copy the file yourself.

### Factory soundbank

The factory presets are **not part of this repository**. A build from source has no factory presets, but it works the same in every other way.

If `DayGZaxZSynthSoundBank.zsynth` is in the repository root at build time, it is embedded into the plugin. ZSynth then extracts it to `Documents\ZSynth\` the first time it opens.

### Packaging

```powershell
powershell -ExecutionPolicy Bypass -File tools\package_release.ps1
```

This creates `dist/ZSynth_v<version>_Win64.zip` with the plugin, the standalone app, `INSTALL.txt` and the license.

## Where files are stored

| What | Location |
| --- | --- |
| Factory presets | `Documents\ZSynth\DayGZaxZSynthSoundBank\` |
| Your presets | `Documents\ZSynth\User\Presets\` |
| Settings | `%APPDATA%\ZSynth\` |

## Contributing

Bug reports and suggestions are welcome in [Issues](https://github.com/zarkonik/ZSynth/issues).

## License

ZSynth is free software under the **GNU General Public License v3.0**; see [LICENSE](LICENSE). It comes with no warranty.

The DayGZax factory soundbank is a separate product. It is not covered by this repository.

## Credits

- **Vital** by Matt Tytel, the original synth engine (GPLv3)
- **JUCE** framework (GPLv3)
- **Steinberg VST3 SDK** (GPLv3). VST is a trademark of Steinberg Media Technologies GmbH.

ZSynth is an independent project. It is not affiliated with or endorsed by Vital Audio or Matt Tytel.
