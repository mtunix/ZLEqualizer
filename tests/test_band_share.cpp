// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "../source/panel/sound_view/band_share.hpp"

#include <limits>
#include <memory>
#include <tuple>
#include <vector>

namespace {
    using namespace zlpanel::sound;

    using Curve = std::array<float, kColumns>;

    /** the before line of the mock's demo loop, as levels times 10000, printed by the mock's own code */
    constexpr std::array<int, kColumns> kMockBefore{
        3752, 3785, 3826, 3873, 3926, 3983, 4045, 4111, 4181, 4252, 4327, 4404, 4485, 4568, 4655,
        4746, 4840, 4937, 5038, 5141, 5249, 5359, 5473, 5590, 5711, 5835, 5963, 6094, 6226, 6357,
        6487, 6611, 6730, 6841, 6941, 7030, 7108, 7178, 7241, 7298, 7352, 7405, 7457, 7510, 7566,
        7622, 7678, 7731, 7781, 7826, 7863, 7892, 7910, 7917, 7914, 7903, 7886, 7865, 7840, 7814,
        7787, 7756, 7720, 7676, 7623, 7558, 7479, 7385, 7278, 7162, 7039, 6913, 6787, 6662, 6541,
        6425, 6315, 6209, 6108, 6010, 5918, 5832, 5755, 5689, 5634, 5593, 5564, 5550, 5550, 5563,
        5587, 5624, 5670, 5726, 5787, 5854, 5923, 5993, 6062, 6128, 6189, 6244, 6291, 6330, 6358,
        6376, 6383, 6379, 6363, 6336, 6298, 6252, 6199, 6141, 6078, 6011, 5943, 5877, 5814, 5757,
        5707, 5664, 5624, 5588, 5555, 5522, 5489, 5455, 5419, 5380, 5344, 5315, 5297, 5289, 5289,
        5296, 5309, 5328, 5348, 5362, 5367, 5362, 5352, 5340, 5328, 5318, 5315, 5324, 5347, 5379,
        5413, 5445, 5470, 5483, 5479, 5457, 5420, 5374, 5322, 5269, 5216, 5163, 5111, 5054, 4990,
        4921, 4846, 4766, 4685, 4613, 4556, 4517, 4497, 4495, 4506, 4525, 4550, 4568, 4573, 4563,
        4536, 4487, 4423, 4343, 4245, 4140, 4033, 3929, 3835, 3753, 3682, 3624, 3580, 3542, 3507,
        3466, 3414, 3350, 3277, 3204, 3141, 3104, 3112, 3178, 3312, 3509, 3764, 4049, 4331, 4587,
        4788, 4927, 4990, 4980, 4903, 4784, 4655, 4525, 4395, 4263, 4136, 4018, 3914, 3826, 3759,
        3727, 3738, 3787, 3860, 3943, 4019, 4074, 4100, 4092, 4059, 4014, 3975, 3955, 3959, 3984,
        4017, 4041, 4048, 4039, 4016, 3989, 3967, 3957, 3961, 3980, 3997, 3997, 3968, 3908, 3821,
        3716, 3617, 3550, 3536, 3586, 3688, 3822, 3997, 4213, 4436, 4622, 4762, 4862, 4951, 5040,
        5085, 5056, 4974, 4887, 4790, 4676, 4535, 4370, 4211, 4091, 4014, 3973, 3973, 3997, 4044,
        4105, 4185, 4271, 4341, 4382, 4406, 4432, 4448, 4458, 4443, 4409, 4385, 4371, 4349, 4328,
        4325, 4343, 4391, 4456, 4524, 4585, 4636, 4656, 4639, 4587, 4517, 4435, 4353, 4296, 4275,
        4286, 4314, 4342, 4357, 4362, 4343, 4284, 4190, 4088, 3998, 3931, 3890, 3867, 3866, 3876,
        3890, 3894, 3893, 3888, 3881, 3871, 3868, 3882, 3915, 3962, 4012, 4063, 4111, 4156, 4192,
        4225, 4265, 4311, 4366, 4424, 4482, 4548, 4623, 4692, 4752, 4810, 4865, 4918, 4971, 5020,
        5064, 5113, 5161, 5197, 5219, 5233, 5240, 5248, 5260, 5262, 5247, 5221, 5191, 5163, 5138,
        5101, 5042, 4976, 4919, 4876, 4838, 4797, 4753, 4720, 4706, 4694, 4673, 4650, 4629, 4612,
        4593, 4566, 4535, 4515, 4505, 4492, 4483, 4478, 4481, 4489, 4500, 4506, 4516, 4534, 4547,
        4560, 4571, 4585, 4594, 4606, 4611, 4619, 4632, 4643, 4656, 4665, 4681, 4695, 4712, 4724,
        4739, 4752, 4763, 4780, 4797, 4820, 4849, 4879, 4908, 4941, 4976, 5008, 5037, 5061, 5077,
        5096, 5110, 5118, 5122, 5121, 5117, 5111, 5103, 5086, 5068, 5047, 5025, 5002, 4977, 4950,
        4923, 4899, 4874, 4850, 4828, 4805, 4786, 4769, 4753, 4734, 4720, 4705, 4690, 4678, 4663,
        4649, 4637, 4628, 4620, 4614, 4610, 4606, 4605, 4606, 4605, 4606, 4604, 4604, 4605, 4605,
        4603, 4602, 4603, 4603, 4605, 4605, 4606, 4609, 4616, 4620, 4625, 4631, 4636, 4643, 4650,
        4654, 4659, 4665, 4673, 4679, 4688, 4697, 4706, 4718, 4729, 4739, 4749, 4761, 4772, 4782,
        4793, 4802, 4812, 4823, 4835, 4847, 4859, 4873, 4887, 4901
    };

