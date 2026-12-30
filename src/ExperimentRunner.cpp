#include "ExperimentRunner.h"
#include "UI.h"
#include <algorithm>
#include <limits>


ExperimentRunner::ExperimentRunner(const ExperimentConfig& cfg) : cfg(cfg), allowed{Shuffle::Cut, Shuffle::Riffle, Shuffle::Hindu, Shuffle::Overhand} {}

void ExperimentRunner::apply_shuffle(DeckContext& ctx, Shuffle s) {
    ++ctx.numShuffles;
    switch (s) {
        case Shuffle::RandomTest:
            ctx.random_test_shuffle(); break;
        case Shuffle::Riffle:
            ctx.riffle(); break;
        case Shuffle::Hindu:
            ctx.hindu(); break;
        case Shuffle::Overhand:
            ctx.overhand(); break;
        case Shuffle::Cut:
            ctx.cut(); break;
    }
}

// Enumerate all shuffle sequences
bool ExperimentRunner::next_sequence(std::vector<int>& idx, int base) {
    for (int i = static_cast<int>(idx.size()) - 1; i >= 0; --i) {
        if (++idx[i] < base) return true;
        idx[i] = 0;
    }
    return false;
}

double ExperimentRunner::score(double seqMeanUniformity,
             double seqMeanAdjacency,
             double seqMeanDisplacement)
{
    // Expected values (theoretical / emprirical baseline) 
    constexpr double MEAN_UNIFORMITY_TARGET = 51.0;
    constexpr double MEAN_ADJACENCY_TARGET = 50.0;
    constexpr double MEAN_DISPLACEMENT_TARGET = 17.33;

    // Inverse standard deviation used to convert deviation into z-score.
    // For chi-square distribution: StdDev = sqrt(2·df), so InvStdDev = 1 / sqrt(2·df).

    constexpr double UNIFORMITY_INV_STDDEV = 0.099015; // df = 51 → StdDev = sqrt(102) ≈ 10.0995 → Inv ≈ 0.0990147543

    constexpr double ADJACENCY_INV_STDDEV = 0.1;                  // df = 50 → StdDev = sqrt(100) = 10 → Inv = 0.1

    // Displacement is not chi-square distributed. For uniform permutation of 52 cards:
    // Expected mean ≈ 17.3269, empirical StdDev ≈ 3 → InvStdDev ≈ 1/3.
    constexpr double DISPLACEMENT_INV_STDDEV = 0.333333;

    constexpr double W_UNIFORMITY = 0.25;
    constexpr double W_ADJACENCY = 0.7;    
    constexpr double W_DISPLACEMENT = 0.05;

    

    double score = 0.0; // lower = less deviation / closer to expected value
    double weightSum = 0.0;

    // NOTE: INfuture could consider more complex scoring function - add a filter before optimisation
    // Ex. if (meanDisp < 0.8 * DISPLACEMENT_TARGET) displacementPenalty += 5.0;


    // Absoloute deviation from ideal
    if (seqMeanUniformity != -1) {
        double z = (seqMeanUniformity - MEAN_UNIFORMITY_TARGET) * UNIFORMITY_INV_STDDEV;
        score += W_UNIFORMITY * z * z;
        weightSum += W_UNIFORMITY;
    }

    if (seqMeanAdjacency != -1) {
        double z = (seqMeanAdjacency - MEAN_ADJACENCY_TARGET) * ADJACENCY_INV_STDDEV;
        score += W_ADJACENCY * z * z;
        weightSum += W_ADJACENCY;
    }

    if (seqMeanDisplacement != -1) {
        double z = (seqMeanDisplacement - MEAN_DISPLACEMENT_TARGET) * DISPLACEMENT_INV_STDDEV;
        score += W_DISPLACEMENT * z * z;
        weightSum += W_DISPLACEMENT;
    }

    // Normalise so socre comparable if tests are disabled
    return (weightSum > 0.0) ? score / weightSum : 0.0;

}

ExperimentRunner::CandidateResult ExperimentRunner::evaluate_sequence(
    const std::vector<int>& idx, int trials, uint64_t seed, uint64_t stream)
{
    CandidateResult res;
    res.seqIdx = idx;
    res.ctx = DeckContext(seed, stream);

    const int k = static_cast<int>(idx.size());

    for (int t = 0; t < trials; ++t) {
        res.ctx.reset(); // sorts deck

        for (int step = 0; step < k; ++step) {
            apply_shuffle(res.ctx, allowed[idx[step]]);
        }

        // Update relevant stats
        if (cfg.testAdjacency)  res.ctx.observe_adjacency();
        if (cfg.testUniformity) res.ctx.observe_uniformity();
        if (cfg.testMixing)     res.ctx.observe_displacement();
    }

    // Aggregate statistical data across trials
    if (cfg.testUniformity) {
        res.meanUniformity = report_uniformity(res.ctx).meanChiSq;
    }

    if (cfg.testAdjacency) {
        res.meanAdjacency = report_adjacency(res.ctx).meanChiSq;
    }

    if (cfg.testMixing) {
        res.meanDisplacement = report_displacement(res.ctx).mean;
    }

    res.score = score(res.meanUniformity, res.meanAdjacency, res.meanDisplacement);
    return res;
}

ExperimentRunner::CandidateResult ExperimentRunner::run() {

    print_experiment_overview(cfg, allowed.size());

    const int base = static_cast<int>(allowed.size());
    PCG32 masterRng(cfg.seed, 1);

    // Stage 1: evaluate all base^k sequences
    int k = cfg.kMax;
    std::vector<int> idx(k, 0);
    bool hasNext = true;

    std::vector<CandidateResult> topCandidates;
    topCandidates.reserve(RETEST_TOP_N + 1);
    uint64_t seqStream = 1;

    while (hasNext) {
        uint64_t seqSeed = masterRng.next_u64();
        CandidateResult candidate = evaluate_sequence(idx, cfg.trials, seqSeed, seqStream++);

        auto pos = std::lower_bound(
            topCandidates.begin(), topCandidates.end(), candidate.score,
            [](const CandidateResult& a, double s) { return a.score < s; }
        );
        if (pos != topCandidates.end() || static_cast<int>(topCandidates.size()) < RETEST_TOP_N) {
            topCandidates.insert(pos, std::move(candidate));
            if (static_cast<int>(topCandidates.size()) > RETEST_TOP_N) {
                topCandidates.pop_back();
            }
        }

        hasNext = next_sequence(idx, base);
    }

    // Stage 2: re-test top candidates with fresh deterministic seeds and more trials
    int retestTrials = std::min(TRIAL_MAX, std::max(cfg.trials * 4, 4000));
    std::vector<CandidateResult> retested;
    retested.reserve(topCandidates.size());

    for (const auto& cand : topCandidates) {
        uint64_t freshSeed = masterRng.next_u64();
        retested.push_back(evaluate_sequence(cand.seqIdx, retestTrials, freshSeed, seqStream++));
    }

    std::sort(retested.begin(), retested.end(),
        [](const CandidateResult& a, const CandidateResult& b) {
            return a.score < b.score;
        }
    );

    const CandidateResult& best = retested.front();
    print_experiment_results(cfg, best.ctx, best.seqIdx, retested, retestTrials);
    return best;
}


