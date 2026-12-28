// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

#include <juce_core/juce_core.h>

/**
 * everything the new interface says about a band, and reading the numbers a user types
 *
 * the language settings of the computer never change the result
 * making text allocates: keep it until the numbers change instead of asking for it in every picture
 */
namespace zlpanel::sound {
    enum class Shape { kBell, kLowShelf, kHighShelf, kLowCut, kHighCut };

    /** what the words need to know about a band */
    struct BandText {
        Shape shape{Shape::kBell};
        double freq{1000.0};
        /** in dB; for a band that works only when too loud, the gain while the sound is too loud */
        double gain{0.0};
        bool on{true};
        /** only when too loud */
        bool dynamic{false};
        /** the gain of a dynamic band while it waits; only old sessions have something other than 0 */
        double waiting_gain{0.0};
    };

    /** the values of a band that can be typed */
    enum class Field { kGain, kFreq, kWidth, kThreshold, kAttack, kRelease };

    struct FieldRange {
        double low, high;
    };

    /** the two lines at a band */
    struct BandLabel {
        /** in the band's colour */
        juce::String first;
        juce::String second;
    };

    [[nodiscard]] inline bool isCut(const Shape shape) {
        return shape == Shape::kLowCut || shape == Shape::kHighCut;
    }

    // names

    /** the word for a place in the sound, e.g., Boxy */
    [[nodiscard]] inline juce::String getZone(const double freq) {
        struct Zone {
            const char* name;
            double end;
        };
        static constexpr std::array<Zone, 7> kZones{{
            {"Rumble", 48.0}, {"Boom", 130.0}, {"Mud", 380.0}, {"Boxy", 800.0},
            {"Nasal", 1900.0}, {"Harsh", 5000.0}, {"Sharp S", 9000.0}
        }};
        for (const auto& zone : kZones) {
            if (freq < zone.end) {
                return zone.name;
            }
        }
        return "Air";
    }

    [[nodiscard]] inline juce::String getShapeName(const Shape shape) {
        switch (shape) {
        case Shape::kBell: return "Bell";
        case Shape::kLowShelf: return "Low shelf";
        case Shape::kHighShelf: return "High shelf";
        case Shape::kLowCut: return "Low cut";
        case Shape::kHighCut: return "High cut";
        }
        return {};
    }

    [[nodiscard]] inline juce::String getFieldName(const Field field) {
        switch (field) {
        case Field::kGain: return "Gain";
        case Field::kFreq: return "Frequency";
        case Field::kWidth: return "Width";
        case Field::kThreshold: return "Threshold";
        case Field::kAttack: return "Attack";
        case Field::kRelease: return "Release";
        }
        return {};
    }

    /** the lowest and highest value of a slider; the frequencies are those of the picture */
    [[nodiscard]] constexpr FieldRange getFieldRange(const Field field) {
        switch (field) {
        case Field::kGain: return {-24.0, 24.0};
        case Field::kFreq: return {28.0, 19000.0};
        case Field::kWidth: return {.1, 4.0};
        case Field::kThreshold: return {-80.0, 0.0};
        case Field::kAttack: return {.5, 200.0};
        case Field::kRelease: return {10.0, 1500.0};
        }
        return {0.0, 0.0};
    }

    /** the lowest and highest value that can be typed: the engine has more low frequencies than the picture */
    [[nodiscard]] constexpr FieldRange getTypedRange(const Field field) {
        return field == Field::kFreq ? FieldRange{10.0, 20000.0} : getFieldRange(field);
    }

    // numbers

    /** a real minus sign, not a hyphen */
    [[nodiscard]] inline juce::String getMinus() {
        return juce::String::charToString(static_cast<juce::juce_wchar>(0x2212));
    }

    /** the size of a number with a fixed count of decimals and always a point; halves are rounded up */
    [[nodiscard]] inline juce::String formatSize(const double value, const int decimals) {
        const auto x = std::min(std::abs(value), 1e9);
        const auto factor = decimals <= 0 ? 1.0 : decimals == 1 ? 10.0 : 100.0;
        const auto scaled = x * factor;
        auto whole = std::floor(scaled);
        // fma gives what was lost in the product, so that 1.15, which is stored as slightly less, becomes 1.1
        if (scaled - whole - .5 + std::fma(x, factor, -scaled) >= 0.0) {
            whole += 1.0;
        }
        const auto number = static_cast<std::int64_t>(whole);
        const auto divisor = static_cast<std::int64_t>(factor);
        auto text = juce::String(number / divisor);
        if (decimals > 0) {
            text << "." << juce::String(number % divisor).paddedLeft('0', decimals == 1 ? 1 : 2);
        }
        return text;
    }