    enum class Kind { kBell, kHighShelf, kLowCut };

    struct MockBand {
        Kind kind;
        double freq, gain, width;
        bool on{true};
    };

    /** the bands the mock starts with */
    const std::vector<MockBand> kStart{
        {Kind::kLowCut, 38.0, -1.0, 1.0},
        {Kind::kBell, 400.0, -9.0, .35},
        {Kind::kBell, 2600.0, 4.0, 1.6},
        {Kind::kBell, 6800.0, -8.0, .7}
    };

    /** the same with three more that overlap them */
    const std::vector<MockBand> kSeven{
        kStart[0], kStart[1], kStart[2], kStart[3],
        {Kind::kBell, 520.0, -6.0, 1.5},
        {Kind::kBell, 1500.0, 5.0, 2.0},
        {Kind::kHighShelf, 9000.0, -5.0, 1.0}
    };

    /** the filters of the mock: what a band does at a frequency in dB */
    double getMockResponse(const MockBand& band, const double freq) {
        const auto w = freq / band.freq;
        const auto quad = [w](const double a, const double b, const double c) {
            return std::hypot(c - a * w * w, b * w);
        };
        const auto a = std::pow(10.0, band.gain / 40.0);
        const auto p = std::pow(2.0, band.width);
        const auto q = band.kind == Kind::kBell ? std::sqrt(p) / (p - 1.0) : .7071;
        const auto r = std::sqrt(a) / q;
        const auto magnitude = band.kind == Kind::kLowCut ? w * w / quad(1.0, 1.0 / q, 1.0)
            : band.kind == Kind::kHighShelf ? a * quad(a, r, 1.0) / quad(1.0, r, a)
            : quad(1.0, a / q, 1.0) / quad(1.0, 1.0 / (a * q), 1.0);
        return std::max(-60.0, 20.0 * std::log10(std::max(magnitude, 1e-5)));
    }

    /** what the worker thread will do, for a list of the mock's bands */
    struct Picture {
        SoundScale scale;
        Curve before{}, change{};
        std::vector<Curve> responses;
        std::vector<BandDot> dots;
        BandShare share;

