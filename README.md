# QRaffle state migrator

Migrates the on-disk contract state file `contract0019.<epoch>` from the
**OLD** QRaffle smart contract layout (see `QRaffle-old.h`) to the **NEW**
QRaffle smart contract layout (see `QRaffle-new.h`).

`contract0019.<epoch>` is a memory-dumped instance of `QRAFFLE::StateData`.
The struct layout changed between versions, so the file cannot be loaded by
the new node directly — it must first be rewritten by this tool.

## What changes between the two layouts

| Field (OLD)                                 | Field (NEW)                                   |
| ------------------------------------------- | --------------------------------------------- |
| `voteStatus` + `tmpVoteStatus`              | `voteParticipation` + `voteValues` bitfields  |
| `quRaffleMembers` only                      | `quRaffleMembers` + `quRaffleMemberSet`       |
| `tokenRaffleMembers` HashMap + `tmp...`     | `tokenRaffleMemberSlots` + `tokenRaffleParticipation` |
| `tokenRaffle` log (1,048,576 entries)       | `tokenRaffle` ring buffer (16,384 entries)    |
| `proposals` only                            | `proposals` + `proposalsPerProposer`          |

All other fields (`registers`, `quRaffleEntryAmount`, `shareholdersList`,
`QuRaffles`, `daoMemberCount`, IDs, scalars, etc.) are byte-identical between
the two layouts and are bulk-copied as-is.

## Migration semantics

* **Votes** — every `(user, proposalIdx, status)` recorded in the old
  `voteStatus[proposalIdx]` array is folded into per-user dual bitfields:
  `voteParticipation[user][proposalIdx] = 1`, `voteValues[user][proposalIdx]
  = status`.
* **`quRaffleMemberSet`** — rebuilt from
  `quRaffleMembers[0..numberOfQuRaffleMembers)`.
* **Token raffle members** — for each occupied `tokenRaffleMembers[raffleIdx]`
  entry we copy the first `numberOfTokenRaffleMembers[raffleIdx]` member ids
  into the flat slot `tokenRaffleMemberSlots[raffleIdx*512 + i]` and set
  `tokenRaffleParticipation[user][raffleIdx] = 1`.
  The tool refuses to migrate if any single raffle had more than 512 members
  (this would silently corrupt the next raffle's slots in the new layout).
* **Token raffle ring** — `numberOfEndedTokenRaffle` is preserved exactly so
  historical raffle indices are stable. Only the most recent
  `min(numberOfEndedTokenRaffle, 16384)` entries are carried over (older
  entries fall outside the new ring window and are unreachable by the new SC
  anyway).
* **`proposalsPerProposer`** — rebuilt from `proposals[0..numberOfProposals)`.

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

* Input must be the **OLD** QRaffle state (size 720,720,632 bytes for
  `contract0019.212`). The tool refuses to run if the size doesn't match.
* The tool refuses to overwrite an existing output file.
* The tool aborts (instead of producing a corrupt output) if any token
  raffle had more members than the new layout's per-raffle slot size.
* Always verify the migrated state on a non-production node before
  promoting it to production.
