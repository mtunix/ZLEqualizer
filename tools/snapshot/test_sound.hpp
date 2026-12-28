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
#include <cstdint>
#include <vector>

namespace zlsnapshot {
    /**
     * the four second loop of the mock (makeLoop in docs/new-interface/mock/index.html), the same on every run
     *
     * Drums, bass and a voice-like synth, a hum at 400 Hz, a snare ringing at 830 Hz and sharp S sounds at 6.9 kHz.
     */
    class TestSound {
    public:
        static constexpr double kSampleRate = 44100.0;

        static std::vector<float> make() {
            TestSound sound;
            sound.addDrums();
            sound.addBass();
            sound.addVoice();
            sound.addSharpS();
            sound.add(0., kLength, [&sound](const double x) {
                return .011 * std::sin(kTwoPi * 400. * x) + sound.noise() * .0004;
            });
            return std::move(sound.samples_);
        }

    private:
        static constexpr double kTwoPi = 6.283185307179586;
        static constexpr double kLength = 4.;

        std::vector<float> samples_ = std::vector<float>(static_cast<size_t>(kSampleRate * kLength));
        std::int64_t seed_{7};

        /** steady noise from -1 to 1 */
        double noise() {
            seed_ = seed_ * 16807 % 2147483647;
            return static_cast<double>(seed_) / 1073741823.5 - 1.;
        }

        /** add a sound; what runs over the end goes on at the start, so the loop has no gap */
        template <typename Function>
        void add(const double start, const double length, Function&& function) {
            const auto first = static_cast<size_t>(std::round(start * kSampleRate));
            const auto num = static_cast<size_t>(std::round(length * kSampleRate));
            for (size_t i = 0; i < num; ++i) {
                samples_[(first + i) % samples_.size()] +=
                    static_cast<float>(function(static_cast<double>(i) / kSampleRate));
            }
        }

        void addDrums() {
            for (const auto start : {0., 1., 2., 2.75, 3.}) {
                add(start, .45, [phase = 0.](const double x) mutable {
                    phase += kTwoPi * (50. + 90. * std::exp(-x * 32.)) / kSampleRate;
                    return .5 * std::exp(-x * 9.) * std::sin(phase);
                });
            }
            for (const auto start : {.5, 1.5, 2.5, 3.5}) {
                add(start, .3, [this, low = 0.](const double x) mutable {
                    low += .55 * (noise() - low);
                    return low * .2 * std::exp(-x * 24.) + .16 * std::exp(-x * 20.) * std::sin(kTwoPi * 190. * x);
                });
                add(start, .6, [](const double x) {
                    return .085 * std::min(1., x * 200.) * std::exp(-x * 7.5) * std::sin(kTwoPi * 830. * x);
                });
            }
            for (int k = 0; k < 16; ++k) {
                const auto level = k % 2 == 0 ? .012 : .022;
                add(k * .25, .12, [this, level, a = 0., b = 0.](const double x) mutable {
                    const auto n = noise();
                    const auto high = n - 2. * a + b;
                    b = a;
                    a = n;
                    return high * level * std::exp(-x * 55.);
                });
            }
        }

        void addBass() {
            struct Note {
                double start, freq;
            };
            for (const auto note : {Note{0., 55.}, Note{1., 55.}, Note{2., 65.4}, Note{3., 49.}}) {
                add(note.start, .92, [note](const double x) {
                    double v = 0.;
                    for (int h = 1; h < 6; ++h) {
                        v += std::sin(kTwoPi * note.freq * h * x) / (h * h);
                    }
                    return v * .13 * std::min({1., x * 60., (.92 - x) * 30.});
                });
            }
        }

        void addVoice() {
            struct Note {
                double start, length, freq;
            };
            for (const auto note : {Note{.12, .34, 220.}, Note{.62, .3, 262.}, Note{1.2, .26, 247.},
                                    Note{1.62, .36, 294.}, Note{2.14, .3, 262.}, Note{2.62, .5, 220.},
                                    Note{3.4, .45, 196.}}) {
                std::array<double, 25> levels{};
                for (size_t i = 0; i < levels.size(); ++i) {
                    const auto h = static_cast<double>(i + 1);
                    const auto peak = [f = note.freq * h](const double centre, const double width, const double level) {
                        return level * std::exp(-std::pow((f - centre) / width, 2.));
                    };
                    levels[i] = .012 / h + peak(620., 260., .028) + peak(1250., 300., .013) + peak(2800., 500., .008);
                }
                add(note.start, note.length, [note, levels, phase = 0.](const double x) mutable {
                    phase += kTwoPi * note.freq * (1. + .012 * std::sin(34. * x)) / kSampleRate;
                    double v = 0.;
                    for (size_t i = 0; i < levels.size(); ++i) {
                        v += levels[i] * std::sin(phase * static_cast<double>(i + 1));
                    }
                    return v * std::min({1., x * 30., (note.length - x) * 18.});
                });
            }
        }

        void addSharpS() {
            struct Note {
                double start, length;
            };
            for (const auto note : {Note{1.04, .15}, Note{2., .13}, Note{3.2, .18}}) {
                add(note.start, note.length, [this, note, y1 = 0., y2 = 0.](const double x) mutable {
                    constexpr auto r = .9;
                    const auto y = noise() * .035 + 2. * r * std::cos(kTwoPi * 6900. / kSampleRate) * y1 - r * r * y2;
                    y2 = y1;
                    y1 = y;
                    return y * std::min({1., x * 40., (note.length - x) * 30.});
                });
            }
        }
    };
}
