// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "sound_font.hpp"

#include "BinaryData.h"

namespace zlpanel::sound {
    namespace {
        // all in parts of the size

        /** from the middle of a line down to its baseline */
        constexpr float kBaseline = .35f;
        /** the middle of the digits above the baseline */
        constexpr float kSignMiddle = .364f;
        constexpr float kMinusAdvance = .60f;
        constexpr float kMinusWidth = .44f;
        constexpr float kMinusHeight = .092f;
        /** added all around to make the medium weight semi-bold */
        constexpr float kBolder = .012f;
    }

    void SoundFont::Line::fill(juce::Graphics& g, const juce::AffineTransform& transform) const {
        g.fillPath(path, transform);
        if (!edge.isEmpty()) {
            g.fillPath(edge, transform);
        }
    }

    SoundFont::SoundFont() {
#if defined(JUCE_WINDOWS)
        typeface_ = juce::Typeface::createSystemTypefaceFor(BinaryData::InterSubsetMediumNoHinting_ttf,
                                                            BinaryData::InterSubsetMediumNoHinting_ttfSize);
#else
        typeface_ = juce::Typeface::createSystemTypefaceFor(BinaryData::InterSubsetMedium_ttf,
                                                            BinaryData::InterSubsetMedium_ttfSize);
#endif
    }

    juce::Font SoundFont::getFont(const float size) const {
        return juce::FontOptions(typeface_).withPointHeight(size);
    }

    SoundFont::Line SoundFont::getLine(const juce::String& text, const float size, const Weight weight) const {
        const auto font = getFont(size);
        const auto baseline = kBaseline * size;
        const auto minus = juce::String::charToString(static_cast<juce::juce_wchar>(0x2212));

        Line line;
        auto rest = text.replace(juce::String::charToString(static_cast<juce::juce_wchar>(0x2026)), "...");
        while (rest.isNotEmpty()) {
            if (rest.startsWith(minus)) {
                const auto height = kMinusHeight * size;
                line.path.addRectangle(line.width + (kMinusAdvance - kMinusWidth) * .5f * size,
                                       baseline - kSignMiddle * size - height * .5f, kMinusWidth * size, height);
                line.width += kMinusAdvance * size;
                rest = rest.substring(1);
                continue;
            }
            const auto part = rest.upToFirstOccurrenceOf(minus, false, false);
            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText(font, part, line.width, baseline);
            glyphs.createPath(line.path);
            line.width += juce::GlyphArrangement::getStringWidth(font, part);
            rest = rest.substring(part.length());
        }
        if (weight == Weight::kSemiBold && !line.path.isEmpty()) {
            juce::PathStrokeType(2.f * kBolder * size, juce::PathStrokeType::curved)
                .createStrokedPath(line.edge, line.path);
        }
        return line;
    }

    void SoundFont::draw(juce::Graphics& g, const juce::String& text, const float x, const float y, const float size,
                         const Weight weight, const juce::Justification justification) const {
        const auto line = getLine(text, size, weight);
        const auto shift = justification.testFlags(juce::Justification::horizontallyCentred) ? .5f
            : justification.testFlags(juce::Justification::right) ? 1.f : 0.f;
        line.fill(g, juce::AffineTransform::translation(x - shift * line.width, y));
    }
}
