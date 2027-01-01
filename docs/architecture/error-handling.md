# GYO error handling

> **Legacy** (current-state record; `v8-arch-docs-legacy`, 2026-11-12). Design authority is [`docs/architecture/target/`](target/README.md). This document takes only two kinds of updates: the current state of code that still exists, and Design Invariants that tests still guard. Existing code is bound by this document's Design Invariants; new code (from `engine/ecs/kernel` on) by target. Target design: [`target/error-handling.md`](target/error-handling.md); it replaces this document when the migration batch completes (the batch is set by `v8-arch-migration-plan`).

GYO separates failures by who can do something about them:

```text
Assert = Programmer Error
Result = Runtime Error
```

| | Programmer Error | Runtime Error |
|---|---|---|
| Meaning | The program is wrong: a broken precondition or internal invariant, API misuse, an unreachable branch | The program is right, but external data or the environment failed it |
| Mechanism | `GYO_ASSERT`, `GYO_UNREACHABLE` (`engine/core/base/include/engine/base/Assert.hpp`) | `GYO::Engine::Base::Result<T, E>` (`engine/core/base/include/engine/base/Result.hpp`) with the module's error type |
| Caller | Does not handle it; the fix is in the code | Must handle it (`[[nodiscard]]`) |
| When it happens | The assertion handler runs, by default printing the condition and aborting, in every build configuration | The function returns the error, carrying the module's own code |
| Shown to people | The handler prints the condition and its location | The error's code, message and detail |
| Tested with | `GYO_CHECK_ASSERTS(expr)` | Assertions on `error().code` |

### Programmer Error detected from runtime data (added 2026-11-11, `v8-arch-kernel-result-errors`; target for the kernel line's code, not yet implemented)

> **Marker** (`v8-arch-gyo2-error-levels`, draft): the kernel no longer logs; the outermost `Run` returns the `Err` once and its handler logs it once. Error levels E0 to E3, the handling rules and the type suffixes (`…Error` = E1, `…Failure` = E2) are in [`target/error-handling.md`](target/error-handling.md), section "Error levels". This file's text is not rewritten until the migration batch replaces it.

A third case the two columns do not cover: the program is wrong, but the violation is visible only when an id arrives at runtime (an untyped `Commands` insert into a zone=C or Exclusive column, a `Despawn` of an entity carrying zone=C columns issued by a zone=B System, an `ExclusiveWorld` write outside zone=B Shared data; `plans/kernel/spec.zh-Hant.md` Z5, F-10, S-13).

