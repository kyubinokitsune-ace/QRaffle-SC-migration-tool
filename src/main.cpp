#include <cstdint>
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
  using QPI::uint32;
  using QPI::uint64;
  using QPI::uint8;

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

  template <typename MapT, typename Func>
  void for_each_occupied(const MapT& map, Func&& fn)
  {
    for (uint64 i = 0; i < MapT::capacity(); ++i) {}
  }

  template <typename KeyT, typename ValueT, uint64 L, typename HashFunc, typename Func>
  void for_each_occupied(const QPI::HashMap<KeyT, ValueT, L, HashFunc>& map, Func&& fn)
  {
    for (uint64 i = 0; i < L; ++i)
    {
      if (map.occupiedAt(i))
      {
        fn(map.keyAt(i), map.valueAt(i));
      }
    }
  }

  void migrate_votes(const StateOld& oldState, StateNew& newState)
  {
    for_each_occupied(oldState.voteStatus, [&](const uint32& proposalIdx, const QPI::Array<VotedId, QRAFFLE_MAX_MEMBER>& voters) {
      if (proposalIdx >= QRAFFLE_MAX_PROPOSAL_EPOCH) return;

      const uint32 votedCount = oldState.numberOfVotedInProposal.get(proposalIdx);
      for (uint32 i = 0; i < votedCount; ++i)
      {
        const VotedId& voted = voters.get(i);
        if (isZeroId(voted.user)) continue;

        BitArray<QRAFFLE_MAX_PROPOSAL_EPOCH> participation{};
        BitArray<QRAFFLE_MAX_PROPOSAL_EPOCH> values{};

        newState.voteParticipation.get(voted.user, participation);
        newState.voteValues.get(voted.user, values);

        participation.set(proposalIdx, true);
        values.set(proposalIdx, voted.status);

        if (!newState.voteParticipation.replace(voted.user, participation))
          newState.voteParticipation.set(voted.user, participation);

        if (!newState.voteValues.replace(voted.user, values))
          newState.voteValues.set(voted.user, values);
      }
    });
  }

  void migrate_token_raffles(const StateOld& oldState, StateNew& newState)
  {
    for_each_occupied(oldState.tokenRaffleMembers, [&](const uint32& raffleIdx, const QPI::Array<id, QRAFFLE_MAX_MEMBER>& members) {
      if (raffleIdx >= QRAFFLE_MAX_PROPOSAL_EPOCH) return;

      const uint32 memberCount = oldState.numberOfTokenRaffleMembers.get(raffleIdx);
      if (memberCount > QRAFFLE_TOKEN_RAFFLE_SLOT_SIZE)
      {
        die(
          "Active token raffle " + std::to_string(raffleIdx) +
          " has " + std::to_string(memberCount) +
          " members, but the new layout only has " +
          std::to_string(QRAFFLE_TOKEN_RAFFLE_SLOT_SIZE) +
          " flat member slots per raffle."
        );
      }

      for (uint32 memberIndex = 0; memberIndex < memberCount; ++memberIndex)
      {
        const id& member = members.get(memberIndex);
        if (isZeroId(member)) continue;

        BitArray<QRAFFLE_MAX_PROPOSAL_EPOCH> participation{};
        newState.tokenRaffleParticipation.get(member, participation);
        participation.set(raffleIdx, true);

        if (!newState.tokenRaffleParticipation.replace(member, participation))
          newState.tokenRaffleParticipation.set(member, participation);

        const uint32 slotIndex = raffleIdx * QRAFFLE_TOKEN_RAFFLE_SLOT_SIZE + memberIndex;
        if (slotIndex >= QRAFFLE_MAX_MEMBER)
        {
          die("Computed token raffle slot index overflow for raffle " + std::to_string(raffleIdx));
        }
        newState.tokenRaffleMemberSlots.set(slotIndex, member);
      }
    });
  }

  void rebuild_proposals_per_proposer(const StateOld& oldState, StateNew& newState)
  {
    for (uint32 i = 0; i < oldState.numberOfProposals; ++i)
    {
      const ProposalInfo& proposal = oldState.proposals.get(i);
      if (isZeroId(proposal.proposer)) continue;

      uint8 count = 0;
      newState.proposalsPerProposer.get(proposal.proposer, count);

      if (count == 255)
        die("proposalsPerProposer overflow for proposer while rebuilding state");

      const uint8 next = static_cast<uint8>(count + 1);
      if (!newState.proposalsPerProposer.replace(proposal.proposer, next))
        newState.proposalsPerProposer.set(proposal.proposer, next);
    }
  }

  void copy_unchanged_fields(const StateOld& oldState, StateNew& newState)
  {
    newState.registers = oldState.registers;
    newState.proposals = oldState.proposals;
    newState.numberOfVotedInProposal = oldState.numberOfVotedInProposal;
    newState.quRaffleMembers = oldState.quRaffleMembers;

    newState.activeTokenRaffle = oldState.activeTokenRaffle;
    newState.numberOfTokenRaffleMembers = oldState.numberOfTokenRaffleMembers;

    newState.QuRaffles = oldState.QuRaffles;
    newState.tokenRaffle = oldState.tokenRaffle;
    newState.quRaffleEntryAmount = oldState.quRaffleEntryAmount;
    newState.shareholdersList = oldState.shareholdersList;

    newState.initialRegister1 = oldState.initialRegister1;
    newState.initialRegister2 = oldState.initialRegister2;
    newState.initialRegister3 = oldState.initialRegister3;
    newState.initialRegister4 = oldState.initialRegister4;
    newState.initialRegister5 = oldState.initialRegister5;
    newState.charityAddress = oldState.charityAddress;
    newState.feeAddress = oldState.feeAddress;
    newState.QXMRIssuer = oldState.QXMRIssuer;

    newState.epochRevenue = oldState.epochRevenue;
    newState.epochQXMRRevenue = oldState.epochQXMRRevenue;
    newState.qREAmount = oldState.qREAmount;
    newState.totalBurnAmount = oldState.totalBurnAmount;
    newState.totalCharityAmount = oldState.totalCharityAmount;
    newState.totalShareholderAmount = oldState.totalShareholderAmount;
    newState.totalRegisterAmount = oldState.totalRegisterAmount;
    newState.totalFeeAmount = oldState.totalFeeAmount;
    newState.totalWinnerAmount = oldState.totalWinnerAmount;
    newState.largestWinnerAmount = oldState.largestWinnerAmount;

    newState.numberOfRegisters = oldState.numberOfRegisters;
    newState.numberOfQuRaffleMembers = oldState.numberOfQuRaffleMembers;
    newState.numberOfEntryAmountSubmitted = oldState.numberOfEntryAmountSubmitted;
    newState.numberOfProposals = oldState.numberOfProposals;
    newState.numberOfActiveTokenRaffle = oldState.numberOfActiveTokenRaffle;
    newState.numberOfEndedTokenRaffle = oldState.numberOfEndedTokenRaffle;

    newState.daoMemberCount = oldState.daoMemberCount;
  }

  void print_usage(const char* argv0)
  {
    std::cerr
      << "Usage:\n"
      << "  " << argv0 << " <contract0019.<epoch> OLD> <contract0019.<epoch> NEW>\n\n"
      << "This migrates the upstream QRaffle state layout to the CURRENT feature/qraffle\n"
      << "layout that uses:\n"
      << "  - voteParticipation / voteValues\n"
      << "  - tokenRaffleParticipation / tokenRaffleMemberSlots\n"
      << "  - proposalsPerProposer\n";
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

    const fs::path inPath(argv[1]);
    const fs::path outPath(argv[2]);

    if (!fs::exists(inPath)) die("Input not found: " + inPath.string());

    const uint64 inSize = file_size_u64(inPath);
    if (inSize != sizeof(StateOld))
    {
      die(
        "Input file size mismatch.\n"
        "  got      = " + std::to_string(inSize) + " bytes\n" +
        "  expected = " + std::to_string(sizeof(StateOld)) + " bytes\n\n" +
        "This tool expects the OLD upstream QRaffle state layout."
      );
    }

    if (fs::exists(outPath))
    {
      die("Refusing to overwrite existing output file: " + outPath.string());
    }

    auto oldState = std::make_unique<StateOld>();
    auto newState = std::make_unique<StateNew>();

    read_exact(inPath, *oldState);

    // New state must start zeroed so absent maps/arrays stay empty/zero.
    *newState = StateNew{};

    copy_unchanged_fields(*oldState, *newState);
    migrate_votes(*oldState, *newState);
    migrate_token_raffles(*oldState, *newState);
    rebuild_proposals_per_proposer(*oldState, *newState);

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

    std::cout << "QRaffle state migrator\n";
    std::cout << "Input : " << inPath << " (" << inSize << " bytes)\n";
    std::cout << "Output: " << outPath << " (" << outSize << " bytes)\n";
    std::cout << "Old state size : " << sizeof(StateOld) << "\n";
    std::cout << "New state size : " << sizeof(StateNew) << "\n";
    std::cout << "Token raffle slot size per active raffle: " << QRAFFLE_TOKEN_RAFFLE_SLOT_SIZE << "\n";
    std::cout << "\n✅ Migration finished.\n";
    std::cout << "Next: replace contract0019.<epoch> with the migrated file before booting the current feature/qraffle binary.\n";

    return 0;
  }
  catch (const std::exception& e)
  {
    std::cerr << "\n❌ " << e.what() << "\n";
    return 1;
  }
}
