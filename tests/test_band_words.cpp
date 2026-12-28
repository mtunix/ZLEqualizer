// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "../source/panel/sound_view/band_words.hpp"

#include <clocale>
#include <tuple>
#include <utility>

namespace {
    using namespace zlpanel::sound;

    juce::String utf8(const char* text) {
        return juce::String::fromUTF8(text);
    }

    class BandWordsTest final : public juce::UnitTest {
    public:
        BandWordsTest() : juce::UnitTest("Band words", "sound_view") {
        }

        void runTest() override {
            testNumbers();
            testSentences();
            testLabels();
            testParsing();
            testLocale();
        }

    private:
        void testNumbers() {
            beginTest("Words by frequency");
            for (const auto& [freq, word] : {
                     std::pair{28.0, "Rumble"}, {47.9, "Rumble"}, {48.0, "Boom"}, {129.9, "Boom"}, {130.0, "Mud"},
                     {379.9, "Mud"}, {380.0, "Boxy"}, {799.9, "Boxy"}, {800.0, "Nasal"}, {1899.0, "Nasal"},
                     {1900.0, "Harsh"}, {4999.0, "Harsh"}, {5000.0, "Sharp S"}, {8999.0, "Sharp S"},
                     {9000.0, "Air"}, {19000.0, "Air"}
                 }) {
                expectEquals(getZone(freq), juce::String(word));
            }

            // the expected texts of this test and the next one were printed by the mock's own code
            beginTest("Numbers look as in the mock");
            for (const auto& [freq, text] : {
                     std::pair{28.0, "28 Hz"}, {47.99, "48 Hz"}, {999.4, "999 Hz"}, {1000.0, "1.0 kHz"},
                     {1049.0, "1.0 kHz"}, {1050.0, "1.1 kHz"}, {2600.0, "2.6 kHz"}, {18999.0, "19.0 kHz"}
                 }) {
                expectEquals(formatFreq(freq), juce::String(text));
            }
            for (const auto& [gain, text, short_text] : {
                     std::tuple{4.0, "+4.0 dB", "+4 dB"}, {-9.0, "−9.0 dB", "−9 dB"}, {0.0, "0.0 dB", "0 dB"},
                     {.04, "0.0 dB", "0 dB"}, {-.05, "−0.1 dB", "−0.1 dB"}, {.25, "+0.3 dB", "+0.3 dB"},
                     {-7.5, "−7.5 dB", "−7.5 dB"}, {24.0, "+24.0 dB", "+24 dB"}, {1.15, "+1.1 dB", "+1.1 dB"},
                     {-10.0, "−10.0 dB", "−10 dB"}
                 }) {
                expectEquals(formatGain(gain), utf8(text));
                expectEquals(formatShortGain(gain), utf8(short_text));
            }
            for (const auto& [field, value, text] : {
                     std::tuple{Field::kGain, 4.0, "+4.0 dB"}, {Field::kFreq, 400.0, "400 Hz"},
                     {Field::kWidth, .35, "0.35 oct"}, {Field::kWidth, .9, "0.90 oct"},
                     {Field::kWidth, 4.0, "4.00 oct"}, {Field::kWidth, 1.05, "1.05 oct"},
                     {Field::kThreshold, -40.0, "−40 dB"},
                     {Field::kThreshold, -41.5, "−42 dB"}, {Field::kThreshold, 0.0, "0 dB"},
                     {Field::kThreshold, -.4, "0 dB"}, {Field::kThreshold, -.5, "−1 dB"}, {Field::kAttack, 4.0, "4.0 ms"},
                     {Field::kAttack, .5, "0.5 ms"}, {Field::kAttack, 9.96, "10.0 ms"},
                     {Field::kAttack, 90.5, "91 ms"}, {Field::kRelease, 90.0, "90 ms"},
                     {Field::kRelease, 1500.0, "1500 ms"}
                 }) {
                expectEquals(formatField(field, value), utf8(text));
            }
        }

