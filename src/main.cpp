// QRaffle state migrator: contract0019.<epoch> (OLD layout) → (NEW layout).
//
// Old layout = QRaffle-old.h::StateData (mirrored in qraffle_state_old.hpp)
// New layout = QRaffle-new.h::StateData (mirrored in qraffle_state_new.hpp)
//
// Differences handled here:
//   * voteStatus + tmpVoteStatus           → voteParticipation + voteValues (per-user bitfields)
//   * quRaffleMembers (no dup guard)       → also build quRaffleMemberSet
//   * tokenRaffleMembers HashMap + tmp     → tokenRaffleMemberSlots flat array
//                                            + tokenRaffleParticipation per-user bitfield
//   * tokenRaffle linear log (1,048,576)   → tokenRaffle ring buffer (16,384)
//                                            (only the most recent entries are preserved)
//   * proposals (no per-proposer counter)  → proposalsPerProposer rebuilt from proposals
//
// Fields with identical layout in both versions are bulk-copied via direct
// memcpy of the underlying primitive (Array, HashMap, HashSet, ids, scalars).

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#include "qraffle_state_old.hpp"
#include "qraffle_state_new.hpp"

namespace fs = std::filesystem;

namespace
{
  using namespace qraffle;
  using QPI::BitArray;
  using QPI::id;
  using QPI::isZeroId;
  using QPI::sint64;
  using QPI::uint8;
  using QPI::uint32;
  using QPI::uint64;

  [[noreturn]] void die(const std::string& msg)
  {
    throw std::runtime_error(msg);
  }

  uint64 file_size_u64(const fs::path& p)
  {
    std::error_code ec;
    const auto sz = fs::file_size(p, ec);
    if (ec) die("Failed to stat file: " + p.string() + " (" + ec.message() + ")");
    return static_cast<uint64>(sz);
  }

  template <typename T>
  void read_exact(const fs::path& path, T& out)
  {
    std::ifstream in(path, std::ios::binary);
    if (!in) die("Failed to open input: " + path.string());
    in.read(reinterpret_cast<char*>(&out), static_cast<std::streamsize>(sizeof(T)));
    if (!in || in.gcount() != static_cast<std::streamsize>(sizeof(T)))
      die("Failed to read full input file: " + path.string());
  }