    /** "400 Hz", "2.6 kHz" */
    [[nodiscard]] inline juce::String formatFreq(const double freq) {
        return freq >= 1000.0 ? formatSize(freq / 1000.0, 1) + " kHz" : formatSize(freq, 0) + " Hz";
    }

    /** "+4.0 dB", "−9.0 dB", "0.0 dB" */
    [[nodiscard]] inline juce::String formatGain(const double gain) {
        const auto sign = gain > .04 ? juce::String("+") : gain < -.04 ? getMinus() : juce::String();
        return sign + formatSize(gain, 1) + " dB";
    }

    /** the gain without needless decimals, as in labels: "−9 dB", "−7.5 dB" */
    [[nodiscard]] inline juce::String formatShortGain(const double gain) {
        return formatGain(gain).replace(".0", "");
    }

    /** the text in the box of a value, with its unit */
    [[nodiscard]] inline juce::String formatField(const Field field, const double value) {
        switch (field) {
        case Field::kGain: return formatGain(value);
        case Field::kFreq: return formatFreq(value);
        case Field::kWidth: return formatSize(value, 2) + " oct";
        case Field::kThreshold: {
            const auto size = formatSize(value, 0);
            return (size == "0" ? juce::String() : getMinus()) + size + " dB";
        }
        case Field::kAttack:
        case Field::kRelease: return formatSize(value, value < 10.0 ? 1 : 0) + " ms";
        }
        return {};
    }

    /**
     * take the separator of the thousands out of a number that was typed: "1,000", "1.250,5"
     *
     * One separator with exactly three digits after it can also be a decimal point. It is one if the number would be
     * larger than the highest value without it.
     */
    [[nodiscard]] inline juce::String joinThousands(const juce::String& number, const double highest) {
        const auto first = number.indexOfAnyOf(".,");
        if (first < 1 || first > 3 || number[0] == '0') {
            return number;
        }
        const auto joined = number.substring(0, first) + number.substring(first + 1);
        const auto second = joined.indexOfAnyOf(".,");
        if ((second < 0 ? joined.length() : second) != first + 3
            || (second >= 0 && joined[second] == number[first])
            || joined.replaceCharacter(',', '.').getDoubleValue() > highest) {
            return number;
        }
        return joined;
    }

    /**
     * read a number that was typed, with or without a unit: "2.5k", "-6", "−6", "0,7", "400 Hz", "1.5 s", "1,000 Hz"
     *
     * a threshold can be typed without its minus; a value out of range becomes the nearest one in range
     * @return nothing if the text is not a number for this field, then the old value should stay
     */
    [[nodiscard]] inline std::optional<double> parseField(const Field field, const juce::String& text) {
        auto rest = text.replaceCharacter(static_cast<juce::juce_wchar>(0xa0), ' ').trim().toLowerCase();
        const auto sign = rest[0];
        // hyphen, minus sign, en dash
        const auto negative = sign == '-' || sign == 0x2212 || sign == 0x2013;
        if (negative || sign == '+') {
            rest = rest.substring(1);
        }
        const auto range = getTypedRange(field);
        auto number = rest.initialSectionContainingOnly("0123456789.,");
        const auto unit = rest.substring(number.length()).trim();
        if (unit.isEmpty() || unit == "hz" || unit == "ms") {
            number = joinThousands(number, range.high);
        }

        auto value = 0.0, divisor = 1.0;
        auto has_digit = false, has_point = false;
        for (auto c = number.getCharPointer(); !c.isEmpty(); ++c) {
            const auto x = *c;
            if (x >= '0' && x <= '9') {
                has_digit = true;
                value = value * 10.0 + static_cast<double>(x - '0');
                divisor *= has_point ? 10.0 : 1.0;
            } else if (has_point) {
                return std::nullopt;
            } else {
                has_point = true;
            }
        }
        value /= divisor;
        if (!has_digit || !std::isfinite(value)) {
            return std::nullopt;
        }

        if (unit.isNotEmpty()) {
            switch (field) {
            case Field::kGain:
            case Field::kThreshold:
                if (unit != "db") {
                    return std::nullopt;
                }
                break;
            case Field::kFreq:
                if (unit == "k" || unit == "khz") {
                    value *= 1000.0;
                } else if (unit != "hz") {
                    return std::nullopt;
                }
                break;
            case Field::kWidth:
                if (unit != "oct" && unit != "octave" && unit != "octaves") {
                    return std::nullopt;
                }
                break;
            case Field::kAttack:
            case Field::kRelease:
                if (unit == "s") {
                    value *= 1000.0;
                } else if (unit != "ms") {
                    return std::nullopt;
                }
                break;
            }
        }

        if (negative || field == Field::kThreshold) {
            value = -value;
        }
        return std::clamp(value, range.low, range.high);
    }

