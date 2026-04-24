# QRaffle state migrator (current feature/qraffle)

This tool migrates the persisted QRaffle state file from the upstream `qubic/core`
layout to the current `double-k-3033/core` `feature/qraffle` layout.

Contract file:
- `contract0019.<epoch>`

## What this migrates

Old upstream state stores proposal votes as:
- `voteStatus`
- `tmpVoteStatus`

Current `feature/qraffle` stores proposal votes as:
- `voteParticipation`
- `voteValues`

Current `feature/qraffle` also adds:
- `proposalsPerProposer`

Token-raffle member storage remains in the old-style containers in the current
branch snapshot, so those fields are copied as-is.

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

## Run

```bash
./build/qraffle_state_migrator contract0019.<epoch> contract0019.<epoch>.migrated
```

## Safety notes

- Input must be the **old upstream QRaffle** state layout.
- Output is the **current feature/qraffle** state layout.
- The tool refuses to overwrite an existing output file.
- Always test the migrated state on a non-production node first.
