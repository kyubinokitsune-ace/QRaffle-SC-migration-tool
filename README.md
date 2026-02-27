# QRaffle state migration tool (C++)

This converts **QRaffle contract state files** from the *upstream* layout (qubic/core) to your *modified* layout (kyubinokitsune-ace/core), where `QuRaffleInfo` gained:

- `uint32 numberOfDaoMembers` (stored at **END_EPOCH**)

## Why you need migration

Your change **modifies the persisted state layout**:

- `QuRaffleInfo` size: **56 → 64 bytes** (the extra `uint32` forces 8-byte alignment)
- `QuRaffles` is `Array<QuRaffleInfo, 65536>`
- Total shift after `QuRaffles`: `65536 * (64-56) = 524,288 bytes`

If you boot a computor with the new binary **without migrating**, the QRaffle state file will be parsed with the wrong offsets, which typically results in:

- contract state load failure due to size mismatch, or
- corrupted values (token raffle history, maps) and undefined behavior.

## Which file to migrate

From `contract_def.h` in Qubic Core:

- `#define QRAFFLE_CONTRACT_INDEX 19`

So the file on disk is typically:

- `contract0019.<epoch>`

(Example: `contract0019.185`.)

## Build

### Linux / macOS

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Binary:

```bash
./build/qraffle_state_migrator
```

### Windows (MSVC)

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Binary:

```powershell
.\build\Release\qraffle_state_migrator.exe
```

## Usage

```bash
qraffle_state_migrator <OLD contract0019.<epoch>> <NEW contract0019.<epoch>> [--dao-members=zero|current]
```

Examples:

```bash
# safest: initialize new field to 0 for all epochs
./build/qraffle_state_migrator contract0019.185 contract0019.185.new --dao-members=zero

# optional: initialize new field to *current* numberOfRegisters for all epochs
# (not historically correct, but sometimes acceptable if you only care about post-migration epochs)
./build/qraffle_state_migrator contract0019.185 contract0019.185.new --dao-members=current
```

The tool:

1. Copies everything before `QuRaffles` byte-for-byte.
2. Expands each `QuRaffles[i]` element from 56 bytes to 64 bytes.
3. Copies everything after `QuRaffles` byte-for-byte at the new offset.

## Operational migration map (mainnet-style)

At the epoch boundary where you deploy the new QRaffle layout:

1. **Backup** your boot disk files.
2. Obtain the current epoch contract file (old layout): `contract0019.<epoch>`.
3. Run the migrator to produce the new layout file.
4. Copy/replace on the QUBIC boot drive:
   - replace `contract0019.<epoch>` with the migrated output (same name)
5. Boot the computor using the **new** Qubic binary that contains your QRaffle changes.

Repeat only when you need to migrate **existing** state snapshots (normally once per upgrade).

## Notes / future-proofing

For future state extensions without offline migration, Qubic supports adding a secondary state struct (e.g., `QRAFFLE2`) and using an `EXPAND`-based migration inside the protocol. Your current approach modifies the base layout, so you need this offline migration.
