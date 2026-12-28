// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <juce_graphics/juce_graphics.h>

namespace zlpanel::sound {
    /**
     * the font of the new interface; the only place that knows which one it is
     *
     * SPEC.md asks for Figtree in three weights. Until it is embedded this is Inter Medium, the font the plugin already
     * has. It has one weight, so semi-bold text is made a little bolder here, and it has no minus sign and no
     * ellipsis, so these are drawn here too. Use it through a juce::SharedResourcePointer.
     */
    class SoundFont {
    public:
        enum class Weight { kRegular, kMedium, kSemiBold };

        /** a line of text as a shape: it starts at x = 0 and its middle is at y = 0 */
        struct Line {
            juce::Path path;
            /** what makes it bolder; filled on its own, because the two overlap */
            juce::Path edge;
            float width{0.f};

            void fill(juce::Graphics& g, const juce::AffineTransform& transform) const;
        };

        SoundFont();

        /** the font for normal text; size is the size of the em square, as in CSS */
        [[nodiscard]] juce::Font getFont(float size) const;

        [[nodiscard]] Line getLine(const juce::String& text, float size, Weight weight) const;

        /** draw one line with its middle at y; it is left of, around or right of x */
        void draw(juce::Graphics& g, const juce::String& text, float x, float y, float size, Weight weight,
                  juce::Justification justification = juce::Justification::left) const;

    private:
        juce::Typeface::Ptr typeface_;
    };
}
