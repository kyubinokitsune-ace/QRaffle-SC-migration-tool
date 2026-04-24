#pragma once

#include "qpi_min.hpp"

namespace qraffle
{
  using namespace QPI;

  static constexpr uint32 QRAFFLE_MAX_MEMBER = 65536;
  static constexpr uint32 QRAFFLE_MAX_PROPOSAL_EPOCH = 128;
  static constexpr uint32 QRAFFLE_MAX_EPOCH = 65536;
  static constexpr uint32 QRAFFLE_MAX_TOKEN_RAFFLES = 1048576;
  static constexpr uint32 QRAFFLE_MAX_SHAREHOLDERS = 1024;

  struct ProposalInfo
  {
    Asset token;
    id proposer;
    uint64 entryAmount;
    uint32 nYes;
    uint32 nNo;
  };

  struct VotedId
  {
    id user;
    bit status;
  };

  struct QuRaffleInfo
  {
    id epochWinner;
    uint64 receivedAmount;
    uint64 entryAmount;
    uint32 numberOfMembers;
    uint32 winnerIndex;
  };

  struct TokenRaffleInfo
  {
    id epochWinner;
    Asset token;
    uint64 entryAmount;
    uint32 numberOfMembers;
    uint32 winnerIndex;
    uint32 epoch;
  };

  struct ActiveTokenRaffleInfo
  {
    Asset token;
    uint64 entryAmount;
  };

  struct StateOld
  {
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
    Array<TokenRaffleInfo, QRAFFLE_MAX_TOKEN_RAFFLES> tokenRaffle;
    HashMap<id, uint64, QRAFFLE_MAX_MEMBER> quRaffleEntryAmount;
    HashSet<id, QRAFFLE_MAX_SHAREHOLDERS> shareholdersList;

    id initialRegister1, initialRegister2, initialRegister3, initialRegister4, initialRegister5;
    id charityAddress, feeAddress, QXMRIssuer;
    uint64 epochRevenue, epochQXMRRevenue, qREAmount, totalBurnAmount, totalCharityAmount,
           totalShareholderAmount, totalRegisterAmount, totalFeeAmount, totalWinnerAmount,
           largestWinnerAmount;
    uint32 numberOfRegisters, numberOfQuRaffleMembers, numberOfEntryAmountSubmitted,
           numberOfProposals, numberOfActiveTokenRaffle, numberOfEndedTokenRaffle;
    Array<uint32, QRAFFLE_MAX_EPOCH> daoMemberCount;
  };

  static_assert(sizeof(VotedId) == 40, "Unexpected VotedId size");
  static_assert(sizeof(QuRaffleInfo) == 56, "Unexpected QuRaffleInfo size");
}
