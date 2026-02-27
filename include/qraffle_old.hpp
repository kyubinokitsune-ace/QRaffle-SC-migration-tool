#pragma once
#include "qpi_min.hpp"
#include <cstddef>
#include <type_traits>

// QRaffle contract state layout (OLD / before your change).
// Mirrors the member-variable order in qubic/core/src/contracts/QRaffle.h.
//
// Only data members matter for persisted state. Nested type definitions do not
// contribute to object size, but we include the ones needed for member types.

namespace qraffle_old {
  using namespace qpi_min;

  constexpr uint32 QRAFFLE_MAX_EPOCH          = 65536;
  constexpr uint32 QRAFFLE_MAX_PROPOSAL_EPOCH = 128;
  constexpr uint32 QRAFFLE_MAX_MEMBER         = 65536;

  // --- State member types (as in the contract) ---

  struct ProposalInfo {
      Asset token;
      id    proposer;
      uint64 entryAmount;
      uint32 nYes;
      uint32 nNo;
  };

  struct VotedId {
      id  user;
      bit status;
  };

  struct ActiveTokenRaffleInfo {
      Asset token;
      uint64 entryAmount;
  };

  struct QuRaffleInfo
  {
      id     epochWinner;
      uint64 receivedAmount;
      uint64 entryAmount;
      uint32 numberOfMembers;
      uint32 winnerIndex;
  };

  struct TokenRaffleInfo
  {
      id     epochWinner;
      Asset  token;
      uint64 entryAmount;
      uint32 numberOfMembers;
      uint32 winnerIndex;
      uint32 epoch;
  };

  // --- Full persisted state (data members only) ---
  struct State
  {
      // NOTE: ordering must exactly match the contract state member ordering.
      HashMap<id, uint8, QRAFFLE_MAX_MEMBER> registers;

      Array<ProposalInfo, QRAFFLE_MAX_PROPOSAL_EPOCH> proposals;

      HashMap<uint32, Array<VotedId, QRAFFLE_MAX_MEMBER>, QRAFFLE_MAX_PROPOSAL_EPOCH> voteStatus;
      Array<VotedId, QRAFFLE_MAX_MEMBER> tmpVoteStatus;
      Array<uint32, QRAFFLE_MAX_PROPOSAL_EPOCH> numberOfVotedInProposal;
      Array<id, QRAFFLE_MAX_MEMBER> quRaffleMembers;

      Array<ActiveTokenRaffleInfo, QRAFFLE_MAX_PROPOSAL_EPOCH> activeTokenRaffle;
      HashMap<uint32, Array<id, QRAFFLE_MAX_MEMBER>, QRAFFLE_MAX_PROPOSAL_EPOCH> tokenRaffleMembers;
      Array<uint32, QRAFFLE_MAX_PROPOSAL_EPOCH> numberOfTokenRaffleMembers;
      Array<id, QRAFFLE_MAX_MEMBER> tmpTokenRaffleMembers;

      Array<QuRaffleInfo, QRAFFLE_MAX_EPOCH> QuRaffles;

      Array<TokenRaffleInfo, 1048576> tokenRaffle;
      HashMap<id, uint64, QRAFFLE_MAX_MEMBER> quRaffleEntryAmount;
      HashSet<id, 1024> shareholdersList;

      id initialRegister1, initialRegister2, initialRegister3, initialRegister4, initialRegister5;
      id charityAddress, feeAddress, QXMRIssuer;

      uint64 epochRevenue, epochQXMRRevenue, qREAmount, totalBurnAmount, totalCharityAmount,
            totalShareholderAmount, totalRegisterAmount, totalFeeAmount, totalWinnerAmount, largestWinnerAmount;

      uint32 numberOfRegisters, numberOfQuRaffleMembers, numberOfEntryAmountSubmitted, numberOfProposals,
            numberOfActiveTokenRaffle, numberOfEndedTokenRaffle;
  };

  static_assert(std::is_trivially_copyable_v<State>, "Old state must be trivially copyable");
  static_assert(std::is_trivially_copyable_v<QuRaffleInfo>, "Old QuRaffleInfo must be trivially copyable");

}