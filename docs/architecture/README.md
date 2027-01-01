# Engine architecture: entry

This page is the fixed entry for the Engine's architecture documents. It records where each kind of rule lives today
and is updated whenever that changes (for example when a target document moves back to `docs/architecture/`). It holds
no rules of its own: each section only points to the document that is the authority. Other documents may link to the
section names below, so they do not change.

The docs librarian owns this file, its place and its format. Which authority document and section each entry links to is
the architect's decision; the batch that moves back or creates an authority document updates the link in the same change.
Updated 2026-11-13; 2026-11-22 (Design Invariants: the authority and rollback Module pages); 2026-12-20 (broken references);
2026-12-23 (the units of `engine/modules/` and `plugins/` are read from the registers).

## Design Invariants

Where the Engine's Design Invariants are written and which set binds a piece of code: [`target/README.md`](target/README.md),
the sections [分界](target/README.md#分界), [命名](target/README.md#命名) and
[目標 DI 與現況 DI 衝突時](target/README.md#目標-di-與現況-di-衝突時架構師決定2026-11-11), and its opening line: read
[`target/kernel.zh-Hant.md`](target/kernel.zh-Hant.md) before changing any component (the kernel's invariants are written
only there).

- The GYO2 Modules with Design Invariants of their own are listed in [`target/v2/README.md`](target/v2/README.md)
  (給作者看的). Among them, the authority Module [`target/v2/authority.zh-Hant.md`](target/v2/authority.zh-Hant.md)
  (DI-A 1–12) and the rollback Module [`target/v2/rollback.zh-Hant.md`](target/v2/rollback.zh-Hant.md) (R-1–R-8) hold
  the rules the kernel gave up in `v8-arch-gyo2-authority-rollback` (Z6, Z8, the tick's single writer, the rollback
  declarations); read them before changing those Modules (draft, approved before that batch merges).

## Batch declaration checks

What every batch's pre-declaration must check when it moves architecture to a new shape:
[`target/README.md` — 每批事前宣告的檢查項](target/README.md#每批事前宣告的檢查項使用者-2026-11-11-的原則自--audit-後適用).

## Layers and dependencies

How the layers between the Engine and products or tools are composed, and the dependency rules between them:
[`target/runtime-composition.zh-Hant.md`](target/runtime-composition.zh-Hant.md) §4.
The same §4 also says where an adapter for an external component lives, and distinguishes Engine-owned plugins
(planned, not yet defined) from extensions under `plugins/`.

### Directory layers of `engine/` (user, 2026-11-21)

`engine/` is split by layer, one level deep (`engine/<layer>/<unit>/`). core, ecs and orchestration are not Modules: every
product has them, nothing selects them, `engine/CMakeLists.txt` adds them directly and they link each other in their own
`CMakeLists.txt` (user, 2026-11-21). Only a Module has a row in `config/modules.csv`; its directory is the row's `dir`
column (`modules/<name>`), not guessed from its name:

| Directory | Layer | Units |
|---|---|---|
| `engine/core/` | capabilities internalized into the Engine, long-lived and rarely changed; know nothing of ECS | base, math, os, io, time, threads |
| `engine/ecs/` | the ECS (Kernel) and its storage | kernel, entity_store |
| `engine/orchestration/` | the orchestration layer (one unit) | orchestration |
| `engine/modules/` | Modules: maintained by us, our interface (an external library behind it included), may grow | the rows of `config/modules.csv` |
| `plugins/` (top level, outside the Engine) | Plugins: third-party, officially maintained (SDL family, ImGui) | the rows of `config/plugins.csv` |

Dependencies point down only: a Module may depend on core, ecs and orchestration; core depends on no Module. Include paths
keep the form `engine/<unit>/<header>` whatever the layer.

The registers that say what the repository is made of (`modules.csv`, `plugins.csv`, `games.csv`, `tools.csv`) are in
the top-level `config/`, outside the Engine, the plugins and the products (user, 2026-11-21): they describe the
composition the build reads, not a capability of the Engine, and the Engine does not know products (like Go's `go.work`
or a Cargo workspace manifest at the root). `games.csv` was named `projects.csv` until `v8-arch-gyo2-build-games-dir`
(2026-11-23), which renamed the build's "app" to "game".
What is taken from Cargo and `go.work` is one explicit list at the root that the build reads, and nothing found by
scanning directories. Unlike their path lists (identity from each member's own manifest), `games.csv` and `tools.csv`
list names: the directory is derived from the name (`games/<name>/`, `tools/<name>/`) and the identity is that name, so a
copied game needs a new directory and one register row, no source change.

## Naming

What a name in the Engine or a reusable layer may refer to: [rebuild-naming](target/v2/rebuild-naming.zh-Hant.md)
(rule N5, "a name is the tag of a concept", is one of its rules). The page it came from is retired:
`python3 tools/cold_lookup.py docs/architecture/target/naming.zh-Hant.md` prints it.

## Current state and process

- Where the GYO2 line stands now: [`target/v2/HANDOFF.md`](target/v2/HANDOFF.md) (section `現況`).
- How a card goes from opening to merge (brief, declaration, reviews, merge, whole mutation run at a release):
  [`target/v2/card-flow.zh-Hant.md`](target/v2/card-flow.zh-Hant.md).

## Other entries

- What the repository is made of and how it is built: [`docs/architecture.md`](../architecture.md).
- How to use the engine: the [developer handbook](../handbook/README.ja.md) (Japanese).
- Target architecture documents and their status: [`target/README.md`](target/README.md).
- Limits accepted on purpose and the conditions for lifting them: [`target/limits.zh-Hant.md`](target/limits.zh-Hant.md).
- The kernel rework plan (reference, finished; not a rule): moved to the cold store;
  read it with `python3 tools/cold_lookup.py old-architecture-plans-kernel`.
- Rules that several components must follow because of one contract: [cross-component rules](../cross-component-rules.md).
