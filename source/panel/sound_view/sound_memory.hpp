// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "usual_level.hpp"

namespace zlpanel::sound {
    /**
     * what the picture has learned about the sound; the processor keeps it while the editor is closed
     *
     * it is not part of the saved state; only the message thread uses it, while no worker thread runs
     */
    struct SoundMemory {
        UsualLevel::Memory usual{};
        /** the dB at the top of the range; the levels are relative to it */
        float top_db{0.f};
        /** seconds of sound since the range was first chosen */
        double heard{0.0};
        /** the levels are worth nothing at another sample rate; 0 while nothing was learned */
        double sample_rate{0.0};
    };
}
