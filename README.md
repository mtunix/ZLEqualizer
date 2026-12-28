# Untitled EQ (working title)

[![License](https://img.shields.io/badge/License-AGPLv3-blue.svg)](https://opensource.org/license/agpl-v3)

**This is an unnamed work in progress, not a finished plugin.** It is a fork, changed since December 2026, of
[ZL Equalizer 2](https://github.com/ZL-Audio/ZLEqualizer) by ZL Audio, and it is not made, endorsed or supported by ZL Audio.
If you want an equalizer to use today, get ZL Equalizer 2 from [their releases](https://github.com/ZL-Audio/ZLEqualizer/releases).

The aim of the fork is a new interface that draws the equalizer on the sound itself, on ZL Equalizer 2's audio engine. The sound stays the same.
What it will look like, how it is built and how far it is: [docs/new-interface](docs/new-interface/README.md).

- The name, the plugin codes and the icon are placeholders and will change. Do not use a build in a project you want to open again later.
- There are no releases. You can build it yourself, see below. You get the new interface unless you turn it off.
- It has its own IDs and its own settings folder, so it can sit beside an installed ZL Equalizer 2.
- Please report problems with this fork here, not to ZL Audio.
- [CHANGELOG.md](CHANGELOG.md) is the changelog of ZL Equalizer 2, up to the version this fork is based on.

## Build from Source

### Install Dependencies

Please make sure `Clang` (`AppleClang 16+` or `LLVM/Clang 17+`), `cmake 3.25+`, `ninja` are installed and configured on your OS.

On Linux, you can install the remaining dependencies with the following command:

```console
sudo apt-get update && sudo apt install libasound2-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libfreetype-dev libfontconfig1-dev libxi-dev
```

### Clone and Build

Once you have set up the environment, you can get the code of this fork, populate all submodules, then configure & build the code. Please set:

- the variable `ZL_JUCE_FORMATS` as a list of plugin formats that you want, e.g., `"VST3;LV2"`
- the variable `ZL_EQ_BAND_NUM` as the number of bands, default 24 bands
  - The plugins built with different `ZL_EQ_BAND_NUM` may NOT be compatible with each other.
- the variable `ZL_HWY_STATIC_TARGET` as the SIMD target
  - If you are on x86-64 and your CPU supports SSE2, set `ZL_HWY_STATIC_TARGET=SSE2`.
  - If you are on x86-64 and your CPU supports SSE2/SSE4, set `ZL_HWY_STATIC_TARGET=SSE4`.
  - If you are on x86-64 and your CPU supports SSE2/SSE4/AVX2, set `ZL_HWY_STATIC_TARGET=AVX2`.
  - If you are on arm64, set `ZL_HWY_STATIC_TARGET=NEON`.
- If there are multiple compilers on your OS, you may need to pass extra flags to maker sure that cmake uses `LLVM/Clang`.
  - On Linux, you may pass `-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++`.
  - On Windows, you may pass `-DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl`.
- `ZL_NEW_INTERFACE=OFF` for the old interface; the new one is the default.

```console
git clone -b new-interface <address of this repository>
cd ZLEqualizer
git submodule update --init --recursive
cmake -B Builds -G Ninja -DCMAKE_BUILD_TYPE=Release -DZL_JUCE_FORMATS="VST3;LV2" -DZL_HWY_STATIC_TARGET="NEON" .
cmake --build Builds --config Release
```

After building, the plugins should have been copied to the corresponding folders. If you want to disable the copy process, you can pass `-DZL_JUCE_COPY_PLUGIN=FALSE`, find the binary folders under `Builds/UntitledEQ_artefacts/Release` and copy them manually.

## Privacy Policy

The plugin runs completely offline. It does not collect telemetry or analytics and will not transfer any information to other networked systems.

## AI Transparency

The changes in this fork are largely written by LLMs, under the direction of the fork's owner. ZL Equalizer 2 states that LLMs have assisted its development since October 2026.

## License

This fork is licensed under AGPLv3, as found in [LICENSE.md](LICENSE.md), like ZL Equalizer 2, which it is based on. The logos of ZL Audio and ZL Equalizer are not covered by AGPLv3 and are not used here.

ZL Equalizer 2: Copyright (c) 2023-2026 [zsliu98](https://github.com/zsliu98)

JUCE framework from [JUCE](https://github.com/juce-framework/JUCE)

JUCE template from [pamplejuce](https://github.com/sudara/pamplejuce)

[Highway](https://github.com/google/highway) by [Google](https://github.com/google)

[Material Symbols](https://github.com/google/material-design-icons) by [Google](https://github.com/google)

[inter](https://github.com/rsms/inter) by [The Inter Project Authors](https://github.com/rsms/inter)

## References

Darabundit, Champ C., and Jonathan S. Abel. [*Conformal Maps for the Discretization of Analog Filters Near the Nyquist Limit.*](https://www.dafx.de/paper-archive/2021/proceedings/papers/DAFx20in21_paper_15.pdf). DAFx. (2021).

Yuriy Ivantsov. *On the Ideal Bilinear and Biquadratic Digital Filter*. (2025).

Yuriy Ivantsov. *On the State Space of a Linear Digital Filter*. (2025).

Tomás Oliveira e Silva. [*Rational Orthonormal Functions on the Unit Circle and on the Imaginary Axis, with Applications in System Identification*](https://sweet.ua.pt/tos/bib/8.2.pdf). (1999).

Cleve Moler. [*Makima Piecewise Cubic Interpolation*](https://blogs.mathworks.com/cleve/2019/04/29/makima-piecewise-cubic-interpolation/). MathWorks Blogs. (2019).

Nigel Redmon. *Cascading filters*. (2016).

___

Martin Vicanek. *Matched One-Pole Digital Shelving Filters*. (2019).

Martin Vicanek. *Matched Second Order Digital Filters*. (2016).

Aaron Wishnick. *Time-Varying Filters for Musical Applications*. DAFx. (2014).
