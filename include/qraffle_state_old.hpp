#pragma once

#include "qpi_min.hpp"

// Binary layout of QRaffle contract state BEFORE your change.
// Source of truth: qubic/core/src/contracts/QRaffle.h (upstream) and the contract_def.h mapping.
//
// Contract index (file name): QRAFFLE_CONTRACT_INDEX = 19 (contract0019.<epoch>)

namespace qraffle
{
  using namespace QPI;

  // Constants copied from QRaffle.h
  static constexpr uint32 QRAFFLE_MAX_MEMBER = 65536;
  static constexpr uint32 QRAFFLE_MAX_PROPOSAL_EPOCH = 128;
  static constexpr uint32 QRAFFLE_MAX_EPOCH = 65536;
  static constexpr uint32 QRAFFLE_MAX_TOKEN_RAFFLE = 1048576;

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

  struct ActiveTokenRaffleInfo
  {
    Asset token;
    uint64 entryAmount;
  };

  // NOTE: This is the struct that changed.
  struct QuRaffleInfoOld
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

  // This struct contains ONLY data members (no methods). It matches the persisted state bytes.
  struct StateOld
  {
    // membership / DAO
    HashMap<id, uint8, QRAFFLE_MAX_MEMBER> registers;

    // governance proposals
    Array<ProposalInfo, QRAFFLE_MAX_PROPOSAL_EPOCH> proposals;
    HashMap<uint32, Array<VotedId, QRAFFLE_MAX_MEMBER>, QRAFFLE_MAX_PROPOSAL_EPOCH> voteStatus;
    Array<VotedId, QRAFFLE_MAX_MEMBER> tmpVoteStatus;
    Array<uint32, QRAFFLE_MAX_PROPOSAL_EPOCH> numberOfVotedInProposal;

    // raffle members
    Array<id, QRAFFLE_MAX_MEMBER> quRaffleMembers;

    // active token raffles
    Array<ActiveTokenRaffleInfo, QRAFFLE_MAX_PROPOSAL_EPOCH> activeTokenRaffle;
    HashMap<uint32, Array<id, QRAFFLE_MAX_MEMBER>, QRAFFLE_MAX_PROPOSAL_EPOCH> tokenRaffleMembers;
    Array<uint32, QRAFFLE_MAX_PROPOSAL_EPOCH> numberOfTokenRaffleMembers;
    Array<id, QRAFFLE_MAX_MEMBER> tmpTokenRaffleMembers;

    // epoch raffle results
    Array<QuRaffleInfoOld, QRAFFLE_MAX_EPOCH> QuRaffles;

    // finished token raffles (history)
    Array<TokenRaffleInfo, QRAFFLE_MAX_TOKEN_RAFFLE> tokenRaffle;

    // analytics
    HashMap<id, uint64, QRAFFLE_MAX_MEMBER> quRaffleEntryAmount;
    HashSet<id, 1024> shareholdersList;

    // config / addresses
    id initialRegister1, initialRegister2, initialRegister3, initialRegister4, initialRegister5;
    id charityAddress, feeAddress, QXMRIssuer;

    // accounting totals
    uint64 epochRevenue;
    uint64 epochQXMRRevenue;
    uint64 qREAmount;
    uint64 totalBurnAmount;
    uint64 totalCharityAmount;
    uint64 totalShareholderAmount;
    uint64 totalRegisterAmount;
    uint64 totalFeeAmount;
    uint64 totalWinnerAmount;
    uint64 largestWinnerAmount;

    // counters
    uint32 numberOfRegisters;
    uint32 numberOfQuRaffleMembers;
    uint32 numberOfEntryAmountSubmitted;
    uint32 numberOfProposals;
    uint32 numberOfActiveTokenRaffle;
    uint32 numberOfEndedTokenRaffle;
  };

  static_assert(sizeof(QuRaffleInfoOld) == 56, "Unexpected QuRaffleInfoOld size; check id alignment");
}
