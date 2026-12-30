#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "Deck.h"
#include "ExperimentRunner.h"
#include "Random.h"
#include "Report.h"

namespace {

int g_failures = 0;

void check(bool cond, const std::string& name, const std::string& detail = "") {
    if (cond) {
        std::cout << "[PASS] " << name << "\n";
    } else {
        std::cerr << "[FAIL] " << name;
        if (!detail.empty()) std::cerr << " (" << detail << ")";
        std::cerr << "\n";
        ++g_failures;
    }
}

bool is_valid_permutation(const Deck& d) {
    std::array<bool, DECK_SIZE> seen{};
    for (Card c : d) {
        if (c >= DECK_SIZE || seen[c]) return false;
        seen[c] = true;
    }
    return true;
}

// 1. Every shuffle keeps all 52 cards (bijection / valid permutation)
void test_card_conservation() {
    constexpr int N = 2000;
    DeckContext ctx(12345ULL, 1);

    auto run_check = [&](const std::string& label, auto fn) {
        bool ok = true;
        for (int i = 0; i < N; ++i) {
            ctx.reset();
            fn(ctx);
            if (!is_valid_permutation(ctx.deck)) {
                ok = false;
                break;
            }
        }
        check(ok, "card_conservation:" + label);
    };

    run_check("cut",                 [](DeckContext& c) { c.cut(); });
    run_check("riffle",              [](DeckContext& c) { c.riffle(); });
    run_check("hindu",               [](DeckContext& c) { c.hindu(); });
    run_check("overhand",            [](DeckContext& c) { c.overhand(); });
    run_check("random_test_shuffle", [](DeckContext& c) { c.random_test_shuffle(); });
    run_check("perfect_cut",         [](DeckContext& c) { c.perfect_cut(); });
    run_check("perfect_riffle",      [](DeckContext& c) { c.perfect_riffle(); });
}

// 2. Fisher-Yates baseline is uniform and chi-squared / displacement match theory
void test_baseline_uniformity_and_chisq() {
    constexpr int TRIALS = 50000;
    DeckContext ctx(987654321ULL, 1);

    for (int t = 0; t < TRIALS; ++t) {
        ctx.reset();
        ctx.random_test_shuffle();
        ctx.observe_uniformity();
        ctx.observe_adjacency();
        ctx.observe_displacement();
    }

    auto u = report_uniformity(ctx);
    auto a = report_adjacency(ctx);
    auto d = report_displacement(ctx);

    // Expected: mean uniformity chi^2 ~ 51 (df=51), mean adjacency chi^2 ~ 50 (df=50),
    // mean displacement ~ (52^2 - 1) / (3 * 52) = 17.3269...
    // Across 52 cards, SE of the mean chi^2 is ~sqrt(2*51)/sqrt(52) ~ 1.4, so [45, 57] is >4 sigma.
    check(
        u.meanChiSq >= 45.0 && u.meanChiSq <= 57.0,
        "baseline_uniformity_chisq_near_51",
        "meanChiSq=" + std::to_string(u.meanChiSq)
    );
    check(
        a.meanChiSq >= 44.0 && a.meanChiSq <= 56.0,
        "baseline_adjacency_chisq_near_50",
        "meanChiSq=" + std::to_string(a.meanChiSq)
    );
    check(
        std::abs(d.mean - 17.3269) <= 0.15,
        "baseline_displacement_near_17.33",
        "mean=" + std::to_string(d.mean)
    );

    // Also verify no cell deviates wildly from E = TRIALS / 52
    const double expected = static_cast<double>(TRIALS) / DECK_SIZE;
    double maxRelErr = 0.0;
    for (int card = 0; card < DECK_SIZE; ++card) {
        for (int pos = 0; pos < DECK_SIZE; ++pos) {
            double relErr = std::abs(ctx.posFreq[card][pos] - expected) / expected;
            maxRelErr = std::max(maxRelErr, relErr);
        }
    }
    check(
        maxRelErr < 0.20,
        "baseline_cell_frequencies_uniform",
        "maxRelErr=" + std::to_string(maxRelErr)
    );
}

// 3. Multi-shuffle uniformity uses observation count, not shuffle count
void test_uniformity_independent_of_k() {
    constexpr int TRIALS = 10000;
    DeckContext ctx(424242ULL, 1);

    for (int t = 0; t < TRIALS; ++t) {
        ctx.reset();
        for (int s = 0; s < 5; ++s) {
            ++ctx.numShuffles;
            ctx.random_test_shuffle();
        }
        ctx.observe_uniformity();
    }

    auto u = report_uniformity(ctx);
    check(
        u.meanChiSq >= 44.0 && u.meanChiSq <= 58.0,
        "uniformity_chisq_uses_trial_count_not_numShuffles",
        "meanChiSq=" + std::to_string(u.meanChiSq)
    );
}

// 4. Same seed produces identical RNG stream, decks, and ExperimentRunner results
void test_determinism() {
    // PCG32 + DeckContext determinism
    DeckContext a(2026ULL, 7);
    DeckContext b(2026ULL, 7);
    bool decksMatch = true;
    for (int i = 0; i < 100; ++i) {
        a.riffle(); b.riffle();
        a.overhand(); b.overhand();
        a.hindu(); b.hindu();
        a.cut(); b.cut();
        if (a.deck != b.deck) {
            decksMatch = false;
            break;
        }
    }
    check(decksMatch, "determinism:same_seed_identical_shuffles");

    // Different seed should diverge
    DeckContext c(2027ULL, 7);
    c.riffle();
    DeckContext d(2026ULL, 7);
    d.riffle();
    check(c.deck != d.deck, "determinism:different_seed_diverges");

    // ExperimentRunner determinism (suppress stdout during test)
    ExperimentRunner::ExperimentConfig cfg;
    cfg.kMax = 2;
    cfg.trials = 200;
    cfg.seed = 1337ULL;
    cfg.testUniformity = true;
    cfg.testAdjacency = true;
    cfg.testMixing = true;

    std::ostringstream sink1, sink2;
    auto* origBuf = std::cout.rdbuf(sink1.rdbuf());
    ExperimentRunner r1(cfg);
    auto res1 = r1.run();
    std::cout.rdbuf(sink2.rdbuf());
    ExperimentRunner r2(cfg);
    auto res2 = r2.run();
    std::cout.rdbuf(origBuf);

    check(
        res1.seqIdx == res2.seqIdx &&
        res1.score == res2.score &&
        res1.meanUniformity == res2.meanUniformity &&
        res1.meanAdjacency == res2.meanAdjacency &&
        res1.meanDisplacement == res2.meanDisplacement &&
        sink1.str() == sink2.str(),
        "determinism:same_seed_identical_experiment_output"
    );
}

// 5. random_bounded stays in [0, bound) and handles edge cases
void test_random_bounded() {
    PCG32 rng(777ULL, 1);
    check(rng.random_bounded(1) == 0, "random_bounded:bound_1_returns_0");
    bool inRange = true;
    for (int i = 0; i < 10000; ++i) {
        uint32_t v = rng.random_bounded(52);
        if (v >= 52) {
            inRange = false;
            break;
        }
    }
    check(inRange, "random_bounded:values_in_range");
}

} // namespace

int main() {
    test_card_conservation();
    test_baseline_uniformity_and_chisq();
    test_uniformity_independent_of_k();
    test_determinism();
    test_random_bounded();

    if (g_failures > 0) {
        std::cerr << "\n" << g_failures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "\nAll tests passed.\n";
    return 0;
}