        explicit Picture(const std::vector<MockBand>& bands, const SoundScale& size = {}) :
            scale(size), responses(bands.size()) {
            Curve level{};
            for (size_t i = 0; i < kColumns; ++i) {
                level[i] = static_cast<float>(kMockBefore[i]) * 1e-4f;
                before[i] = scale.levelToY(level[i]);
            }
            std::vector<const float*> pointers;
            for (size_t band = 0; band < bands.size(); ++band) {
                for (size_t i = 0; i < kColumns; ++i) {
                    responses[band][i] = static_cast<float>(getMockResponse(bands[band], SoundScale::columnToFreq(i)));
                    change[i] += bands[band].on ? responses[band][i] : 0.f;
                }
                pointers.push_back(bands[band].on ? responses[band].data() : nullptr);
            }
            share.update(change, pointers);
            for (const auto& band : bands) {
                auto gain = 0.0;
                for (const auto& other : bands) {
                    gain += other.on || &other == &band ? getMockResponse(other, band.freq) : 0.0;
                }
                dots.push_back({scale.freqToX(band.freq),
                                scale.clampHandleY(scale.levelToY(SoundScale::valueAtFreq(level, band.freq))
                                    - scale.gainToHeight(static_cast<float>(gain))), true});
            }
        }

        [[nodiscard]] int at(const float x, const float y) const {
            return findBandAt(x, y, scale, dots, before, change, share);
        }
    };

    class BandShareTest final : public juce::UnitTest {
    public:
        BandShareTest() : juce::UnitTest("Band share", "sound_view") {
        }

        void runTest() override {
            testShares();
            testColours();
            testPoints();
        }

    private:
        void testShares() {
            const auto start = std::make_unique<Picture>(kStart);
            const auto seven = std::make_unique<Picture>(kSeven);

            beginTest("Shares add up to 1, or there are none");
            for (const auto* picture : {start.get(), seven.get()}) {
                for (size_t i = 0; i < kColumns; ++i) {
                    expectSharesFit(picture->share, i);
                }
            }

            // printed by the mock's own code
            beginTest("Shares and the whole change as in the mock, where bands overlap");
            struct Column {
                size_t index;
                float change;
                std::array<float, 7> shares;
            };
            for (const auto& column : {
                     Column{30, -2.4371f, {.99959f, .00001f, 0.f, 0.f, .00040f, 0.f, 0.f}},
                     Column{205, -9.4286f, {0.f, .67488f, 0.f, 0.f, .32511f, 0.f, 0.f}},
                     Column{230, -6.6045f, {0.f, .10747f, 0.f, 0.f, .89253f, 0.f, 0.f}},
                     Column{300, 4.2346f, {0.f, 0.f, .07521f, 0.f, 0.f, .92479f, 0.f}},
                     Column{380, 4.4489f, {0.f, 0.f, .71836f, 0.f, 0.f, .28164f, 0.f}},
                     Column{460, -5.1576f, {0.f, 0.f, 0.f, .65268f, .00004f, 0.f, .34729f}},
                     Column{515, -4.8978f, {0.f, 0.f, 0.f, .00735f, 0.f, 0.f, .99265f}}
                 }) {
                expectWithinAbsoluteError(seven->change[column.index], column.change, .001f);
                for (size_t band = 0; band < 7; ++band) {
                    expectWithinAbsoluteError(seven->share.getShares(column.index)[band], column.shares[band], .0001f);
                }
            }

            beginTest("Only bands that push the same way count");
            const auto up = makeCurve(6.f), down = makeCurve(-2.f), more = makeCurve(3.f);
            const auto share = std::make_unique<BandShare>();
            const std::array<const float*, 4> three{up.data(), down.data(), nullptr, more.data()};
            share->update(makeCurve(7.f), three);
            expectWithinAbsoluteError(share->getShares(5)[0], .8f, 1e-6f);
            expectEquals(share->getShares(5)[1], 0.f);
            expectWithinAbsoluteError(share->getShares(5)[3], .2f, 1e-6f);
            expectEquals(share->getStrongest(5), 0);
            share->update(makeCurve(-1.f), three);
            expectEquals(share->getShares(5)[1], 1.f);
            expectEquals(share->getStrongest(5), 1);

            beginTest("No change and no bands give no shares, also after there were some");
            share->update(makeCurve(0.f), three);
            expectSharesFit(*share, 5);
            expectEquals(share->getStrongest(5), kNoBand);
            share->update(makeCurve(3.f), three);
            share->update(makeCurve(3.f), {});
            expectEquals(share->getStrongest(5), kNoBand);
            expectEquals(share->getShares(5)[0], 0.f);
            share->update(makeCurve(3.f), three);
            share->clear();
            expectEquals(share->getStrongest(5), kNoBand);
            expectEquals(std::make_unique<BandShare>()->getStrongest(5), kNoBand);

            beginTest("All 24 bands, and values without end");
            std::vector<Curve> curves;
            for (size_t band = 0; band < kMaxBands; ++band) {
                curves.push_back(makeCurve(band == 23 ? 2.f : 1.f));
            }
            std::vector<const float*> pointers;
            for (const auto& curve : curves) {
                pointers.push_back(curve.data());
            }
            share->update(makeCurve(25.f), pointers);
            expectSharesFit(*share, 100);
            expectEquals(share->getStrongest(100), 23);
            expectWithinAbsoluteError(share->getShares(100)[23], 4.f / 27.f, 1e-6f);
            curves[3] = makeCurve(-std::numeric_limits<float>::infinity());
            curves[4] = makeCurve(std::numeric_limits<float>::quiet_NaN());
            curves[5] = makeCurve(-60.f);
            share->update(makeCurve(-std::numeric_limits<float>::infinity()), pointers);
            expectSharesFit(*share, 100);
            expectWithinAbsoluteError(share->getShares(100)[3], .5f, 1e-6f);
            expectEquals(share->getStrongest(100), 3);
        }

