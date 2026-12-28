// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include <juce_audio_processors/juce_audio_processors.h>

int main() {
    const juce::ScopedJuceInitialiser_GUI initialiser;
    const juce::ScopedNoDenormals no_denormals;
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure(false);
    // use a fixed seed, so that a failure can be repeated
    runner.runAllTests(1);
    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i) {
        failures += runner.getResult(i)->failures;
    }
    return failures == 0 ? 0 : 1;
}