| | Programmer Error detected from runtime data |
|---|---|
| Mechanism | The Kernel API returns `Result<void, KernelError>` carrying the full context (System name, Plan position, command kind, EntityId, ComponentId, violated rule id). Every System returns `Result<void, KernelError>` and wraps the error with its own context (the Go `%w` chain); it neither logs nor swallows. The Executor is the outermost layer and handles once: logs the whole chain once (the log switch is in the Executor's handler; `Base::Result` stays a pure value), marks the World `Interrupted`, ends the run |
| In every build | The same in release: nothing is silent, and no build configuration behaves differently. One event has one nature: an error is either a `GYO_ASSERT` or an `Err`; producing an `Err` never calls the assertion handler. Stopping on the spot is the startup parameter `breakOnKernelError` (a returning break hook where the `KernelError` is constructed), not an assertion. After Go: error values handled once at the outermost layer, `panic` as `GYO_ASSERT`, no debug/release split (user decision 2026-11-12, `v8-arch-kernel-break-hook`) |
| Final disposition | Still a Programmer Error: the fix is in the code. `Result<void, KernelError>` is the System's **return contract, not an error channel**: every System returns it on every run, Ok is the normal path, Err carries the diagnostic chain and does not mean the caller can recover |
| Tested with | Target guards, not yet implemented: release-target tests observe the `Err` and the `Interrupted` state (kernel spec J-32b, J-45); debug tests use `GYO_CHECK_ASSERTS` |

Full text: `docs/architecture/target/error-handling.md`. The user's principle: no silent handling. The kernel's access verification (spec A.6) is not an assertion: its findings are returned as `Err` by the System's trampoline the same way, it has a runtime switch, and `GYO_ASSERT` stays as above for cheap preconditions (`v8-arch-kernel-verification-not-assert`, 2026-11-12).

These are not errors and use neither mechanism:

- **Plain absence** with a single obvious reason (a lookup that finds nothing): `std::optional`.
- **Several problems or warnings** to report at once (document validation, editor diagnostics): diagnostics data.
- **Normal outcomes of game rules** (a rejected action, a miss): the domain's own types.

Exceptions are not a third mechanism. See rule 6.

Status: introduced by the [Assert/Result plan](plans/result-unification/README.md). The engine, the UI editor and the common tests follow it. Products follow it for new code; existing product code migrates when it is otherwise changed.

## Rules

1. **Classify each failure in this order.**
   1. Does it mean the program is wrong? Use `GYO_ASSERT`.
   2. Can a correct program fail here because of external data or the environment? Return a `Result` at the *first* point that validates that data; later re-checks of already validated data go back to step 1.
   3. Is it only "not there", with one obvious reason? Use `std::optional`. A call that was asked to do something and refused (an id still alive, a full table) is a failure, not absence: return a `Result` with a code, never an empty optional, a null id or another special value. After Go: `v, err` for failure, `v, ok` for absence (2026-11-18, `v8-arch-gyo2-failure-is-not-absence`).
   4. Are there several problems or warnings to report? Return diagnostics.
   5. Is it a normal outcome of game rules? Use a domain type.
2. **Data-validation APIs (wide contracts) return Result.** Some engine APIs are themselves the first validation point for data that comes from content or callers' input, for example `RenderQueue::Submit` (which `UiRenderer::Submit` relies on for sprite rectangles) and the model animation API. Bad input there is a Runtime Error and they return a `Result` with an `InvalidArgument`-style code. The list taken at the start of the plan is in the git history (`git show e3885ac8f:docs/architecture/plans/result-unification/baseline/wide_contract_sites.tsv`); its state checks (not initialized, null pointers) later became assertions under rule 3.
3. **API misuse is a Programmer Error.** Calling a function in the wrong state (before initialization, without an active canvas), registering a null or duplicate loader, or passing reserved request fields are assertions, not results. The one documented exception is the SDL GPU device: `WrongThread`, `InvalidHandle` and frame-state errors stay `Result`, because they are the GPU backend's external contract and `WrongThread` is detected on another thread.
4. **Within a module, keep the code and the detail.** Usually the callee's error is returned as it is; a caller may add context to the message (for example "Invalid animation source: …") or to the detail, but does not drop either.
5. **Translate at module boundaries without losing the code.** The outer module chooses its own code. Its message keeps the inner message verbatim (it may add its own context around it); the outer detail records the cause with `Base::CauseDetail(inner, outerDetail)`, formatted as `[<outer detail>; ]<InnerCode>[: <inner detail>]`.
6. **Do not use exceptions to report failures from engine or tool APIs.** A module may throw internally (for example through a JSON library) only if it catches at its public boundary and returns a `Result`. Boundary catches name `std::exception`; never `catch (...)`, which would also swallow a test's `AssertionFailure`. A thread entry point that can meet a Runtime Error catches it itself.
7. **Present Runtime Errors through one formatter**, `Base::Describe`, instead of per-module formatting helpers.

### Exception at the platform boundary (2026-10-22, IP-3 ip3e)

Two rules here, no `GYO_ASSERT` in destructors (below) and never `catch (...)` (rule 6), exist so that a Programmer Error cannot disappear in a test: an assertion in a destructor terminates when a test's handler throws, and `catch (...)` swallows the `AssertionFailure` that handler throws. Where the Engine calls a C library directly, following them literally makes errors invisible or the behaviour undefined instead:

- An RAII object that holds C global state cannot know, and so no test can check, that someone else changed that state unless its destructor asserts.
- An exception that is not caught at an entry point or a C callback unwinds through the C stack, which is undefined behaviour.

So in that layer only:

1. A destructor may check the C global state it holds with `GYO_ASSERT`. The destructor stays `noexcept`: a failure aborts, and tests check it with a death test (a child process), not with a throwing handler.
2. Entry points and C callbacks may use `catch (...)`. What they catch must be logged and turned into an explicit result (exit code 1, or kept and rethrown once outside the C stack); it is never swallowed.

The scope is the layer of an Engine platform backend that calls a C library directly (today `engine/platform/sdl`: the SDL log bridge, the entry point's `RunEntry`, the live-frame watch, the `EventWatch` destructor). Everything else follows the rules as written. Decision: input-and-present D36.

## Assert

`GYO_ASSERT(condition)` is defined in `engine/core/base/include/engine/base/Assert.hpp` (target `GYO::Base`).

- It is evaluated in every build configuration, unlike `<cassert>`'s `assert`, which GYO code outside products does not use. The condition is evaluated exactly once and must have no side effects.
- On failure it calls the installed `AssertionHandler`. `SetAssertionHandler` installs one for the whole program and returns the previous one; `nullptr` selects the default, which prints `GYO_ASSERT failed: <condition>` with the file, line and function to stderr. If a handler returns, the process aborts; a failure inside a handler aborts immediately. Install a handler before starting threads. Product handlers may log; they must not throw.
- A function that contains `GYO_ASSERT` is not `noexcept`, and destructors and thread entry points contain none (the Lakos rule). Tests replace the handler with one that throws, and a throw out of a `noexcept` function terminates instead of reaching the test. Math functions that assert, such as `Clamp` and the functions that forward caller-provided bounds to it, are therefore not `noexcept`.
- In a `constexpr` function a failing `GYO_ASSERT` during constant evaluation is a compile error.
- Conditions may contain commas (`GYO_ASSERT(std::is_same_v<A, B>)`). GYO macros, this one included, assume a standard-conforming preprocessor on every compiler: `build/cmake/GyoBuild.cmake` passes `/Zc:preprocessor` to MSVC for all GYO code (engine, products, tools and tests; not `third_party`), the separately configured host shader tool sets it on its own target, and `Assert.hpp` stops with `#error` if MSVC's traditional preprocessor is active. Macros may therefore forward `__VA_ARGS__` and use `__VA_OPT__`.
- `GYO_UNREACHABLE()` marks a branch a correct program never reaches, such as the end of a switch that handles every enumerator; reaching it is reported like a failed assertion.
- There is no debug-only level yet. `GYO_DEBUG_ASSERT`, for checks too expensive to run in release, will be added together with the first such check.

Tests include `tests/common/support/AssertTestSupport.hpp` (target `gyo_test_support`). `GYO_CHECK_ASSERTS(expr)` installs a throwing handler for the duration of the expression and checks that it failed an assertion; outside it the default handler stays installed, so an unexpected Programmer Error aborts the test executable. `AssertionFailure` deliberately does not derive from `std::exception`. The header also disables the Windows abort dialog. That the default handler really aborts is checked by `gyo_assert_abort_probe` under `cmake -P` (`tests/common/base`).

### Mapping to C++26 contracts

| GYO | C++26 |
|---|---|
| `GYO_ASSERT(cond)` | `contract_assert(cond)` with the enforce semantic |
| `SetAssertionHandler` | the replaceable contract-violation handler |
| `AssertionFailure::expression`, `location` | `contract_violation::comment()`, `location()` |

C++26 has no run-time function to swap the handler and chooses semantics per build rather than per check, so a migration is mechanical for the checks but not for the test helpers.

## Result

`GYO::Engine::Base::Result<T, E>` holds either a value or an error; `E` must satisfy `CodedError` (below), so a string or another uncoded type does not compile. Its interface is a subset of C++23 `std::expected`, with `Base::Err` in the role of `std::unexpected`:

```cpp
Base::Result<Path, IOError> Parse(std::string_view raw) {
    auto normalized = Normalize(raw);
    if (!normalized) return Base::Err(std::move(normalized).error());  // propagate
    return Path::FromNormalized(std::move(*normalized));               // success
}
Base::Result<void, IOError> Close() { /* ... */ return {}; }           // void success
```

- **Success**: return the value; it converts implicitly when `T` does. A braced value names its type (`return T{...};`); a non-void `Result` has no default constructor, so `return {};` cannot silently succeed with a default `T`.
- **Failure**: `return Base::Err(error);`. `Err<G>` converts to `Result<T, E>` whenever `E` is constructible from `G`. A bare `E` does not convert, so a forgotten `Err` is a compile error. A braced error names its type (`Base::Err(UiError{...})`).
- **Queries**: `has_value()` or `explicit operator bool` (success, also for `Result<bool, E>`), `value()`, `operator*`, `operator->`, `error()`. Reading the side that is not held is a Programmer Error and asserts. Unlike `std::expected`, nothing throws.
- `T` and `E` must differ and must not be references. The class is `[[nodiscard]]`.
- No monadic operations (`and_then`, `transform`) and no `value_or` until code needs them.
- Types that cannot be moved are returned as `Result<std::unique_ptr<T>, E>`.

## Error types

> **Marker** (`v8-arch-gyo2-error-levels`, draft): new error type names carry their level (`…Error` = E1, `…Failure` = E2); renaming the existing types is a follow-up. See [`target/error-handling.md`](target/error-handling.md), "Error levels".

Every error type `E` used with `Result` satisfies the `Base::CodedError` concept (`engine/core/base/include/engine/base/Error.hpp`), checked by a `static_assert` next to its declaration:

- `code` is an enum owned by the module. Zero is not a valid code: each enum starts at 1, and `Error::Make` asserts against zero. The numeric values are not a data contract. A `ToString(code)` in the enum's namespace names each code.
- `message` is for people (logs, diagnostics) and is never parsed by code; tests compare `code`.
- `detail` is optional context, such as a path or, at a module boundary, the inner error's code name and detail.
- There is no default constructor, so an error value always describes a failure. A state that may or may not hold an error uses `std::optional<E>` (for example `AssetManager::GetError`).

`GYO::Engine::Base::Error<Code>` is the common error type: public `code`, `message` and `detail`, constructed with `Error<Code>::Make(code, message, detail)`. A module may define its own type when it needs more context; `Ui::UiError` adds the document `source` and `jsonPointer`. Each module declares its error type exactly once next to its code enum, optionally with a `<Module>Result<T>` alias (`IOResult`, `UiResult`, `ModelResult`; the UI editor uses its own `Result<T, E>` alias). `Base::Describe(error)` formats any `CodedError` as `<CodeName>: <message>`, followed by ` (<detail>)` when there is a detail. GYO has no global error enum, no error chains and no type-erased error categories. *(2026-11-13, `v8-arch-a6-revision`: **narrowed for the kernel, not withdrawn**: `Base::Error` and every module error type carry no chain, as before; the kernel's `KernelError` is the one type that carries a context chain and a sibling list. Text: `target/error-handling.md`, section "Relation to 'no error chains' in the current contract".)* Production code that needs to branch on a failure branches on the module's code (for example the VFS read overlay, which tries the next mount on `NotFound`).
