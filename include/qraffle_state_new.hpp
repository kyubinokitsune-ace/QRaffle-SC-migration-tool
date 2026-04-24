#pragma once

#include "qraffle_state_old.hpp"

namespace qraffle
{
  static constexpr QPI::uint32 QRAFFLE_TOKEN_RAFFLE_SLOT_SIZE = 512;
  static constexpr QPI::uint8 QRAFFLE_MAX_PROPOSALS_PER_PROPOSER = 3;

  struct StateNew
  {
    QPI::HashMap<QPI::id, QPI::uint8, QRAFFLE_MAX_MEMBER> registers;
    QPI::Array<ProposalInfo, QRAFFLE_MAX_PROPOSAL_EPOCH> proposals;

    QPI::HashMap<QPI::id, QPI::BitArray<QRAFFLE_MAX_PROPOSAL_EPOCH>, QRAFFLE_MAX_MEMBER> voteParticipation;
    QPI::HashMap<QPI::id, QPI::BitArray<QRAFFLE_MAX_PROPOSAL_EPOCH>, QRAFFLE_MAX_MEMBER> voteValues;
    QPI::Array<QPI::uint32, QRAFFLE_MAX_PROPOSAL_EPOCH> numberOfVotedInProposal;
    QPI::Array<QPI::id, QRAFFLE_MAX_MEMBER> quRaffleMembers;

    QPI::Array<ActiveTokenRaffleInfo, QRAFFLE_MAX_PROPOSAL_EPOCH> activeTokenRaffle;
    QPI::HashMap<QPI::id, QPI::BitArray<QRAFFLE_MAX_PROPOSAL_EPOCH>, QRAFFLE_MAX_MEMBER> tokenRaffleParticipation;
    QPI::Array<QPI::id, QRAFFLE_MAX_MEMBER> tokenRaffleMemberSlots;
    QPI::Array<QPI::uint32, QRAFFLE_MAX_PROPOSAL_EPOCH> numberOfTokenRaffleMembers;

    QPI::Array<QuRaffleInfo, QRAFFLE_MAX_EPOCH> QuRaffles;
    QPI::Array<TokenRaffleInfo, QRAFFLE_MAX_TOKEN_RAFFLES> tokenRaffle;
    QPI::HashMap<QPI::id, QPI::uint64, QRAFFLE_MAX_MEMBER> quRaffleEntryAmount;
    QPI::HashSet<QPI::id, QRAFFLE_MAX_SHAREHOLDERS> shareholdersList;

    QPI::id initialRegister1, initialRegister2, initialRegister3, initialRegister4, initialRegister5;
    QPI::id charityAddress, feeAddress, QXMRIssuer;
    QPI::uint64 epochRevenue, epochQXMRRevenue, qREAmount, totalBurnAmount, totalCharityAmount,
                totalShareholderAmount, totalRegisterAmount, totalFeeAmount, totalWinnerAmount,
                largestWinnerAmount;
    QPI::uint32 numberOfRegisters, numberOfQuRaffleMembers, numberOfEntryAmountSubmitted,
                numberOfProposals, numberOfActiveTokenRaffle, numberOfEndedTokenRaffle;
    QPI::Array<QPI::uint32, QRAFFLE_MAX_EPOCH> daoMemberCount;
    QPI::HashMap<QPI::id, QPI::uint8, QRAFFLE_MAX_MEMBER> proposalsPerProposer;
  };
}
