#include "three_card_poker/exact.hpp"
#include "evaluation_cache.hpp"
#include "wager_rules.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <numeric>
#include <stdexcept>

namespace three_card_poker {
namespace {

using detail::PlayedOutcome;

constexpr std::array played_outcomes{
    PlayedOutcome::dealer_unqualified, PlayedOutcome::player_win,
    PlayedOutcome::dealer_win, PlayedOutcome::tie
};
using OutcomeCounts = std::array<std::uint64_t, played_outcomes.size()>;
using OutcomePayoffs = std::array<int, played_outcomes.size()>;

struct ScoredHand {
    std::uint64_t mask;
    ThreeCards cards;
    ThreeCardScore score;
    bool qualifies;
};

constexpr std::uint64_t card_bit(Card card)
{
    return std::uint64_t{1} << card.id();
}

constexpr std::size_t outcome_index(PlayedOutcome outcome)
{
    return static_cast<std::size_t>(outcome);
}

constexpr auto full_deck()
{
    std::array<Card, Card::deck_size> deck{};
    for (unsigned id = 0; id < deck.size(); ++id) {
        deck[id] = Card{id};
    }
    return deck;
}

template <std::size_t Index = 0, std::size_t Size, typename Visit>
void for_each_combination(std::span<const Card> deck, std::size_t first,
                          std::array<Card, Size>& cards, const Visit& visit)
{
    if constexpr (Index == Size) {
        visit(cards);
    } else {
        const auto last = deck.size() - (Size - Index);
        for (auto i = first; i <= last; ++i) {
            cards[Index] = deck[i];
            for_each_combination<Index + 1>(deck, i + 1, cards, visit);
        }
    }
}

std::vector<ScoredHand> score_hands(std::span<const Card> deck)
{
    const auto n = deck.size();
    std::vector<ScoredHand> hands;
    hands.reserve(n * (n - 1) * (n - 2) / 6);
    ThreeCards cards{};
    for_each_combination(deck, 0, cards, [&hands](const ThreeCards& hand) {
        const auto mask = card_bit(hand[0]) | card_bit(hand[1]) | card_bit(hand[2]);
        const auto score = evaluate_three(hand);
        hands.push_back({mask, hand, score, dealer_qualifies(score)});
    });
    return hands;
}

OutcomeCounts count_outcomes_reference(const ScoredHand& player, const std::vector<ScoredHand>& hands)
{
    OutcomeCounts counts{};
    for (const auto& dealer : hands) {
        if ((player.mask & dealer.mask) == 0) {
            const auto outcome = detail::played_outcome(player.score, dealer.score, dealer.qualifies);
            ++counts[outcome_index(outcome)];
        }
    }
    return counts;
}

using ScoreList = std::vector<ThreeCardScore>;

struct ScoreCounts {
    std::uint64_t lower;
    std::uint64_t equal;
    std::uint64_t higher;
};

ScoreCounts count_scores(const ScoreList& scores, const ThreeCardScore& player)
{
    const auto lower = std::lower_bound(scores.begin(), scores.end(), player);
    const auto upper = std::upper_bound(lower, scores.end(), player);
    return {
        static_cast<std::uint64_t>(lower - scores.begin()),
        static_cast<std::uint64_t>(upper - lower),
        static_cast<std::uint64_t>(scores.end() - upper),
    };
}

std::size_t pair_index(Card first, Card second)
{
    const auto low = std::min(first.id(), second.id());
    const auto high = std::max(first.id(), second.id());
    return high * (high - 1) / 2 + low;
}

class DealerScoreIndex {
public:
    explicit DealerScoreIndex(const std::vector<ScoredHand>& hands)
    {
        std::vector<const ScoredHand*> qualified;
        qualified.reserve(hands.size());
        for (const auto& hand : hands) {
            if (hand.qualifies) {
                qualified.push_back(&hand);
            }
        }
        // Inserting in score order keeps every subset's scores sorted.
        std::ranges::sort(qualified, {}, [](const ScoredHand* hand) { return hand->score; });
        all_.reserve(qualified.size());
        for (const auto* hand : qualified) {
            const auto [first, second, third] = hand->cards;
            all_.push_back(hand->score);
            by_card_[first.id()].push_back(hand->score);
            by_card_[second.id()].push_back(hand->score);
            by_card_[third.id()].push_back(hand->score);
            by_pair_[pair_index(first, second)].push_back(hand->score);
            by_pair_[pair_index(first, third)].push_back(hand->score);
            by_pair_[pair_index(second, third)].push_back(hand->score);
        }
    }

