#pragma once

// Byte-for-byte mirror of QRaffle::StateData declared in QRaffle-new.h
// (the NEW smart contract). After running the migrator, the resulting
// contract0019.<epoch> file is a memory-dumped instance of this struct.
//
// Any change to QRaffle-new.h's StateData REQUIRES a matching change here.
// Keep field declarations in the same order and with the same types.

#include "qpi_min.hpp"
#include "qraffle_state_old.hpp"

namespace qraffle
{
  // Capacities used by the NEW contract (QRaffle-new.h). Note that
  // QRAFFLE_NEW_MAX_TOKEN_RAFFLES shrunk from 1048576 to 16384 — the new
  // contract uses a fixed-size ring buffer instead of a linear log.
  static constexpr QPI::uint32 QRAFFLE_NEW_MAX_MEMBER             = 65536;
  static constexpr QPI::uint32 QRAFFLE_NEW_MAX_PROPOSAL_EPOCH     = 128;
  static constexpr QPI::uint32 QRAFFLE_NEW_MAX_EPOCH              = 65536;
  static constexpr QPI::uint32 QRAFFLE_NEW_MAX_TOKEN_RAFFLES      = 16384;   // CHANGED
  static constexpr QPI::uint32 QRAFFLE_NEW_MAX_SHAREHOLDERS       = 1024;
  static constexpr QPI::uint32 QRAFFLE_NEW_TOKEN_RAFFLE_SLOT_SIZE = 512;     // NEW
  static constexpr QPI::uint8  QRAFFLE_MAX_PROPOSALS_PER_PROPOSER = 3;       // NEW

  // The new contract reuses these record types unchanged from the old layout
  // (same field set, same alignment, same byte size). We typedef them here
  // for clarity at the call site rather than redeclaring them.
  using NewProposalInfo          = OldProposalInfo;
  using NewQuRaffleInfo          = OldQuRaffleInfo;
  using NewTokenRaffleInfo       = OldTokenRaffleInfo;
  using NewActiveTokenRaffleInfo = OldActiveTokenRaffleInfo;

  struct StateNew
  {
    QPI::HashMap<QPI::id, QPI::uint8, QRAFFLE_NEW_MAX_MEMBER> registers;
    QPI::Array<NewProposalInfo, QRAFFLE_NEW_MAX_PROPOSAL_EPOCH> proposals;

    // Replaces voteStatus + tmpVoteStatus from the old layout.
    // Per-user dual-bitfield: voteParticipation[user][i]=1 iff the user voted
    // on proposal i; voteValues[user][i]=1 for yes, 0 for no.
    QPI::HashMap<QPI::id, QPI::BitArray<QRAFFLE_NEW_MAX_PROPOSAL_EPOCH>, QRAFFLE_NEW_MAX_MEMBER> voteParticipation;
    QPI::HashMap<QPI::id, QPI::BitArray<QRAFFLE_NEW_MAX_PROPOSAL_EPOCH>, QRAFFLE_NEW_MAX_MEMBER> voteValues;
    QPI::Array<QPI::uint32, QRAFFLE_NEW_MAX_PROPOSAL_EPOCH> numberOfVotedInProposal;
    QPI::Array<QPI::id, QRAFFLE_NEW_MAX_MEMBER> quRaffleMembers;
    // O(1) duplicate guard mirroring quRaffleMembers[0..numberOfQuRaffleMembers).
    QPI::HashSet<QPI::id, QRAFFLE_NEW_MAX_MEMBER> quRaffleMemberSet;

    QPI::Array<NewActiveTokenRaffleInfo, QRAFFLE_NEW_MAX_PROPOSAL_EPOCH> activeTokenRaffle;
    // Per-user O(1) duplicate guard for token-raffle deposits.
    QPI::HashMap<QPI::id, QPI::BitArray<QRAFFLE_NEW_MAX_PROPOSAL_EPOCH>, QRAFFLE_NEW_MAX_MEMBER> tokenRaffleParticipation;
    // Flat slot storage: raffle i occupies slots
    //   [i * QRAFFLE_NEW_TOKEN_RAFFLE_SLOT_SIZE,
    //    i * QRAFFLE_NEW_TOKEN_RAFFLE_SLOT_SIZE + numberOfTokenRaffleMembers[i]).
    QPI::Array<QPI::id, QRAFFLE_NEW_MAX_MEMBER> tokenRaffleMemberSlots;
    QPI::Array<QPI::uint32, QRAFFLE_NEW_MAX_PROPOSAL_EPOCH> numberOfTokenRaffleMembers;

    QPI::Array<NewQuRaffleInfo, QRAFFLE_NEW_MAX_EPOCH> QuRaffles;
    // 16384-entry ring buffer (write index = numberOfEndedTokenRaffle masked).
    QPI::Array<NewTokenRaffleInfo, QRAFFLE_NEW_MAX_TOKEN_RAFFLES> tokenRaffle;
    QPI::HashMap<QPI::id, QPI::uint64, QRAFFLE_NEW_MAX_MEMBER> quRaffleEntryAmount;
    QPI::HashSet<QPI::id, QRAFFLE_NEW_MAX_SHAREHOLDERS> shareholdersList;

    QPI::id initialRegister1, initialRegister2, initialRegister3, initialRegister4, initialRegister5;
    QPI::id charityAddress, feeAddress, QXMRIssuer;
    QPI::uint64 epochRevenue, epochQXMRRevenue, qREAmount, totalBurnAmount, totalCharityAmount,
                totalShareholderAmount, totalRegisterAmount, totalFeeAmount, totalWinnerAmount,
                largestWinnerAmount;
    QPI::uint32 numberOfRegisters, numberOfQuRaffleMembers, numberOfEntryAmountSubmitted,
                numberOfProposals, numberOfActiveTokenRaffle, numberOfEndedTokenRaffle;
    QPI::Array<QPI::uint32, QRAFFLE_NEW_MAX_EPOCH> daoMemberCount;
    // Per-epoch proposal counter, capped at QRAFFLE_MAX_PROPOSALS_PER_PROPOSER.
    QPI::HashMap<QPI::id, QPI::uint8, QRAFFLE_NEW_MAX_MEMBER> proposalsPerProposer;
  };
}
