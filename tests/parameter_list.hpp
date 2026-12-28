// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace zltest {
    /**
     * describe every parameter of a processor, one line each, in the order the host sees them
     *
     * The fields are split by tabs: ID, name, minimum, maximum, interval, the values at a quarter, half and
     * three quarters of the way, default, and the choices if there are any.
     * tests/data/parameters.txt was written with this function from the code of upstream commit aa92a630.
     */
    inline juce::StringArray describeParameters(const juce::AudioProcessor& processor) {
        juce::StringArray lines;
        for (const auto* p : processor.getParameters()) {
            const auto* para = dynamic_cast<const juce::RangedAudioParameter*>(p);
            if (para == nullptr) {
                lines.add("not a ranged parameter");
                continue;
            }
            const auto& range = para->getNormalisableRange();
            juce::StringArray fields{para->paramID, para->getName(1024)};
            for (const auto value : {range.start, range.end, range.interval,
                                     para->convertFrom0to1(.25f), para->convertFrom0to1(.5f),
                                     para->convertFrom0to1(.75f), para->convertFrom0to1(para->getDefaultValue())}) {
                fields.add(juce::String(value, 5));
            }
            fields.add(para->isDiscrete() ? para->getAllValueStrings().joinIntoString("|") : juce::String());
            lines.add(fields.joinIntoString("\t"));
        }
        return lines;
    }
}