    OutcomeCounts count_outcomes(const ScoredHand& player, std::uint64_t dealer_hands) const
    {
        const auto [first, second, third] = player.cards;
        const auto all = count_scores(all_, player.score);
        const auto first_card = count_scores(by_card_[first.id()], player.score);
        const auto second_card = count_scores(by_card_[second.id()], player.score);
        const auto third_card = count_scores(by_card_[third.id()], player.score);
        const auto first_second = count_scores(by_pair_[pair_index(first, second)], player.score);
        const auto first_third = count_scores(by_pair_[pair_index(first, third)], player.score);
        const auto second_third = count_scores(by_pair_[pair_index(second, third)], player.score);

        // Inclusion-exclusion removes hands sharing one or more player cards.
        // The intersection of all three exclusions is the player's own hand.
        const auto disjoint = [&](auto member) {
            return all.*member + first_second.*member + first_third.*member + second_third.*member
                - (first_card.*member + second_card.*member + third_card.*member);
        };
        const auto wins = disjoint(&ScoreCounts::lower);
        const auto ties = disjoint(&ScoreCounts::equal) - static_cast<unsigned>(player.qualifies);
        const auto losses = disjoint(&ScoreCounts::higher);
        OutcomeCounts result{};
        result[outcome_index(PlayedOutcome::dealer_unqualified)] = dealer_hands - wins - ties - losses;
        result[outcome_index(PlayedOutcome::player_win)] = wins;
        result[outcome_index(PlayedOutcome::dealer_win)] = losses;
        result[outcome_index(PlayedOutcome::tie)] = ties;
        return result;
    }

private:
    ScoreList all_;
    std::array<ScoreList, Card::deck_size> by_card_;
    std::array<ScoreList, Card::deck_size * (Card::deck_size - 1) / 2> by_pair_;
};

OutcomePayoffs play_payoffs(const ThreeCardScore& score)
{
    OutcomePayoffs payoff{};
    const auto bonus = detail::ante_bonus_multiplier(score.category);
    for (const auto outcome : played_outcomes) {
        const auto multipliers = detail::main_multipliers(outcome);
        payoff[outcome_index(outcome)] = multipliers.ante + multipliers.play + bonus;
    }
    return payoff;
}

void add_outcomes(ExactWager& result, std::uint64_t count, std::uint64_t stake, int net)
{
    if (count != 0) {
        result.outcomes += count;
        result.stake_sum += stake * count;
        result.net_sum += net * static_cast<std::int64_t>(count);
        result.payoffs[net] += count;
    }
}

void add_player_hand(ExactPolicy& policy, Action action, std::uint64_t dealer_hands,
                     const OutcomeCounts& counts, const OutcomePayoffs& payoffs)
{
    if (action == Action::fold) {
        policy.folded += dealer_hands;
        add_outcomes(policy.main, dealer_hands, 1, detail::fold_ante_multiplier);
        return;
    }

    policy.played += dealer_hands;
    policy.dealer_unqualified += counts[outcome_index(PlayedOutcome::dealer_unqualified)];
    policy.player_wins += counts[outcome_index(PlayedOutcome::player_win)];
    policy.dealer_wins += counts[outcome_index(PlayedOutcome::dealer_win)];
    policy.showdown_ties += counts[outcome_index(PlayedOutcome::tie)];
    for (std::size_t i = 0; i < counts.size(); ++i) {
        add_outcomes(policy.main, counts[i], 2, payoffs[i]);
    }
}

void validate_deck(std::span<const Card> deck)
{
    if (deck.size() < 6 || deck.size() > Card::deck_size) {
        throw std::invalid_argument("exact analysis requires between 6 and 52 cards");
    }
    std::uint64_t seen = 0;
    for (const auto card : deck) {
        const auto bit = card_bit(card);
        if ((seen & bit) != 0) {
            throw std::invalid_argument("duplicate card in exact analysis deck");
        }
        seen |= bit;
    }
}

template<typename CountOutcomes>
ExactMain analyze_hands(const std::vector<ScoredHand>& hands, const CountOutcomes& count_outcomes)
{
    ExactMain result;
    result.decisions.reserve(hands.size());
    for (const auto& player : hands) {
        const auto counts = count_outcomes(player);
        const auto payoffs = play_payoffs(player.score);
        const auto dealer_hands = std::accumulate(counts.begin(), counts.end(), std::uint64_t{0});
        std::int64_t play_net_sum = 0;
        for (std::size_t i = 0; i < counts.size(); ++i) {
            play_net_sum += static_cast<std::int64_t>(counts[i]) * payoffs[i];
        }
        const auto fold_net_sum = static_cast<std::int64_t>(dealer_hands) * detail::fold_ante_multiplier;
        const auto optimal = play_net_sum > fold_net_sum ? Action::play : Action::fold;
        const auto q64 = player.score >= detail::q64_cutoff ? Action::play : Action::fold;

        result.dealer_qualifies += dealer_hands - counts[outcome_index(PlayedOutcome::dealer_unqualified)];
        result.equal_ev_hands += play_net_sum == fold_net_sum;
        result.decisions.push_back({player.cards, dealer_hands, play_net_sum, optimal, q64});
        add_player_hand(result.optimal, optimal, dealer_hands, counts, payoffs);
        add_player_hand(result.q64, q64, dealer_hands, counts, payoffs);
    }
    return result;
}

} // namespace

ExactMain analyze_main()
{
    constexpr auto deck = full_deck();
    return analyze_main(deck);
}

ExactMain analyze_main(std::span<const Card> deck)
{
    validate_deck(deck);
    const auto hands = score_hands(deck);
    const DealerScoreIndex index(hands);
    const auto remaining = static_cast<std::uint64_t>(deck.size() - ThreeCards{}.size());
    const auto dealer_hands = remaining * (remaining - 1) * (remaining - 2) / 6;
    return analyze_hands(hands, [&](const ScoredHand& player) {
        return index.count_outcomes(player, dealer_hands);
    });
}

ExactMain analyze_main_reference()
{
    constexpr auto deck = full_deck();
    return analyze_main_reference(deck);
}

ExactMain analyze_main_reference(std::span<const Card> deck)
{
    validate_deck(deck);
    const auto hands = score_hands(deck);
    return analyze_hands(hands, [&](const ScoredHand& player) {
        return count_outcomes_reference(player, hands);
    });
}

ExactWager analyze_pair_plus()
{
    constexpr auto deck = full_deck();
    ExactWager result;
    ThreeCards cards{};
    for_each_combination(deck, 0, cards, [&result](const ThreeCards& hand) {
        add_outcomes(result, 1, 1, detail::pair_plus_multiplier(evaluate_three(hand)));
    });
    return result;
}

ExactWager analyze_six_card_bonus(bool reference)
{
    constexpr auto deck = full_deck();
    ExactWager result;
    SixCards cards{};
    for_each_combination(deck, 0, cards, [&result, reference](const SixCards& hand) {
        const auto multiplier = reference ? detail::six_card_bonus_multiplier(best_five_of_six(hand))
                                          : detail::cached_six_card_bonus(hand);
        add_outcomes(result, 1, 1, multiplier);
    });
    return result;
}

} // namespace three_card_poker