        void testColours() {
            beginTest("Colours repeat after eight bands");
            expect(look::getBandColour(0) == juce::Colour(0xfff2c14e));
            expect(look::getBandColour(7) == juce::Colour(0xffb5d95a));
            expect(look::getBandColour(8) == look::getBandColour(0));
            expect(look::getBandColour(23) == look::getBandColour(7));

            beginTest("The colour of a column is mixed by share");
            const auto a = makeCurve(3.f), b = makeCurve(3.f);
            const std::array<const float*, 2> bands{a.data(), b.data()};
            const auto share = std::make_unique<BandShare>();
            share->update(makeCurve(6.f), std::span(bands).first(1));
            expect(share->getColour(0, 1.f) == look::getBandColour(0));
            share->update(makeCurve(6.f), bands);
            const auto mixed = share->getColour(0, look::kAddedAlpha);
            // halves of f2c14e and ff8a5c
            expectWithinAbsoluteError(static_cast<int>(mixed.getRed()), 0xf9, 1);
            expectWithinAbsoluteError(static_cast<int>(mixed.getGreen()), 0xa6, 1);
            expectWithinAbsoluteError(static_cast<int>(mixed.getBlue()), 0x55, 1);
            expectWithinAbsoluteError(mixed.getFloatAlpha(), .6f, .005f);
            share->clear();
            expect(share->getColour(0, 1.f).isTransparent());

            beginTest("The band under the pointer is stronger by its share");
            share->update(makeCurve(6.f), bands);
            expectWithinAbsoluteError(share->getColour(0, .6f, 1).getFloatAlpha(), .6f * 1.225f, .005f);
            expectWithinAbsoluteError(share->getColour(0, .6f, 5).getFloatAlpha(), .6f, .005f);
            expectWithinAbsoluteError(BandShare::getHighlightAlpha(.2f, 1.f), .29f, 1e-6f);
            expectWithinAbsoluteError(BandShare::getHighlightAlpha(.68f, 1.f), .986f, 1e-6f);
            expectEquals(BandShare::getHighlightAlpha(.9f, 1.f), 1.f);
        }

