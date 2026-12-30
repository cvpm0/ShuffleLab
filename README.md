# ShuffleLab


## Overview

ShuffleLab is a performance-focused C++ project for modelling and analysing card-shuffling algorithms, with an emphasis on probabilistic behaviour, empirical randomness testing, and explicit modelling assumptions.

The project supports both idealised mathematical shuffle models and human-inspired shuffling behaviour, providing a framework for running controlled experiments and analysing how different shuffling mechanisms behave relative to uniform random permutations.  

<br>
  
## Motivation

Classical results show that common shuffling procedures converge to uniform randomness at very different rates. For example, Bayer and Diaconis famously showed that approximately 7 riffle shuffles are required to adequately randomise a standard deck, while other work has demonstrated that overhand shuffles may require on the order of 10,000 repetitions to approach similar randomness.

In practice, such idealised procedures are often infeasible. In live, self-dealt tournament poker for example, time pressure frequently limits players to fewer than seven shuffles, raising a natural empirical question: how do different shuffling strategies behave when full randomisation is not achievable?

ShuffleLab was developed to investigate this gap between theory and practice by analysing shuffle behaviour under constrained shuffle counts and realistic modelling assumptions.

<br>

## Capabilities

ShuffleLab provides a framework for experimentally analysing card-shuffling behaviour under controlled conditions. Core capabilities include:

- Modelling both idealised mathematical shuffle processes and human-inspired shuffling behaviour
- Supporting established shuffle models (e.g. riffle shuffles) alongside custom, distribution-driven models
- Running large numbers of controlled trials under fixed or constrained shuffle counts
- Generating deterministic, reproducible experimental runs via explicit RNG control
- Applying statistical analyses to assess uniformity, entropy, and convergence behaviour
- Reporting results via a lightweight command-line interface focused on analysis rather than presentation

<br>

## Design and Architecture

ShuffleLab is designed to make experimental assumptions explicit while keeping the overall execution model inspectable. The system is structured around a small number of conceptual stages, each responsible for a distinct part of the experimental process.

### Design Goals

- **Reproducibility-oriented design**  
  Randomness is explicitly controlled and centralised, with the system structured to support deterministic, repeatable experimental runs.

- **Explicit modelling assumptions**  
  Shuffle behaviour is encoded directly in model definitions, making constraints and biases visible rather than hidden behind generic randomness.

- **Separation of concerns**  
  Shuffle modelling, experiment orchestration, and statistical analysis are decoupled to simplify reasoning and modification.

- **Performance transparency**  
  Computational costs are kept visible, with hot paths designed to minimise unnecessary allocation or abstraction.

### High-Level Architecture

At a conceptual level, the experimental workflow can be viewed as a staged pipeline:

Experiment Configuration -> RNG and Shuffle Model Selection -> Experiment Execution -> Statistical Accumulation -> CLI Reporting

Internally, this pipeline involves multiple intermediate steps and configuration layers, but this abstraction captures the core flow of data through the system.

<br>

## Modelling and Randomness

ShuffleLab treats randomness and shuffle behaviour as explicit modelling choices rather than implicit implementation details. Both idealised and human-inspired shuffling mechanisms are represented directly, allowing their assumptions and limitations to be examined experimentally.

### Random Number Generation

The project uses a hand-implemented PCG32 random number generator, integrated directly into the codebase rather than relying on standard library RNG facilities.

This design choice provides fine-grained control over random state, seeding behaviour, and usage patterns, and avoids opaque abstractions that can obscure experimental assumptions. Centralising randomness in this way also supports reproducibility-oriented experimentation and makes the effects of randomness easier to reason about and audit.

### Shuffle Models

ShuffleLab supports multiple approaches to modelling shuffle behaviour:

- **Idealised mathematical models**, such as riffle shuffles based on the Gilbert–Shannon–Reeds (GSR) framework, which provide a theoretical baseline for convergence to uniform randomness.

- **Human-inspired shuffle models**, where behaviour is defined using explicitly specified probability distributions to capture biases and constraints observed in real-world shuffling.

By supporting both categories within the same experimental framework, ShuffleLab enables direct comparison between theoretical expectations and empirically modelled human behaviour under constrained conditions.

### Modelling Philosophy

Rather than attempting to certify shuffles as “sufficiently random”, ShuffleLab focuses on comparative analysis. Shuffle models are evaluated relative to one another and to idealised baselines, with an emphasis on understanding how randomness degrades or improves under different assumptions and constraints.

<br>

## Experimental Workflow

ShuffleLab is organised around an experiment-driven workflow, where configuration, randomness, and modelling choices are treated as explicit inputs rather than implicit behaviour.

An experiment proceeds through the following stages:

1. **Experiment configuration**  
   Each run begins with an explicit configuration specifying shuffle models, shuffle counts, trial counts, and analysis options. This configuration defines the experimental constraints under which behaviour is evaluated.

2. **Randomness and model initialisation**  
   A central random number generator is initialised and passed explicitly to shuffle models and experiment logic, ensuring that sources of randomness are visible and controllable.

3. **Trial execution**  
   For each trial, shuffle sequences are applied according to the selected model and constraints. The experiment runner coordinates shuffle application and deck state evolution across trials.

4. **Statistical accumulation**  
   As trials complete, summary statistics are incrementally updated. These statistics are designed to capture aggregate properties of shuffle behaviour rather than individual outcomes.

5. **Reporting**  
   After all trials complete, accumulated statistics are reported via a lightweight command-line interface focused on analytical output rather than presentation.

