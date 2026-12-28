# For agents working in this fork

This is a fork of [ZL Equalizer 2](https://github.com/ZL-Audio/ZLEqualizer). The aim is a new
interface on the unchanged audio engine. Before touching the interface, read in this order:

1. [docs/new-interface/README.md](docs/new-interface/README.md): what is here, and how to look at the mock
2. [docs/new-interface/SPEC.md](docs/new-interface/SPEC.md): what the interface looks like and does
3. [docs/new-interface/PLAN.md](docs/new-interface/PLAN.md): how to build it, step by step, and where it stands

Rules:

- Work on the `new-interface` branch or a branch from it. Keep `main` equal to upstream.
- Do not open issues, comments or pull requests on ZL-Audio's repositories unless the owner of this fork asks.
- Never change a parameter ID, its range or its order (`source/zlp/zlp_definitions.hpp`). Saved sessions and presets depend on them.
- Put new interface code in new files. Edit upstream files only where the plan says so, to keep merges easy.
- Keep the licence headers. ZL's name and logos may not be used for this fork (see PLAN.md, phase 0).
- Update the status table in PLAN.md in the same commit as the work it describes.
