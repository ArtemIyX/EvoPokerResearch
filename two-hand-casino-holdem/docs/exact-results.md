# Exact counts and strategy

[Conclusions](README.md) · [Rules](rules.md) · [Performance](performance-benchmarks.md)

## Coverage

| Count | Value |
| --- | ---: |
| Concrete labeled flop states with both pairs visible | 28,094,757,600 |
| Dealer and runout completions per visible state | 893,970 |
| Full labeled deals | 25,115,870,451,672,000 |
| Completions per flop state with one pair visible | 1,070,190 |

With both pairs visible, choose two dealer cards and two runout cards from the 45 unseen cards. With one pair visible, that calculation starts with 47 unseen cards. Each hidden-control dealer and runout assignment has 903 legal placements of the unobserved other pair. This constant multiplicity recovers the single-hand marginal.

The 52-card, single-visible flop-optimal result has an integer net numerator of **−600,123,513,880** across **27,813,810,024,000** labeled deals. This gives EV **−0.0215764583623** per original Ante, house edge **2.15764583623%** and RTP **97.84235416377%**. The EV per Ante also applies to the split strategy when both hands follow the single-visible policy. Each hand has the same marginal expectation, so their expected profits add.

## Optimal actions

Let `D` be the number of hidden completions and `P` the summed net units from playing one unit of Ante. Play iff `P > -D`. Equal EV takes Fold. With both Antes open, sufficient funding and no cross-wager rule, this maximizes the sum of expected hand profits. If Play funding is limited, compare the sums only across feasible action combinations.

The visible flop 2♣ 2♥ Q♥ and Hand A 8♣ 7♦ give an exact action flip.

| Hand B | Hand A Play EV | Hand A decision |
| --- | ---: | --- |
| 9♣ 6♠ | −1.036007920 | Fold |
| 9♥ 6♥ | −0.985184067 | Play |

The second hand has the same ranks in both cases. Changing its suits also changes which flush draw completions remain available. Keeping concrete card identities preserves that information. Reproduce the two rows with `solve --hand-a 8c 7d --hand-b 9c 6s --flop 2c 2h Qh` and the same command with `--hand-b 9h 6h`. Add `--baseline` for direct settlement per completion.

## Held-out global estimate

On 8,192 uniform visible states (seed 2027), the exact conditional decisions changed **355 of 16,384** actions versus the single-visible policy, with zero equal-EV decisions observed. The estimated gain was **0.000991591** units per Ante (95% CI **0.000853579 to 0.001129603**). Adding the gain to the exact hidden-policy baseline gives optimal dual-visible EV **−0.020584867**. Every sampled state used all legal dealer and runout completions. The interval quantifies state-sampling uncertainty.

The approximate blocker policy keeps the exact hidden-pair decision outside a 0.4-unit margin around the Fold threshold. Inside that margin it estimates the value of excluding completions containing the known second pair, using 192 independent draws seeded by the canonical visible state and a fixed policy seed. It changed 401 actions in the held-out sample. Its estimated regret versus exact per-state actions was **0.000186027** units per Ante (95% CI **0.000148007 to 0.000224048**). The 10M strategy comparison evaluates outcomes on a separate seeded deal stream.
