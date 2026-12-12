> **Archived (V2 arena):** Historical V2 arena preserved under `archive/v2/` and superseded by V3 ([current README](../../README.md) · [V3 Report](../../REPORT.md)).

# Classic 1v1 Skyjo research arena

Compile from the Skyjo repository root with C++17. The simulator reuses the original V1 evaluators (`archive/v1/`). The match engine, public-history interface and legal action checks live in [arena.hpp](arena.hpp). The exact experimental rules and seed blocks are in [PROTOCOL.md](PROTOCOL.md).

## Run a policy

```sh
c++ -O3 -std=c++17 archive/v2/runner.cpp -o /tmp/skyjo-arena
/tmp/skyjo-arena v1 patient 1000 1720193000
```

The arguments are hero, opponent, number of independent seat pairs, and first seed. Two games are played per pair. `win_share = (wins + ties / 2) / attempted`. Stalls are listed separately and contribute zero. The printed margin is a fractional two-sided 95% half-width for seat-pair means.

A policy implements `arena::Action(const arena::View&)`. Use `v.actions()` for the complete legal set and `v.legal(action)` to check a proposed choice. Opening takes a hidden slot. Pile choice is draw, or take the visible rank into any live slot. A drawn stock card permits exchange into any live slot, or reject and flip a hidden card. In the drawn phase `v.drawn` is known and `v.unseen` already excludes it. To simulate two rules, call `arena::run(my_policy, other_policy, pairs, first_seed)`. For a single seeded match and optional public notifications for either player, call `arena::match`. Opening, pile and stock choices only receive a const public view. The observer callback can also receive the final state when there is no next decision.

## Reproduce the research

```sh
c++ -O2 -std=c++17 archive/v2/arena-test.cpp -o /tmp/skyjo-public-test
/tmp/skyjo-public-test
(cd archive && shasum -a 256 -c v2/results/finalists.sha256)
bash archive/v2/tournament.sh /tmp/skyjo-v2-reproduction
python3 archive/v2/analyze.py --control archive/v2/results/reference-v1-patient.csv.gz archive/v2/results/*.csv.gz
```

The script compiles both independent submissions, freezes the strategy header hashes, selects a primary challenger and runs confirmation, transfer and phase comparisons. By default it copies the six previously generated V1 control files; pass `--regenerate-controls` (`bash archive/v2/tournament.sh --regenerate-controls /tmp/skyjo-v2-reproduction`) to rebuild all six controls from source. To regenerate each control individually from source:
- Compile `archive/v2/validate.cpp` and run with `v1 patient 30000 2401000000` (`reference-v1-patient.csv.gz`), `v1-legacy patient 30000 2401000000` (`legacy-v1-patient.csv.gz`), `v1 patient 5000 2405000000 96` (`sensitivity-v1-96.csv.gz`), `v1 patient 5000 2405000000 384` (`sensitivity-v1-384.csv.gz`), and `v1 patient 7500 2407000000` (`loop-reference.csv.gz`).
- Compile and run `archive/v2/loop-control.cpp` (`c++ -O3 -std=c++17 archive/v2/loop-control.cpp -o /tmp/loop-control && /tmp/loop-control`) for `loop-voluntary.csv.gz`.

Pass stdout through `gzip -n` for deterministic compressed data. A matching standard-library shuffle is needed for byte-identical deals. The CSV parser validates seat pairing, final-score consistency, and stalled-row invariants before calculating intervals.

## Browser adviser

The page calls the submitted C++ functions directly through a small WebAssembly interface. Build with WASI SDK 34 using its `clang++` and the default WASIp1 target.

```sh
clang++ -Os -std=c++17 -mexec-model=reactor -Wl,--allow-undefined,--strip-all archive/v2/web.cpp -o visual-report/v2-policy.wasm
c++ -O3 -std=c++17 archive/v2/web-check.cpp -o /tmp/skyjo-web-check
/tmp/skyjo-web-check | node archive/v2/check-web.mjs visual-report/v2-policy.wasm
```

The harness supplies exception-error handling and unsupported operating-system calls to the WASI reactor. Policy evaluation requires no server and makes no network requests after loading the module. The manual form uses the number of consecutive non-revealing exchanges. Both finalists use history only for that number. The cross-check compares all three browser policy choices on public states sampled from 20 complete match attempts.
