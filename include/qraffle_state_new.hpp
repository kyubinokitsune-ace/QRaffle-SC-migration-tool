#pragma once

#include "qraffle_state_old.hpp"

// Binary layout of QRaffle contract state AFTER your change.
// Difference vs old:
//   - qraffle::QuRaffleInfoOld gained field: uint32 numberOfDaoMembers
//   - This increases element size from 56 -> 64 (8 bytes delta due to alignment)
//   - This shifts everything after QuRaffles by +65536 * 8 = +524,288 bytes

namespace qraffle
{
  struct QuRaffleInfoNew
  {
    QPI::id epochWinner;
    QPI::uint64 receivedAmount;
    QPI::uint64 entryAmount;
    QPI::uint32 numberOfMembers;
    QPI::uint32 winnerIndex;
    QPI::uint32 numberOfDaoMembers;
  };

  struct StateNew
  {
    // Same prefix as StateOld
    QPI::HashMap<QPI::id, QPI::uint8, QRAFFLE_MAX_MEMBER> registers;

    QPI::Array<ProposalInfo, QRAFFLE_MAX_PROPOSAL_EPOCH> proposals;
    QPI::HashMap<QPI::uint32, QPI::Array<VotedId, QRAFFLE_MAX_MEMBER>, QRAFFLE_MAX_PROPOSAL_EPOCH> voteStatus;
    QPI::Array<VotedId, QRAFFLE_MAX_MEMBER> tmpVoteStatus;
    QPI::Array<QPI::uint32, QRAFFLE_MAX_PROPOSAL_EPOCH> numberOfVotedInProposal;

    QPI::Array<QPI::id, QRAFFLE_MAX_MEMBER> quRaffleMembers;

    QPI::Array<ActiveTokenRaffleInfo, QRAFFLE_MAX_PROPOSAL_EPOCH> activeTokenRaffle;
    QPI::HashMap<QPI::uint32, QPI::Array<QPI::id, QRAFFLE_MAX_MEMBER>, QRAFFLE_MAX_PROPOSAL_EPOCH> tokenRaffleMembers;
    QPI::Array<QPI::uint32, QRAFFLE_MAX_PROPOSAL_EPOCH> numberOfTokenRaffleMembers;
    QPI::Array<QPI::id, QRAFFLE_MAX_MEMBER> tmpTokenRaffleMembers;

    // Changed segment
    QPI::Array<QuRaffleInfoNew, QRAFFLE_MAX_EPOCH> QuRaffles;

    // Same suffix as StateOld
    QPI::Array<TokenRaffleInfo, QRAFFLE_MAX_TOKEN_RAFFLE> tokenRaffle;

    QPI::HashMap<QPI::id, QPI::uint64, QRAFFLE_MAX_MEMBER> quRaffleEntryAmount;
    QPI::HashSet<QPI::id, 1024> shareholdersList;

    QPI::id initialRegister1, initialRegister2, initialRegister3, initialRegister4, initialRegister5;
    QPI::id charityAddress, feeAddress, QXMRIssuer;

    QPI::uint64 epochRevenue;
    QPI::uint64 epochQXMRRevenue;
    QPI::uint64 qREAmount;
    QPI::uint64 totalBurnAmount;
    QPI::uint64 totalCharityAmount;
    QPI::uint64 totalShareholderAmount;
    QPI::uint64 totalRegisterAmount;
    QPI::uint64 totalFeeAmount;
    QPI::uint64 totalWinnerAmount;
    QPI::uint64 largestWinnerAmount;

    QPI::uint32 numberOfRegisters;
    QPI::uint32 numberOfQuRaffleMembers;
    QPI::uint32 numberOfEntryAmountSubmitted;
    QPI::uint32 numberOfProposals;
    QPI::uint32 numberOfActiveTokenRaffle;
    QPI::uint32 numberOfEndedTokenRaffle;
  };

  static_assert(sizeof(QuRaffleInfoNew) == 64, "Unexpected QuRaffleInfoNew size; check id alignment");
}
