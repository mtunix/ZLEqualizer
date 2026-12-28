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

namespace zlstate {
    /**
     * a folder to use in place of the user's own, empty for the normal one
     *
     * Test programs set it before they build a processor or an editor, so they never touch real settings.
     */
    inline juce::File& userFolderOverride() {
        static juce::File folder;
        return folder;
    }

    /**
     * the one place that decides where settings and presets are kept
     *
     * It is made from this plugin's own company and product name. Nothing is read from, moved out of or deleted
     * from the folders of an installed ZL Equalizer 2.
     */
    inline juce::File getUserFolder() {
        if (const auto& folder = userFolderOverride(); folder != juce::File()) {
            return folder;
        }
        return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile(JucePlugin_Manufacturer)
            .getChildFile(JucePlugin_Name);
    }
}