    // sentences

    /** what a band does, e.g., "Boxy: 9.0 dB quieter" */
    [[nodiscard]] inline juce::String describeChange(const BandText& band) {
        const auto freq = formatFreq(band.freq);
        if (band.shape == Shape::kLowCut) {
            return "Removes everything below " + freq;
        }
        if (band.shape == Shape::kHighCut) {
            return "Removes everything above " + freq;
        }
        if (std::abs(band.gain) < .05) {
            return "No change yet";
        }
        const auto place = band.shape == Shape::kLowShelf ? "Below " + freq
            : band.shape == Shape::kHighShelf ? "Above " + freq : getZone(band.freq);
        return place + ": " + formatSize(band.gain, 1) + " dB " + (band.gain < 0.0 ? "quieter" : "louder");
    }

    /** the sentence in the panel */
    [[nodiscard]] inline juce::String getPanelText(const BandText& band) {
        if (!band.on) {
            return "Switched off";
        }
        return describeChange(band) + (band.dynamic && !isCut(band.shape) ? ", when too loud" : "");
    }

    /** the tag at the pointer over a band, and while dragging it: "Harsh: 4.0 dB louder at 2.6 kHz" */
    [[nodiscard]] inline juce::String getBandTag(const BandText& band) {
        return describeChange(band) + (band.shape == Shape::kBell ? " at " + formatFreq(band.freq) : juce::String());
    }

    /** the tag at the pointer over empty sound: "Mud, 240 Hz" */
    [[nodiscard]] inline juce::String getPlaceTag(const double freq) {
        return getZone(freq) + ", " + formatFreq(freq);
    }

    /** the tag at the pointer while listening to a spot: "Hearing mud, 240 Hz" */
    [[nodiscard]] inline juce::String getListenTag(const double freq) {
        return "Hearing " + getZone(freq).toLowerCase() + ", " + formatFreq(freq);
    }

    /**
     * the label at a band
     * @param live_gain what a dynamic band does right now, while sound is playing; nothing otherwise
     */
    [[nodiscard]] inline BandLabel getBandLabel(const BandText& band,
                                                const std::optional<double> live_gain = std::nullopt) {
        if (isCut(band.shape)) {
            return {(band.shape == Shape::kLowCut ? "Below " : "Above ") + formatFreq(band.freq), "removed"};
        }
        BandLabel label{formatShortGain(band.gain), getZone(band.freq)};
        if (band.dynamic) {
            if (std::abs(band.waiting_gain) >= .05) {
                const auto dots = juce::String::charToString(static_cast<juce::juce_wchar>(0x2026));
                label.first = formatShortGain(band.waiting_gain).upToFirstOccurrenceOf(" ", false, false)
                    + " " + dots + " " + label.first;
            }
            if (live_gain.has_value()) {
                label.second = std::abs(*live_gain - band.waiting_gain) < .5
                    ? juce::String("waiting") : "now " + formatGain(*live_gain);
            }
        }
        return label;
    }

    /** the name of a dot for screen readers: "Boxy, 400 Hz, −9.0 dB" */
    [[nodiscard]] inline juce::String getDotName(const BandText& band) {
        return getPlaceTag(band.freq) + ", "
            + (isCut(band.shape) ? getShapeName(band.shape).toLowerCase() : formatGain(band.gain));
    }

    /** the name of the panel for screen readers: "Band at 400 Hz" */
    [[nodiscard]] inline juce::String getPanelName(const BandText& band) {
        return "Band at " + formatFreq(band.freq);
    }
}