  template <typename T>
  void write_exact(const fs::path& path, const T& in)
  {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) die("Failed to open output: " + path.string());
    out.write(reinterpret_cast<const char*>(&in), static_cast<std::streamsize>(sizeof(T)));
    if (!out) die("Failed to write full output file: " + path.string());
    out.flush();
    if (!out) die("Failed to flush output: " + path.string());
  }

  // Copy `src` into `dst` byte-for-byte. We require both sides to be exactly
  // the same size at compile time so we can't silently truncate. Used to
  // preserve old hash-map contents (registers, quRaffleEntryAmount) without
  // re-hashing — qubic-core only rebuilds slot positions on cleanup(), not
  // when an unmodified state file is reloaded.
  template <typename Dst, typename Src>
  void bitwise_copy_same_size(Dst& dst, const Src& src)
  {
    static_assert(sizeof(Dst) == sizeof(Src),
                  "bitwise_copy_same_size requires identical sizeof(Dst) == sizeof(Src)");
    std::memcpy(&dst, &src, sizeof(Dst));
  }

  // ---------------------------------------------------------------------------
  // Migration steps
  // ---------------------------------------------------------------------------

  // registers, proposals, numberOfVotedInProposal, quRaffleMembers,
  // activeTokenRaffle, numberOfTokenRaffleMembers, QuRaffles,
  // quRaffleEntryAmount, shareholdersList, ids, scalars, daoMemberCount.
  void copy_unchanged_fields(const StateOld& oldState, StateNew& newState)
  {
    bitwise_copy_same_size(newState.registers, oldState.registers);

    // ProposalInfo / ActiveTokenRaffleInfo / QuRaffleInfo are identical
    // structs in both layouts (NewProposalInfo is `using = OldProposalInfo`).
    bitwise_copy_same_size(newState.proposals,                  oldState.proposals);
    bitwise_copy_same_size(newState.numberOfVotedInProposal,    oldState.numberOfVotedInProposal);
    bitwise_copy_same_size(newState.quRaffleMembers,            oldState.quRaffleMembers);
    bitwise_copy_same_size(newState.activeTokenRaffle,          oldState.activeTokenRaffle);
    bitwise_copy_same_size(newState.numberOfTokenRaffleMembers, oldState.numberOfTokenRaffleMembers);
    bitwise_copy_same_size(newState.QuRaffles,                  oldState.QuRaffles);
    bitwise_copy_same_size(newState.quRaffleEntryAmount,        oldState.quRaffleEntryAmount);
    bitwise_copy_same_size(newState.shareholdersList,           oldState.shareholdersList);
    bitwise_copy_same_size(newState.daoMemberCount,             oldState.daoMemberCount);

    newState.initialRegister1 = oldState.initialRegister1;
    newState.initialRegister2 = oldState.initialRegister2;
    newState.initialRegister3 = oldState.initialRegister3;
    newState.initialRegister4 = oldState.initialRegister4;
    newState.initialRegister5 = oldState.initialRegister5;
    newState.charityAddress   = oldState.charityAddress;
    newState.feeAddress       = oldState.feeAddress;
    newState.QXMRIssuer       = oldState.QXMRIssuer;

    newState.epochRevenue            = oldState.epochRevenue;
    newState.epochQXMRRevenue        = oldState.epochQXMRRevenue;
    newState.qREAmount               = oldState.qREAmount;
    newState.totalBurnAmount         = oldState.totalBurnAmount;
    newState.totalCharityAmount      = oldState.totalCharityAmount;
    newState.totalShareholderAmount  = oldState.totalShareholderAmount;
    newState.totalRegisterAmount     = oldState.totalRegisterAmount;
    newState.totalFeeAmount          = oldState.totalFeeAmount;
    newState.totalWinnerAmount       = oldState.totalWinnerAmount;
    newState.largestWinnerAmount     = oldState.largestWinnerAmount;

    newState.numberOfRegisters           = oldState.numberOfRegisters;
    newState.numberOfQuRaffleMembers     = oldState.numberOfQuRaffleMembers;
    newState.numberOfEntryAmountSubmitted= oldState.numberOfEntryAmountSubmitted;
    newState.numberOfProposals           = oldState.numberOfProposals;
    newState.numberOfActiveTokenRaffle   = oldState.numberOfActiveTokenRaffle;
    newState.numberOfEndedTokenRaffle    = oldState.numberOfEndedTokenRaffle;
  }

  // OLD voteStatus[proposalIdx] = Array<VotedId, MAX_MEMBER> (first
  // numberOfVotedInProposal[proposalIdx] entries valid).
  // NEW voteParticipation[user][proposalIdx] = "user voted on proposal i".
  // NEW voteValues[user][proposalIdx]        = "user said yes on proposal i".
  // Migration walks every occupied (proposalIdx → voters) pair and merges
  // each (user, proposalIdx, status) tuple into the per-user bitfields.
  void migrate_votes(const StateOld& oldState, StateNew& newState)
  {
    const uint32 perProposalCap = QRAFFLE_NEW_MAX_PROPOSAL_EPOCH;
    const uint32 maxVotesPerProposal = QRAFFLE_OLD_MAX_MEMBER;
    uint64 migratedVotes = 0;

    using ProposalVotersArray = QPI::Array<OldVotedId, QRAFFLE_OLD_MAX_MEMBER>;

    for (uint64 slot = 0; slot < decltype(oldState.voteStatus)::capacity(); ++slot)
    {
      if (!oldState.voteStatus.occupiedAt(slot)) continue;

      const uint32 proposalIdx = oldState.voteStatus.keyAt(slot);
      if (proposalIdx >= perProposalCap) continue;

      const ProposalVotersArray& voters = oldState.voteStatus.valueAt(slot);
      uint32 votedCount = oldState.numberOfVotedInProposal.get(proposalIdx);
      if (votedCount > maxVotesPerProposal) votedCount = maxVotesPerProposal;

      for (uint32 i = 0; i < votedCount; ++i)
      {
        const OldVotedId& voted = voters.get(i);
        if (isZeroId(voted.user)) continue;

        // Read current bitfields (may be zero-initialised on first touch).
        BitArray<QRAFFLE_NEW_MAX_PROPOSAL_EPOCH> participation{};
        BitArray<QRAFFLE_NEW_MAX_PROPOSAL_EPOCH> values{};
        newState.voteParticipation.get(voted.user, participation);
        newState.voteValues.get(voted.user, values);

        participation.set(proposalIdx, 1);
        values.set(proposalIdx, voted.status);

        if (!newState.voteParticipation.replace(voted.user, participation))
        {
          if (newState.voteParticipation.set(voted.user, participation) < 0)
            die("voteParticipation hash map full while migrating votes");
        }
        if (!newState.voteValues.replace(voted.user, values))
        {
          if (newState.voteValues.set(voted.user, values) < 0)
            die("voteValues hash map full while migrating votes");
        }
        ++migratedVotes;
      }
    }

    std::cout << "  migrated " << migratedVotes << " (user, proposal) votes\n";
  }

  // Build quRaffleMemberSet from quRaffleMembers[0..numberOfQuRaffleMembers).
  // The set is what the new SC's depositInQuRaffle uses for O(1) duplicate checks.
  void rebuild_quraffle_member_set(const StateOld& oldState, StateNew& newState)
  {
    uint32 count = oldState.numberOfQuRaffleMembers;
    if (count > QRAFFLE_OLD_MAX_MEMBER) count = QRAFFLE_OLD_MAX_MEMBER;

    uint64 added = 0;
    for (uint32 i = 0; i < count; ++i)
    {
      const id& member = oldState.quRaffleMembers.get(i);
      if (isZeroId(member)) continue;

      if (newState.quRaffleMemberSet.add(member) < 0)
        die("quRaffleMemberSet full while rebuilding membership");
      ++added;
    }
    std::cout << "  added " << added << " entries to quRaffleMemberSet\n";
  }

  // OLD token raffle members: HashMap<uint32 raffleIdx -> Array<id, MAX_MEMBER>>,
  // with numberOfTokenRaffleMembers[raffleIdx] valid entries per array.
  //
  // NEW token raffle members: flat Array<id, MAX_MEMBER> tokenRaffleMemberSlots.
  // For raffle i: slots [i*SLOT_SIZE, i*SLOT_SIZE + count) hold the members.
  // Plus tokenRaffleParticipation[user] bitfield records which raffles a user
  // already entered (used for O(1) duplicate guard in depositInTokenRaffle).
  //
  // If the per-raffle member count exceeds the new SLOT_SIZE (512), abort —
  // this would corrupt subsequent raffles' slots and is far better detected
  // here than after deploying.
  void migrate_token_raffle_members(const StateOld& oldState, StateNew& newState)
  {
    using OldRaffleMembersArray = QPI::Array<id, QRAFFLE_OLD_MAX_MEMBER>;

    const uint32 maxRaffles = QRAFFLE_NEW_MAX_PROPOSAL_EPOCH;
    const uint32 slotSize = QRAFFLE_NEW_TOKEN_RAFFLE_SLOT_SIZE;

    uint64 totalMembersMigrated = 0;
    uint64 raffleSlotsTouched = 0;

    for (uint64 slot = 0; slot < decltype(oldState.tokenRaffleMembers)::capacity(); ++slot)
    {
      if (!oldState.tokenRaffleMembers.occupiedAt(slot)) continue;

      const uint32 raffleIdx = oldState.tokenRaffleMembers.keyAt(slot);
      if (raffleIdx >= maxRaffles) continue;

      const OldRaffleMembersArray& members = oldState.tokenRaffleMembers.valueAt(slot);
      uint32 count = oldState.numberOfTokenRaffleMembers.get(raffleIdx);
      if (count == 0) continue;

      if (count > slotSize)
      {
        die(
          "Token raffle " + std::to_string(raffleIdx) +
          " has " + std::to_string(count) +
          " members, exceeding the new layout's slot size of " +
          std::to_string(slotSize) +
          ". Migration would silently corrupt the next raffle. Aborting."
        );
      }

      for (uint32 i = 0; i < count; ++i)
      {
        const id& user = members.get(i);
        if (isZeroId(user))
        {
          // Preserve the slot position even if zero — the new SC only
          // ever reads up to numberOfTokenRaffleMembers[raffleIdx], and a
          // zero id was never a valid past entry, but we still want to
          // keep the count consistent.
          newState.tokenRaffleMemberSlots.set(raffleIdx * slotSize + i, user);
          continue;
        }

        newState.tokenRaffleMemberSlots.set(raffleIdx * slotSize + i, user);

        BitArray<QRAFFLE_NEW_MAX_PROPOSAL_EPOCH> participation{};
        newState.tokenRaffleParticipation.get(user, participation);
        participation.set(raffleIdx, 1);
        if (!newState.tokenRaffleParticipation.replace(user, participation))
        {
          if (newState.tokenRaffleParticipation.set(user, participation) < 0)
            die("tokenRaffleParticipation hash map full while migrating token raffles");
        }
        ++totalMembersMigrated;
      }
      ++raffleSlotsTouched;
    }

    std::cout
      << "  migrated " << totalMembersMigrated << " token-raffle deposits across "
      << raffleSlotsTouched << " raffles\n";
  }

  // Old tokenRaffle is a 1,048,576-entry linear log indexed by
  // numberOfEndedTokenRaffle. New tokenRaffle is a 16,384-entry ring buffer,
  // also indexed by numberOfEndedTokenRaffle (with masking).
  //
  // We preserve numberOfEndedTokenRaffle exactly so historical IDs/lookups
  // stay stable, but only carry over the most recent QRAFFLE_NEW_MAX_TOKEN_RAFFLES
  // entries — older slots fall outside the new ring window and are no
  // longer addressable by the new SC anyway.
  void migrate_token_raffle_ring(const StateOld& oldState, StateNew& newState)
  {
    const uint32 oldCap = QRAFFLE_OLD_MAX_TOKEN_RAFFLES;
    const uint32 newCap = QRAFFLE_NEW_MAX_TOKEN_RAFFLES;
    const uint32 ended = oldState.numberOfEndedTokenRaffle;

    const uint32 oldStart = (ended > oldCap) ? (ended - oldCap) : 0;
    const uint32 keepCount = (ended >= newCap) ? newCap : ended;
    const uint32 newStart = ended - keepCount;

    if (newStart < oldStart)
    {
      // Should be impossible if the new ring is no larger than the old ring.
      die(
        "Token raffle ring window is past the old log's start: "
        "ended=" + std::to_string(ended) +
        ", oldCap=" + std::to_string(oldCap) +
        ", newCap=" + std::to_string(newCap)
      );
    }

    for (uint32 i = 0; i < keepCount; ++i)
    {
      const uint32 historicalIdx = newStart + i;
      // Old log uses Array<...>::get which already masks by capacity, so we
      // just feed the historical raffle index directly.
      const OldTokenRaffleInfo& src = oldState.tokenRaffle.get(historicalIdx);
      newState.tokenRaffle.set(historicalIdx, src);
    }

    std::cout
      << "  copied " << keepCount << " of " << ended
      << " ended token raffles (window [" << newStart << ", " << ended << "))\n";
  }

  // proposalsPerProposer is consumed by the new SC's submitProposal to enforce
  // QRAFFLE_MAX_PROPOSALS_PER_PROPOSER (3) per epoch. The old contract stored
  // the live proposals[] array but kept no per-proposer counter, so we rebuild
  // it from proposals[0..numberOfProposals).
  void rebuild_proposals_per_proposer(const StateOld& oldState, StateNew& newState)
  {
    const uint32 nProposals = oldState.numberOfProposals;
    if (nProposals > QRAFFLE_OLD_MAX_PROPOSAL_EPOCH)
      die("numberOfProposals exceeds QRAFFLE_MAX_PROPOSAL_EPOCH; refusing to migrate");

    uint64 rebuilt = 0;
    for (uint32 i = 0; i < nProposals; ++i)
    {
      const OldProposalInfo& proposal = oldState.proposals.get(i);
      if (isZeroId(proposal.proposer)) continue;

      uint8 count = 0;
      newState.proposalsPerProposer.get(proposal.proposer, count);

      if (count == 255)
        die("proposalsPerProposer count overflow while rebuilding state");

      const uint8 next = static_cast<uint8>(count + 1);
      if (!newState.proposalsPerProposer.replace(proposal.proposer, next))
      {
        if (newState.proposalsPerProposer.set(proposal.proposer, next) < 0)
          die("proposalsPerProposer hash map full while rebuilding state");
      }
      ++rebuilt;
    }
    std::cout << "  rebuilt proposalsPerProposer from " << rebuilt << " proposals\n";
  }

  void print_usage(const char* argv0)
  {
    std::cerr
      << "Usage:\n"
      << "  " << argv0 << " <contract0019.<epoch> OLD> <contract0019.<epoch> NEW>\n\n"
      << "Migrates the OLD QRaffle contract state file (matching QRaffle-old.h)\n"
      << "into the NEW QRaffle contract state file (matching QRaffle-new.h).\n\n"
      << "Migration includes:\n"
      << "  * voteStatus / tmpVoteStatus -> voteParticipation + voteValues\n"
      << "  * quRaffleMembers           -> + quRaffleMemberSet\n"
      << "  * tokenRaffleMembers + tmp  -> tokenRaffleMemberSlots + tokenRaffleParticipation\n"
      << "  * tokenRaffle log (1048576) -> ring buffer (16384), most recent kept\n"
      << "  * proposals                 -> + proposalsPerProposer\n";
  }
}

