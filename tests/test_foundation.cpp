// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "PluginProcessor.hpp"
#include "state/state_schema.hpp"
#include "state/user_folder.hpp"

#include "parameter_list.hpp"

namespace {
    class FoundationTest final : public juce::UnitTest {
    public:
        FoundationTest() :
            juce::UnitTest("Foundation", "foundation") {
        }

        void runTest() override {
            beginTest("The parameters are the same as upstream's");
            {
                PluginProcessor processor;
                compare("# host", processor);
                compare("# session only", processor.parameters_NA_.processor);
            }

            beginTest("Saving and restoring gives the same values");
            checkRoundTrip();

            beginTest("Nothing is shared with an installed ZL Equalizer 2");
            checkIdentity();
        }

    private:
        /** the lines of one part of parameters.txt, without the bands this build does not have */
        static juce::StringArray getExpected(const juce::String& part) {
            juce::StringArray lines, result;
            lines.addLines(juce::File(ZL_TEST_DATA).getChildFile("parameters.txt").loadFileAsString());
            bool inside = false;
            for (const auto& line : lines) {
                if (line.isEmpty()) {
                    continue;
                }
                if (line.startsWithChar('#')) {
                    inside = line == part;
                    continue;
                }
                const auto id = line.upToFirstOccurrenceOf("\t", false, false);
                const auto has_band = juce::CharacterFunctions::isDigit(id.getLastCharacter());
                if (inside && (!has_band || id.getTrailingIntValue() < static_cast<int>(zlp::kBandNum))) {
                    result.add(line);
                }
            }
            return result;
        }

        void compare(const juce::String& part, const juce::AudioProcessor& processor) {
            const auto expected = getExpected(part);
            const auto actual = zltest::describeParameters(processor);
            expect(!expected.isEmpty(), "parameters.txt has no lines for " + part);
            expectEquals(actual.size(), expected.size(), "number of parameters");
            for (int i = 0; i < juce::jmin(expected.size(), actual.size()); ++i) {
                expect(isSame(expected[i], actual[i]), "expected " + expected[i] + "\nbut got  " + actual[i]);
            }
        }

        /** compare the names as text and the values with a little room for rounding */
        static bool isSame(const juce::String& a, const juce::String& b) {
            const auto a_fields = juce::StringArray::fromTokens(a, "\t", "");
            const auto b_fields = juce::StringArray::fromTokens(b, "\t", "");
            if (a_fields.size() != b_fields.size()) {
                return false;
            }
            for (int i = 0; i < a_fields.size(); ++i) {
                const auto is_text = i < 2 || i == a_fields.size() - 1;
                if (is_text ? a_fields[i] != b_fields[i]
                            : !isClose(a_fields[i].getDoubleValue(), b_fields[i].getDoubleValue())) {
                    return false;
                }
            }
            return true;
        }

        static bool isClose(const double a, const double b) {
            return std::abs(a - b) <= 1e-5 + 1e-5 * std::abs(a);
        }

        void checkRoundTrip() {
            auto random = getRandom();
            PluginProcessor source;
            // a linked side filter follows the band, so give it random values while nothing is linked
            for (auto* para : getAllParameters(source)) {
                const auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(para);
                const auto is_link = ranged->paramID.startsWith(zlp::PSideLink::kID);
                para->setValueNotifyingHost(is_link ? 0.f : random.nextFloat());
            }
            checkSavedCopy(source);
            for (size_t i = 0; i < zlp::kBandNum; ++i) {
                source.parameters_.getParameter(zlp::PSideLink::kID + std::to_string(i))
                    ->setValueNotifyingHost(random.nextBool() ? 1.f : 0.f);
            }
            checkSavedCopy(source);
        }

        static juce::Array<juce::AudioProcessorParameter*> getAllParameters(PluginProcessor& p) {
            auto all = p.getParameters();
            all.addArray(p.parameters_NA_.processor.getParameters());
            return all;
        }

        void checkSavedCopy(PluginProcessor& source) {
            PluginProcessor destination;
            juce::MemoryBlock saved;
            source.getStateInformation(saved);
            destination.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));

            const auto from = getAllParameters(source), to = getAllParameters(destination);
            expectEquals(to.size(), from.size());
            for (int i = 0; i < juce::jmin(from.size(), to.size()); ++i) {
                const auto* a = dynamic_cast<juce::RangedAudioParameter*>(from[i]);
                const auto* b = dynamic_cast<juce::RangedAudioParameter*>(to[i]);
                expect(isClose(a->convertFrom0to1(a->getValue()), b->convertFrom0to1(b->getValue())), a->paramID);
            }

            // the names in the saved state are part of the format
            const auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
            expect(xml != nullptr && xml->hasTagName("ParaState"));
            if (xml != nullptr) {
                expect(xml->getChildByName("Para") != nullptr);
                expect(xml->getChildByName("State") != nullptr);
            }
        }

        void checkIdentity() {
            expect(JucePlugin_ManufacturerCode != 0x5a6c6975, "manufacturer code Zliu is ZL's");
            expect(JucePlugin_PluginCode != 0x45717532, "plugin code Equ2 is ZL's");
            expect(!juce::String(JucePlugin_Name).contains("ZL"));

            // look at the real folder, without making it
            const juce::ScopedValueSetter<juce::File> normal(zlstate::userFolderOverride(), juce::File());
            const auto folder = zlstate::getUserFolder();
            const auto data = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
            expect(folder.isAChildOf(data));
            expect(!folder.isAChildOf(data.getChildFile("ZL Audio")));
            expect(!folder.isAChildOf(data.getChildFile("Audio")));
        }
    };

    FoundationTest foundation_test;
}