### Statistical Analysis

ShuffleLab evaluates each shuffle sequence across three empirical randomness metrics, combined into a weighted z-score objective (lower is closer to uniform):

- **Position uniformity (chi-squared)**: measures how evenly each card lands across all 52 deck positions (expected mean $\chi^2 \approx 51$ for a uniform permutation, $\text{df} = 51$).
- **Card-to-card adjacency (chi-squared)**: measures whether pairs of cards remain adjacent after shuffling (expected mean $\chi^2 \approx 50$, $\text{df} = 50$).
- **Mixing speed (mean displacement)**: measures the mean absolute distance $|pos - card|$ cards move from their starting positions (expected $\approx 17.33$).

To avoid selection noise across $4^k$ candidate sequences, `ExperimentRunner` performs a two-stage evaluation: an initial sweep over all sequences at `--trials` trials each, followed by a validation pass that re-tests the top 10 candidates using fresh deterministic seeds and $\max(4 \times \text{trials}, 4000)$ trials (capped at `TRIAL_MAX = 100000`).

These analyses are intended to support comparative investigation between shuffle models and constraints, rather than to provide formal guarantees of randomness.

<br>

## Results

Measured on an **AMD Ryzen AI 7 350 w/ Radeon 860M** (WSL Ubuntu 24.04), compiled with **g++ 13.3.0** (`-O3 -Wall -Wextra -std=c++20` via CMake).

### 5-Shuffle Search (`k = 5`, 1,024 sequences)

Command (default configuration, all three metrics):
~~~bash
./build/shufflelab --run --seed 42
~~~
- Runtime: ~0.97s (1,000-trial sweep + 4,000-trial validation of top 10 candidates).
- Winner: `Riffle -> Riffle -> Riffle -> Riffle -> Riffle` (validated at 4,000 trials: uniformity mean $\chi^2 = 82.96$, adjacency mean $\chi^2 = 158.41$, mean displacement $= 17.03$, score $= 84.78$ vs. runner-up `Riffle x 4 -> Hindu` at score $= 499.40$).
- Stability: `Riffle x 5` ranked #1 on **10/10** fresh seeds (`--seed 1` through `--seed 10`).

Command (uniformity and adjacency only, 4,000-trial sweep + 16,000-trial validation):
~~~bash
./build/shufflelab --run --k 5 --trials 4000 --uniformity --adjacency --seed 42
~~~
- Runtime: ~3.85s.
- Winner: `Riffle -> Riffle -> Riffle -> Riffle -> Riffle` (validated at 16,000 trials: uniformity mean $\chi^2 = 190.52$, adjacency mean $\chi^2 = 476.31$, score $= 1389.35$ vs. runner-up `Riffle x 4 -> Hindu` at score $= 8198.54$).
- Stability: `Riffle x 5` ranked #1 on **5/5** fresh seeds (`--seed 101` through `--seed 105`).

Even the best 5-shuffle sequence (`Riffle x 5`) remains well above the uniform chi-squared baseline ($\approx 51$ uniformity, $\approx 50$ adjacency), consistent with Bayer & Diaconis (1992).

<br>

## Build and Run

ShuffleLab is built as a native C++20 application and is intended to be run from the command line.

### Requirements

- C++20 compiler (GCC or Clang)
- CMake 3.16 or newer

### Build and Test

~~~bash
git clone https://github.com/cvpm0/ShuffleLab.git
cd ShuffleLab
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
~~~

### Run

~~~bash
./build/shufflelab --run
./build/shufflelab --run --k 5 --trials 4000 --uniformity --adjacency --seed 42
./build/shufflelab --help
~~~

Available options:
- `--run`, `--help`, `--desc`: mode selection
- `--k <1..8>`: sequence length (default `5`)
- `--trials <1..100000>`: trials per sequence in the initial sweep (default `1000`)
- `--seed <uint64>`: master RNG seed for reproducible runs
- `--uniformity`, `--adjacency`, `--mixing`: enable specific tests (defaults to all three when none are specified)

<br>

## Limitations

ShuffleLab is intended as an exploratory analysis tool and makes no claims of providing formal guarantees about randomness or fairness.

- The statistical measures currently implemented are limited in scope and are designed for comparative analysis rather than exhaustive or adversarial testing.
- Human-inspired shuffle models are simplified abstractions and do not attempt to fully capture the complexity or variability of real-world behaviour.
- The command-line interface prioritises analytical output over usability and presentation.

These limitations are intentional and reflect the project’s focus on transparency, interpretability, and iterative experimentation.

<br>

## Future Work

Planned and potential extensions to ShuffleLab include:

- **Expanded shuffle models**  
  Adding additional idealised and human-inspired shuffle mechanisms, including more flexible composition of custom shuffle sequences and constraints.

- **Data-informed human modelling**  
  Using raw empirical data (e.g. observed card positions or shuffle traces) to inform and calibrate probability distributions used in human-inspired shuffle models, rather than relying solely on hand-specified assumptions.

- **Custom user specified distributions and parameterisation**  
  Supporting richer, configurable distributions for modelling bias and variability in human shuffling behaviour across different contexts.

- **Parallel experiment execution**  
  Introducing multithreaded execution to accelerate large experimental runs while preserving explicit control over randomness and reproducibility.

<br>

## References

- Bayer, D., & Diaconis, P. (1992). Trailing the Dovetail Shuffle to its Lair.