int main(int argc, char** argv)
{
  try
  {
    if (argc != 3)
    {
      print_usage(argv[0]);
      return 2;
    }

    // Sanity-check the size of StateOld at compile-time as much as possible
    // and at runtime against the known on-disk size of contract0019.212.
    static_assert(sizeof(uint64) == 8, "uint64 must be 8 bytes");

    const fs::path inPath(argv[1]);
    const fs::path outPath(argv[2]);

    if (!fs::exists(inPath)) die("Input not found: " + inPath.string());

    const uint64 inSize = file_size_u64(inPath);
    // Layout safety is enforced at compile time by static_assert in
    // qraffle_state_old.hpp; here we just confirm the file size matches.
    if (inSize != sizeof(StateOld))
    {
      die(
        "Input file size mismatch.\n"
        "  got      = " + std::to_string(inSize) + " bytes\n" +
        "  expected = " + std::to_string(sizeof(StateOld)) + " bytes\n\n" +
        "This tool expects the OLD QRaffle state layout (QRaffle-old.h).\n"
      );
    }

    if (fs::exists(outPath))
    {
      die("Refusing to overwrite existing output file: " + outPath.string());
    }

    // Both states live on the heap. StateOld is ~720 MB and StateNew is
    // ~28 MB — far too large for the stack. make_unique<T>() value-
    // initializes T, which zeros every primitive and runs default
    // constructors of QPI containers, giving us a clean blank StateNew.
    auto oldState = std::make_unique<StateOld>();
    auto newState = std::make_unique<StateNew>();

    std::cout << "Reading " << inPath << " (" << inSize << " bytes) ...\n";
    read_exact(inPath, *oldState);

    std::cout << "Migrating ...\n";

    copy_unchanged_fields(*oldState, *newState);
    migrate_votes(*oldState, *newState);
    rebuild_quraffle_member_set(*oldState, *newState);
    migrate_token_raffle_members(*oldState, *newState);
    migrate_token_raffle_ring(*oldState, *newState);
    rebuild_proposals_per_proposer(*oldState, *newState);

    std::cout << "Writing " << outPath << " (" << sizeof(StateNew) << " bytes) ...\n";
    write_exact(outPath, *newState);

    const uint64 outSize = file_size_u64(outPath);
    if (outSize != sizeof(StateNew))
    {
      die(
        "Output file size mismatch.\n"
        "  got      = " + std::to_string(outSize) + " bytes\n" +
        "  expected = " + std::to_string(sizeof(StateNew)) + " bytes"
      );
    }

    std::cout << "\nQRaffle state migrator finished.\n";
    std::cout << "Input  : " << inPath << " (" << inSize << " bytes)\n";
    std::cout << "Output : " << outPath << " (" << outSize << " bytes)\n";
    std::cout << "OLD state size : " << sizeof(StateOld) << "\n";
    std::cout << "NEW state size : " << sizeof(StateNew) << "\n";
    std::cout << "\nNext: replace contract0019.<epoch> with the migrated file before booting the new node.\n";

    return 0;
  }
  catch (const std::exception& e)
  {
    std::cerr << "\nERROR: " << e.what() << "\n";
    return 1;
  }
}