        void testSentences() {
            const BandText low_cut{Shape::kLowCut, 38.0};
            const BandText boxy{Shape::kBell, 400.0, -9.0};
            const BandText harsh{Shape::kBell, 2600.0, 4.0};
            const BandText sharp{Shape::kBell, 6800.0, -8.0, true, true};

            beginTest("What a band does");
            expectEquals(describeChange(low_cut), juce::String("Removes everything below 38 Hz"));
            expectEquals(describeChange({Shape::kHighCut, 12000.0}), juce::String("Removes everything above 12.0 kHz"));
            expectEquals(describeChange(boxy), juce::String("Boxy: 9.0 dB quieter"));
            expectEquals(describeChange(harsh), juce::String("Harsh: 4.0 dB louder"));
            expectEquals(describeChange({Shape::kLowShelf, 100.0, 6.0}), juce::String("Below 100 Hz: 6.0 dB louder"));
            expectEquals(describeChange({Shape::kHighShelf, 8000.0, -3.0}),
                         juce::String("Above 8.0 kHz: 3.0 dB quieter"));
            expectEquals(describeChange({Shape::kBell, 1000.0, .049}), juce::String("No change yet"));
            expectEquals(describeChange({Shape::kLowShelf, 1000.0, 0.0}), juce::String("No change yet"));

            beginTest("The sentence in the panel");
            expectEquals(getPanelText(boxy), juce::String("Boxy: 9.0 dB quieter"));
            expectEquals(getPanelText(sharp), juce::String("Sharp S: 8.0 dB quieter, when too loud"));
            expectEquals(getPanelText({Shape::kBell, 400.0, -9.0, false}), juce::String("Switched off"));
            expectEquals(getPanelText({Shape::kLowCut, 38.0, 0.0, true, true}),
                         juce::String("Removes everything below 38 Hz"));

            beginTest("Tags at the pointer");
            expectEquals(getBandTag(harsh), juce::String("Harsh: 4.0 dB louder at 2.6 kHz"));
            expectEquals(getBandTag(boxy), juce::String("Boxy: 9.0 dB quieter at 400 Hz"));
            expectEquals(getBandTag(low_cut), juce::String("Removes everything below 38 Hz"));
            expectEquals(getBandTag({Shape::kHighShelf, 8000.0, -3.0}), juce::String("Above 8.0 kHz: 3.0 dB quieter"));
            expectEquals(getBandTag({Shape::kBell, 1000.0, 0.0}), juce::String("No change yet at 1.0 kHz"));
            expectEquals(getPlaceTag(240.0), juce::String("Mud, 240 Hz"));
            expectEquals(getListenTag(240.0), juce::String("Hearing mud, 240 Hz"));
            expectEquals(getListenTag(6900.0), juce::String("Hearing sharp s, 6.9 kHz"));

            beginTest("Names for screen readers");
            expectEquals(getDotName(boxy), utf8("Boxy, 400 Hz, −9.0 dB"));
            expectEquals(getDotName(low_cut), juce::String("Rumble, 38 Hz, low cut"));
            expectEquals(getPanelName(boxy), juce::String("Band at 400 Hz"));
        }

        void expectLabel(const BandLabel& label, const char* first, const char* second) {
            expectEquals(label.first, utf8(first));
            expectEquals(label.second, utf8(second));
        }

        void testLabels() {
            beginTest("Labels");
            expectLabel(getBandLabel({Shape::kBell, 400.0, -9.0}), "−9 dB", "Boxy");
            expectLabel(getBandLabel({Shape::kBell, 2600.0, 4.5}), "+4.5 dB", "Harsh");
            expectLabel(getBandLabel({Shape::kHighShelf, 9500.0, 3.0}), "+3 dB", "Air");
            expectLabel(getBandLabel({Shape::kLowCut, 38.0}), "Below 38 Hz", "removed");
            expectLabel(getBandLabel({Shape::kHighCut, 12000.0}), "Above 12.0 kHz", "removed");

            beginTest("Labels of a dynamic band");
            BandText band{Shape::kBell, 6800.0, -8.0, true, true};
            expectLabel(getBandLabel(band), "−8 dB", "Sharp S");
            expectLabel(getBandLabel(band, 0.0), "−8 dB", "waiting");
            expectLabel(getBandLabel(band, -.49), "−8 dB", "waiting");
            expectLabel(getBandLabel(band, -7.5), "−8 dB", "now −7.5 dB");
            band.waiting_gain = -2.0;
            expectLabel(getBandLabel(band), "−2 … −8 dB", "Sharp S");
            expectLabel(getBandLabel(band, -2.1), "−2 … −8 dB", "waiting");
            expectLabel(getBandLabel(band, -5.0), "−2 … −8 dB", "now −5.0 dB");
        }

        void expectParsed(const Field field, const char* text, const double value) {
            const auto parsed = parseField(field, utf8(text));
            expect(parsed.has_value(), utf8(text));
            expectWithinAbsoluteError(parsed.value_or(-1e9), value, 1e-9, utf8(text));
        }

