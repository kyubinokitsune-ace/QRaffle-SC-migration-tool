#pragma once

// Byte-for-byte mirror of QRaffle::StateData declared in QRaffle-old.h
// (the OLD smart contract). The corresponding contract state file
// (contract0019.<epoch>) is a memory-dumped instance of this struct.
//
// Any change to QRaffle-old.h's StateData REQUIRES a matching change here.
// Keep field declarations in the same order and with the same types.

#include "qpi_min.hpp"

namespace qraffle
{
  using namespace QPI;

  // Capacities used by the OLD contract. These must match the constants
  // in QRaffle-old.h. They are duplicated here (instead of being shared
  // with the new layout) so a future capacity bump on either side cannot
  // silently corrupt the other layout.
  static constexpr uint32 QRAFFLE_OLD_MAX_MEMBER          = 65536;
  static constexpr uint32 QRAFFLE_OLD_MAX_PROPOSAL_EPOCH  = 128;
  static constexpr uint32 QRAFFLE_OLD_MAX_EPOCH           = 65536;
  static constexpr uint32 QRAFFLE_OLD_MAX_TOKEN_RAFFLES   = 1048576;  // OLD: huge linear log
  static constexpr uint32 QRAFFLE_OLD_MAX_SHAREHOLDERS    = 1024;

  struct OldProposalInfo
  {
    Asset token;
    id proposer;
    uint64 entryAmount;
    uint32 nYes;
    uint32 nNo;
  };

  struct OldVotedId
  {
    id user;
    bit status; // 1 = yes, 0 = no
  };

  struct OldQuRaffleInfo
  {
    id epochWinner;
    uint64 receivedAmount;
    uint64 entryAmount;
    uint32 numberOfMembers;
    uint32 winnerIndex;
  };

  struct OldTokenRaffleInfo
  {
    id epochWinner;
    Asset token;
    uint64 entryAmount;
    uint32 numberOfMembers;
    uint32 winnerIndex;
    uint32 epoch;
  };

  struct OldActiveTokenRaffleInfo
  {
    Asset token;
    uint64 entryAmount;
  };

  // Trivially-copyable POD structs — sizes must be stable on x86_64 + MSVC/clang/gcc.
  static_assert(sizeof(OldVotedId)              == 40, "Unexpected OldVotedId size");
  static_assert(sizeof(OldProposalInfo)         == 88, "Unexpected OldProposalInfo size");
  static_assert(sizeof(OldQuRaffleInfo)         == 56, "Unexpected OldQuRaffleInfo size");
  static_assert(sizeof(OldTokenRaffleInfo)      == 96, "Unexpected OldTokenRaffleInfo size");
  static_assert(sizeof(OldActiveTokenRaffleInfo)== 48, "Unexpected OldActiveTokenRaffleInfo size");

  struct StateOld
  {
    HashMap<id, uint8, QRAFFLE_OLD_MAX_MEMBER> registers;
    Array<OldProposalInfo, QRAFFLE_OLD_MAX_PROPOSAL_EPOCH> proposals;

    HashMap<uint32, Array<OldVotedId, QRAFFLE_OLD_MAX_MEMBER>, QRAFFLE_OLD_MAX_PROPOSAL_EPOCH> voteStatus;
    Array<OldVotedId, QRAFFLE_OLD_MAX_MEMBER> tmpVoteStatus;
    Array<uint32, QRAFFLE_OLD_MAX_PROPOSAL_EPOCH> numberOfVotedInProposal;
    Array<id, QRAFFLE_OLD_MAX_MEMBER> quRaffleMembers;

    Array<OldActiveTokenRaffleInfo, QRAFFLE_OLD_MAX_PROPOSAL_EPOCH> activeTokenRaffle;
    HashMap<uint32, Array<id, QRAFFLE_OLD_MAX_MEMBER>, QRAFFLE_OLD_MAX_PROPOSAL_EPOCH> tokenRaffleMembers;
    Array<uint32, QRAFFLE_OLD_MAX_PROPOSAL_EPOCH> numberOfTokenRaffleMembers;
    Array<id, QRAFFLE_OLD_MAX_MEMBER> tmpTokenRaffleMembers;

    Array<OldQuRaffleInfo, QRAFFLE_OLD_MAX_EPOCH> QuRaffles;
    Array<OldTokenRaffleInfo, QRAFFLE_OLD_MAX_TOKEN_RAFFLES> tokenRaffle;
    HashMap<id, uint64, QRAFFLE_OLD_MAX_MEMBER> quRaffleEntryAmount;
    HashSet<id, QRAFFLE_OLD_MAX_SHAREHOLDERS> shareholdersList;

    id initialRegister1, initialRegister2, initialRegister3, initialRegister4, initialRegister5;
    id charityAddress, feeAddress, QXMRIssuer;
    uint64 epochRevenue, epochQXMRRevenue, qREAmount, totalBurnAmount, totalCharityAmount,
           totalShareholderAmount, totalRegisterAmount, totalFeeAmount, totalWinnerAmount,
           largestWinnerAmount;
    uint32 numberOfRegisters, numberOfQuRaffleMembers, numberOfEntryAmountSubmitted,
           numberOfProposals, numberOfActiveTokenRaffle, numberOfEndedTokenRaffle;
    Array<uint32, QRAFFLE_OLD_MAX_EPOCH> daoMemberCount;
  };

  // The on-disk size of the contract state file produced by the OLD SC.
  // Confirmed against contract0019.212 (720,720,632 bytes).
  static constexpr uint64 EXPECTED_OLD_STATE_SIZE = 720720632ULL;

  // Compile-time guard against silent layout regressions (padding changes,
  // stray field additions, capacity bumps, etc.). If this fires, do NOT
  // weaken the assert — fix the layout instead and re-derive the expected
  // size against a known-good contract0019.<epoch> file.
  static_assert(sizeof(StateOld) == EXPECTED_OLD_STATE_SIZE,
                "sizeof(StateOld) does not match the canonical contract0019.212 size; "
                "check qraffle_state_old.hpp against QRaffle-old.h and qubic-core/qpi.h");
}
