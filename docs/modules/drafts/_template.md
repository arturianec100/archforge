# Module Draft: <name>

Exploratory pre-contract draft (precedes `docs/modules/<name>.md`).

- **Identity & placement**
  - **Proposed name**: `<name>` (alternatives: `<alt_1>`, `<alt_2>`)
  - **Roadmap phase(s)**: `P<N>`
  - **Scope**: <1–2 sentences on core responsibility>
  - **Non-goals / boundaries**:
    - NOT `<adjacent_module_a>` (<what stays there>)
    - NOT `<adjacent_module_b>` (<what stays there>)
  - **Likely dependencies**: `<dep_1>`, `<dep_2>` (or `none`)
  - **Likely consumers**: `<consumer_1>`, `<consumer_2>`

## 1. Typical features (baseline in popular game engines)
- **<Feature group A>**
  - <Standard capability expected out-of-the-box in Unreal/Unity/Godot/Bevy>
    - **Game 1 relevance**: `required` | `nice-to-have` | `defer`
    - **Web / headless note**: <how it behaves on wasm32 or under a null backend>
- **<Feature group B>**
  - <Standard capability>
    - **Game 1 relevance**: `required` | `nice-to-have` | `defer`
    - **Web / headless note**: <constraint or fake strategy>

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **<Exotic feature 1>**
  - **What it is**: <capability usually bought as an asset-store plugin or bespoke studio tool>
  - **Where seen**: <plugin/middleware precedent, if any>
  - **Value vs cost for archforge**: <why it might help Game 1, Editor, or Web constraints—or why to skip>
  - **Status**: `defer (keep seam)` | `prototype spike` | `out of scope`
- **<Exotic feature 2>**
  - **What it is**: <...>
  - **Value vs cost for archforge**: <...>
  - **Status**: `defer (keep seam)` | `prototype spike` | `out of scope`

## 3. Unseen features (absent from popular engines, meaningful here)
- **<Unseen feature 1>**
  - **Concept**: <novel capability not shipped in mainstream engines>
  - **Why meaningful in this module**: <how it exploits archforge's C++20 contracts, web-first constraints, headless fakes, or LLM-authored mods/packs>
  - **Prerequisite / seam needed**: <what other module or contract rule enables it>
  - **Feasibility**: `cheap experiment` | `needs spike` | `long-term`
- **<Unseen feature 2>**
  - **Concept**: <...>
  - **Why meaningful in this module**: <...>
  - **Prerequisite / seam needed**: <...>
  - **Feasibility**: `cheap experiment` | `needs spike` | `long-term`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **<Costly choice 1: e.g., Ownership / Handle vs Value / Async vs Sync / Coordinate or Data Format>**
  - **Question**: <what must be decided up front>
  - **Candidate options**:
    - Option A: <description>
    - Option B: <description>
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: <downstream modules, headers, call sites, and tests that must be rewritten>
    - **Affected artifacts / data**: <cooked binary formats, JSON/CBOR schemas, `user://` saves, shaders>
    - **Behavioral breakage**: <threading, lifetime, ordering, or determinism invariants callers rely on>
  - **Containment seam (if any)**: <abstraction/alias/boundary rule that limits blast radius without blocking future needs>
  - **Tentative pick**: <Option A/B + short rationale>

- **<Costly choice 2>**
  - **Question**: <...>
  - **Candidate options**:
    - Option A: <...>
    - Option B: <...>
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: <...>
    - **Affected artifacts / data**: <...>
    - **Behavioral breakage**: <...>
  - **Containment seam (if any)**: <...>
  - **Tentative pick**: <...>