        void testPoints() {
            const auto start = std::make_unique<Picture>(kStart);

            // the answers and the places of the dots were printed by the mock's own code
            beginTest("Dots are where the mock has them");
            for (const auto& [band, x, y] : {
                     std::tuple{size_t{0}, 59.952f, 394.327f}, {size_t{1}, 522.064f, 510.153f},
                     {size_t{2}, 889.535f, 363.216f}, {size_t{3}, 1078.279f, 479.960f}
                 }) {
                expectWithinAbsoluteError(start->dots[band].x, x, .01f);
                expectWithinAbsoluteError(start->dots[band].y, y, .1f);
            }

            beginTest("The band under a point of the mock's start state");
            expectEquals(start->at(60.f, 412.f), 0); // the dot, below its colour
            expectEquals(start->at(20.f, 500.f), 0);
            expectEquals(start->at(540.f, 470.f), 1);
            expectEquals(start->at(924.f, 386.f), 2);
            expectEquals(start->at(1050.f, 440.f), 3);
            expectEquals(start->at(600.f, 300.f), kNoBand);
            expectEquals(start->at(400.f, 404.f), kNoBand); // in the colour, but it is not 8 px tall
            expectEquals(start->at(924.f, 405.f), 2); // 2 px below the colour
            expectEquals(start->at(924.f, 409.f), kNoBand); // 6 px below it

            beginTest("The same points in a larger window");
            const auto large = std::make_unique<Picture>(kStart, SoundScale(1920.f, 1200.f));
            expectEquals(large->at(1.5f * 60.f, 1.5f * 412.f), 0);
            expectEquals(large->at(1.5f * 540.f, 1.5f * 470.f), 1);
            expectEquals(large->at(1.5f * 924.f, 1.5f * 405.f), 2);
            expectEquals(large->at(1.5f * 924.f, 1.5f * 409.f), kNoBand);

            beginTest("A click finds the band whose colour is seen");
            const auto seven = std::make_unique<Picture>(kSeven);
            for (size_t i = 0; i < kColumns; ++i) {
                const auto height = seven->scale.gainToHeight(seven->change[i]);
                if (std::abs(height) < look::kAreaMinHeight) {
                    continue;
                }
                const auto x = seven->scale.columnToX(i), y = seven->before[i] - height * .5f;
                const auto band = findBandAt(x, y, seven->scale, {}, seven->before, seven->change, seven->share);
                expectEquals(band, seven->share.getStrongest(i));
                const auto& shares = seven->share.getShares(i);
                expectEquals(shares[static_cast<size_t>(band)], *std::max_element(shares.begin(), shares.end()));
            }

            beginTest("Dots: the nearest wins, 22 px is out of reach, missing ones are skipped");
            const std::array<BandDot, 3> dots{{{100.f, 100.f, true}, {120.f, 100.f, true}, {111.f, 100.f, false}}};
            expectEquals(findDotAt(109.f, 100.f, {}, dots), 0);
            expectEquals(findDotAt(111.f, 100.f, {}, dots), 1);
            expectEquals(findDotAt(110.f, 100.f, {}, dots), 1);
            expectEquals(findDotAt(100.f, 122.f, {}, dots), kNoBand);
            expectEquals(findDotAt(100.f, 121.9f, {}, dots), 0);
            expectEquals(findDotAt(100.f, 140.f, {2560.f, 1600.f}, dots), 0);

            beginTest("Dots that cover each other: the one that is seen, which is painted last");
            const std::array<BandDot, 3> stack{{{100.f, 100.f, true}, {100.f, 100.f, true}, {106.f, 100.f, true}}};
            expectEquals(findDotAt(98.f, 100.f, {}, stack), 2);
            expectEquals(findDotAt(93.f, 100.f, {}, stack), 1);
            expectEquals(findDotAt(85.f, 100.f, {}, stack), 1);
            expectEquals(findDotAt(115.f, 100.f, {}, stack), 2);

            beginTest("A band that is off has a dot, but no colour");
            auto bands = kStart;
            bands[1].on = false;
            const auto off = std::make_unique<Picture>(bands);
            expectEquals(off->at(off->dots[1].x, off->dots[1].y), 1);
            expectEquals(off->at(540.f, 470.f), kNoBand);
        }

        static Curve makeCurve(const float value) {
            Curve curve{};
            curve.fill(value);
            return curve;
        }

        void expectSharesFit(const BandShare& share, const size_t column) {
            auto sum = 0.f;
            for (const auto x : share.getShares(column)) {
                expect(x >= 0.f && x <= 1.f);
                sum += x;
            }
            expectWithinAbsoluteError(sum, share.getStrongest(column) == kNoBand ? 0.f : 1.f, 1e-5f);
        }
    };

    BandShareTest band_share_test;
}
