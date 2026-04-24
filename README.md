# QRaffle state migrator (updated for current `feature/qraffle`)

This tool migrates the **old upstream QRaffle state file** (`contract0019.<epoch>`) to the
**current `double-k-3033/core` `feature/qraffle` state layout**.

## Current layout changes handled

Compared with upstream `qubic/core` `QRaffle.h`, the current feature branch changes persisted state:

- `voteStatus + tmpVoteStatus` -> `voteParticipation + voteValues`
- `tokenRaffleMembers + tmpTokenRaffleMembers` -> `tokenRaffleParticipation + tokenRaffleMemberSlots`
- adds `proposalsPerProposer`

## Important migration behavior

### Votes
The tool reconstructs:

- `voteParticipation[user][proposalIndex] = 1`
- `voteValues[user][proposalIndex] = old yes/no bit`

by scanning the old persisted `voteStatus` map.

### Token raffle members
The tool reconstructs:

- `tokenRaffleParticipation[user][raffleIndex] = 1`
- `tokenRaffleMemberSlots[raffleIndex * QRAFFLE_TOKEN_RAFFLE_SLOT_SIZE + memberIndex] = user`

by scanning the old persisted `tokenRaffleMembers` map.

### Proposal counts
The tool rebuilds `proposalsPerProposer` from the active `proposals` array.

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

## Run

```bash
./build/qraffle_state_migrator contract0019.<epoch> contract0019.<epoch>.migrated
```

## Safety note

The new layout reserves only `QRAFFLE_TOKEN_RAFFLE_SLOT_SIZE = 512` flat member slots per active token raffle.
If an old active token raffle has more than 512 members, the tool aborts rather than silently truncating data.