        void testParsing() {
            beginTest("Typed numbers");
            expectParsed(Field::kFreq, "2.5k", 2500.0);
            expectParsed(Field::kFreq, "2,5 K", 2500.0);
            expectParsed(Field::kFreq, " 2.6 kHz ", 2600.0);
            expectParsed(Field::kFreq, ".5k", 500.0);
            expectParsed(Field::kFreq, "400 Hz", 400.0);
            expectParsed(Field::kFreq, "440", 440.0);
            expectParsed(Field::kFreq, "20", 20.0);
            expectParsed(Field::kFreq, "25 Hz", 25.0);
            expectParsed(Field::kFreq, "2.5 kHz", 2500.0);
            expectParsed(Field::kGain, "-6", -6.0);
            expectParsed(Field::kGain, "−6", -6.0);
            expectParsed(Field::kGain, "–6", -6.0);
            expectParsed(Field::kGain, "+4.0 dB", 4.0);
            expectParsed(Field::kGain, "−9.0\xc2\xa0" "dB", -9.0);
            expectParsed(Field::kGain, "3.", 3.0);
            expectParsed(Field::kWidth, "0,7", .7);
            expectParsed(Field::kWidth, "0.35 oct", .35);
            expectParsed(Field::kThreshold, "−40 dB", -40.0);
            expectParsed(Field::kThreshold, "30", -30.0);
            expectParsed(Field::kAttack, "4.0 ms", 4.0);
            expectParsed(Field::kRelease, "1.2 s", 1200.0);

            beginTest("Thousands");
            expectParsed(Field::kFreq, "1.000", 1000.0);
            expectParsed(Field::kFreq, "1,000", 1000.0);
            expectParsed(Field::kFreq, "1,000 Hz", 1000.0);
            expectParsed(Field::kFreq, "12.500Hz", 12500.0);
            expectParsed(Field::kFreq, "1,250.5 Hz", 1250.5);
            expectParsed(Field::kFreq, "1.250,5", 1250.5);
            expectParsed(Field::kRelease, "1,000 ms", 1000.0);
            // here it is a decimal point
            expectParsed(Field::kFreq, "1.000k", 1000.0);
            expectParsed(Field::kFreq, "2,125 kHz", 2125.0);
            expectParsed(Field::kFreq, "100.000", 100.0);
            expectParsed(Field::kFreq, "62.50", 62.5);
            expectParsed(Field::kFreq, "2.5", 10.0);
            expectParsed(Field::kWidth, "1.000", 1.0);
            expectParsed(Field::kAttack, "4.000", 4.0);
            expectParsed(Field::kRelease, "0.900 s", 900.0);
            expectParsed(Field::kGain, "1.000", 1.0);

            beginTest("Values out of range become the nearest one in range");
            expectParsed(Field::kGain, "99", 24.0);
            expectParsed(Field::kGain, "-99", -24.0);
            expectParsed(Field::kFreq, "5", 10.0);
            expectParsed(Field::kFreq, "-5", 10.0);
            expectParsed(Field::kFreq, "99k", 20000.0);
            expectParsed(Field::kWidth, "0", .1);
            expectParsed(Field::kThreshold, "-200", -80.0);
            expectParsed(Field::kAttack, "1 s", 200.0);
            expectParsed(Field::kRelease, "1", 10.0);

            beginTest("Junk is rejected");
            for (const auto* text : {
                     "", "  ", "abc", "-", "−", "k", ".", ",", "--6", "- 6", "1.2.3", "1.234,5", "6 apples",
                     "6 k", "6 Hz", "nan", "inf", "Infinity", "0x10", "1e3", "∞"
                 }) {
                expect(!parseField(Field::kGain, utf8(text)).has_value(), utf8(text));
            }
            expect(!parseField(Field::kFreq, "6 dB").has_value());
            expect(!parseField(Field::kFreq, "2k5").has_value());
            for (const auto* text : {"1,000,000", "1.2.3", "1,00,000", "0,000.5", "1.000.5"}) {
                expect(!parseField(Field::kFreq, text).has_value(), text);
            }
            expect(!parseField(Field::kWidth, "1 Hz").has_value());
            expect(!parseField(Field::kAttack, "4 min").has_value());
            expect(!parseField(Field::kFreq, juce::String::repeatedString("9", 400)).has_value());

            beginTest("What the panel shows can be typed back");
            for (const auto& [field, value] : {
                     std::pair{Field::kGain, -7.5}, {Field::kFreq, 400.0}, {Field::kFreq, 2600.0},
                     {Field::kWidth, .35}, {Field::kThreshold, -41.0}, {Field::kAttack, 4.5}, {Field::kRelease, 1500.0}
                 }) {
                expectWithinAbsoluteError(parseField(field, formatField(field, value)).value_or(-1e9), value, 1e-9);
            }
        }

        void testLocale() {
            beginTest("A computer that writes 0,7 gets the same texts");
            const juce::String old(std::setlocale(LC_ALL, nullptr));
            auto found = false;
            for (const auto* name : {"de_DE.UTF-8", "de_DE.utf8", "de_DE", "fr_FR.UTF-8", "German"}) {
                found = found || std::setlocale(LC_ALL, name) != nullptr;
            }
            if (!found) {
                logMessage("No such language is installed here, so this shows nothing");
            }
            expectEquals(formatField(Field::kWidth, .7), juce::String("0.70 oct"));
            expectParsed(Field::kWidth, "0.7", .7);
            expectParsed(Field::kWidth, "0,7", .7);
            std::setlocale(LC_ALL, old.toRawUTF8());
        }
    };

    BandWordsTest band_words_test;
}
