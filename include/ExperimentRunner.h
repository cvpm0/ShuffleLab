#pragma once

#include <cstdint>
#include <vector>

#include "Deck.h"
#include "Report.h"
#include "DeckUtils.h"

class ExperimentRunner {
public:
    static constexpr int K_MIN = 1;
    static constexpr int K_MAX = 8;
    static constexpr int DEFAULT_TRIALS = 1000;
    static constexpr int TRIAL_MAX = 100000;
    static constexpr int RETEST_TOP_N = 10;

    struct ExperimentConfig {
        // configure in main to allow user specs
        int kMax = 5;           // max shuffles per trial
        int trials = DEFAULT_TRIALS; // trials per sequence
        uint64_t seed = 0;      // master RNG seed

        bool testUniformity = true;
        bool testAdjacency = true;
        bool testMixing = true;
    };

    struct CandidateResult {
        std::vector<int> seqIdx;
        double score = 0.0;
        double meanUniformity = -1.0;
        double meanAdjacency = -1.0;
        double meanDisplacement = -1.0;
        DeckContext ctx;
    };

    explicit ExperimentRunner(const ExperimentConfig& cfg);
    CandidateResult run();
    CandidateResult evaluate_sequence(const std::vector<int>& idx, int trials, uint64_t seed, uint64_t stream);

private:
    ExperimentConfig cfg;
    std::vector<Shuffle> allowed; // not yet configurable

    void apply_shuffle(DeckContext& ctx, Shuffle s);
    bool next_sequence(std::vector<int>& idx, int base);
    double score(double seqMeanUniformity, double seqMeanAdjacency, double seqMeanDisplacement);
};



