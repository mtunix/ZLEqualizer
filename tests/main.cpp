// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

// Runs the tests. Without arguments it runs all of them; otherwise only the categories named:
//
//     UntitledEQ_Tests [--list] [category ...]
//
// It returns 0 only if at least one test ran and none failed.

#include <iostream>

#include <juce_gui_basics/juce_gui_basics.h>

#include "temporary_user_folder.hpp"

namespace {
    class ConsoleRunner final : public juce::UnitTestRunner {
        void logMessage(const juce::String& message) override {
            std::cout << message << std::endl;
        }
    };
}

int main(const int argc, char* argv[]) {
    const juce::ScopedJuceInitialiser_GUI juce_initialiser;
    const zltest::TemporaryUserFolder user_folder;

    const auto categories = juce::UnitTest::getAllCategories();
    juce::Array<juce::UnitTest*> tests;
    if (argc < 2) {
        tests = juce::UnitTest::getAllTests();
    }
    for (int i = 1; i < argc; ++i) {
        const auto name = juce::String::fromUTF8(argv[i]);
        if (name == "--list") {
            std::cout << categories.joinIntoString("\n") << std::endl;
            return 0;
        }
        if (!categories.contains(name)) {
            std::cerr << "There is no category \"" << name << "\". There are: "
                << categories.joinIntoString(", ") << std::endl;
            return 1;
        }
        tests.addArray(juce::UnitTest::getTestsInCategory(name));
    }

    ConsoleRunner runner;
    runner.setAssertOnFailure(false);
    runner.runTests(tests);

    int passes = 0, failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i) {
        passes += runner.getResult(i)->passes;
        failures += runner.getResult(i)->failures;
    }
    std::cout << passes << " checks passed, " << failures << " failed" << std::endl;
    return failures == 0 && passes > 0 ? 0 : 1;
}
