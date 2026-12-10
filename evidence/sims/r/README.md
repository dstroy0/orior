# The engine in R

**Purpose:** Test whether the assumptions the other implementations rest on actually hold.
**Scope:** `evidence/sims/r/hypotheses/`

R is here for one reason the other implementations cannot cover. The Python side computes means, standard deviations, slopes, standard errors and t values, and every one of those assumes a distribution. Python's standard library carries no Shapiro-Wilk, no analysis of variance, no Wilcoxon and no Spearman. The assumption goes unchecked without these.

```
python utils/test/harness.py evidence r

Rscript evidence/sims/r/hypotheses/ratio_normality.R build/ratios.csv
Rscript evidence/sims/r/hypotheses/ladder_analysis.R build/ladder.csv
Rscript evidence/sims/r/hypotheses/language_variance.R build/language_constant.csv
```

Each reads a CSV the Python writes. Nothing here measures a corpus.

| file                             | the hypothesis it tests                                                                |
| -------------------------------- | -------------------------------------------------------------------------------------- |
| `hypotheses/ratio_normality.R`   | are the per symbol ratios normal, and if not, which way do they fail                   |
| `hypotheses/ladder_analysis.R`   | does the least squares fit's own assumption hold, and does anything survive without it |
| `hypotheses/language_variance.R` | is the spread within one language small next to the spread between languages           |

## What these found, and why they exist

**The standard errors are invalid.** The loss ratio has a skew of -4.20 and an excess kurtosis of +19.67. That gives a Jarque-Bera statistic of 800.1 against a one percent point of 9.21. The test rejects normality by a factor of 87. Each `t` and each `σ` from those values assumes something that the data denies. The distribution does not support a claim that one corpus gives 1.600 with a standard error of 0.107, with several named constants in the interval.

The part that needs no distribution survives: Spearman gives ρ = +0.049 at p = 0.76. No monotone association with collision entropy exists, and Wilcoxon separates the natural corpora from the memoryless ones at p = 0.0009 with medians of 1.195 and 0.942. The quantity separates structured sources from unstructured ones and does not vary with the alphabet weight.

**The test rejects normality for five of seven corpora.** Skew runs in both directions, from +2.98 on prime gaps to -0.37 on C source. A logarithm does not repair it, and often makes it worse, down to 5e-12 on Greek. These are not log normal either. They are non normal in ways that differ by corpus.

**A language does carry constants, and the rare half is not one of them.** The mean distance between word boundaries separates languages at F = 13.21, and collision entropy at F = 9.02. In both, the between language spread is larger than the within language spread. The rare half against a null permutation gives F = 0.66 at p = 0.68, and its between language spread of 0.0342 is smaller than its within language spread of 0.0731.

That failure is the result. A universal has to look exactly like that: it carries no information about the language that it reads. Chinese settles it. It sits 66.0 within-language deviations away on collision entropy and 22.1 on the mean gap, and 0.5 away on the rare half.

## The port

The R port of the null permutation identity is not here. It sits with the reference of its check, at `evidence/sims/r/departure.R`, and the agreement figures are in the root `README.md`.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
