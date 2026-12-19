---
title: "Periodic gaps and alias peaks in frequency recovery"
author:
  - name: "Lina Sørensen"
    affiliations: ["RedTilde Example Series", "Synthetic Signal Studies"]
    note: "Corresponding author for this sample."
  - name: "Tomás Vela"
    affiliations: ["RedTilde Example Series"]
  - name: "Élodie Nguyen"
    affiliations: ["Synthetic Signal Studies"]
date: "2026-12-18"
keywords: [uneven sampling, periodogram, aliasing, reproducibility]
bibliography: references.bib
csl: apa
running-title: "Periodic gaps and alias peaks"
paper:
  size: A4
  columns: 2
  margins-mm: {top: 22, right: 20, bottom: 22, left: 20}
  column-gap-mm: 6
  body-size-pt: 11
  line-spacing: 1.15
fonts:
  title: "Cambria"
  body: "Times New Roman"
  headings: "Segoe UI"
  abstract: "Cambria"
  captions: "Segoe UI"
  tables: "Cambria"
  footnotes: "Cambria"
  bibliography: "Cambria"
  running-header: "Segoe UI"
  running-footer: "Segoe UI"
  code: "Consolas"
  math: "Cambria Math"
---

## Abstract

We compare six observation schedules for estimating the frequency of a sinusoid from a finite and imperfectly sampled record. A fixed synthetic experiment crosses three injected frequencies, four noise scales, and twelve phase and noise trials. Every fit evaluates the same frequency grid and uses a floating mean. **Recovery** is the event $|\hat f-f_0|\leq 0.005$ cycles per day, with $f_0$ available from the simulation.

Daily sampling, perturbed timestamps, a 24-day outage, five observations per week, and an early 42-day campaign recover all 720 frequencies across their combined trials. Regular sampling every third day recovers 80 of 144. Its largest alternative peaks often fit almost as well as the winning peak. The appendices give every input frequency, selected frequency, fit score, and separation from the best competing solution.

## 1. Introduction

The timestamp pattern of a survey determines which periods can be distinguished from finite observations. A survey may follow a nominal daily schedule, lose a block of measurements during maintenance, or sample at a fixed interval because of transmission or power constraints. The same number of observations can encode very different information about the underlying signal.

Least-squares and periodogram methods support frequency analysis of unevenly sampled observations [@lomb1976] [@scargle1982]. A general projection-based approach also accounts for trends and correlated noise [@lenoir2018]. This experiment takes inspiration from those methods and uses a small synthetic signal with a floating-mean sinusoidal fit. Its observation schedules and figures are original to this example.

The first question is practical. Which of the chosen schedules recovers a known frequency from the same nominal campaign? The second asks how much better the winning candidate fits than a distant alternative. Both readouts matter. A fit can explain most of the recorded variation while its frequency label stays ambiguous.

The time unit is a day. The amplitude unit is the amplitude of the injected cosine. The dataset contains simulations, and the listed author names and affiliations identify the sample manuscript.

## 2. Simulation design

### 2.1 Signal and phases

Plan 120 measurements on nominal days $i=0,\ldots,119$. For a schedule with actual timestamp $t_i$, the latent signal is a constant offset plus a unit-amplitude cosine. The trial index sets the initial phase in steps of one twelfth of a cycle.

$$
\begin{aligned}
\phi_r &= (r-1)/12, \\
y_i &= 0.18 + \cos(2\pi(f_0 t_i+\phi_r)) + \sigma z_i.
\end{aligned}
$$

We use $f_0=0.1250$, $0.2130$, and $0.3387$ cycles per day. The first is on the tested frequency grid. The other two fall between grid points. This separates rounding of the selected grid point from selection of a distant periodic alternative.

The noise scales $\sigma$ are 0.08, 0.20, 0.38, and 0.60. Each $z_i$ is the sum of twelve deterministic pseudo-uniform draws minus six. This gives a bounded, approximately bell-shaped perturbation with a nominal variance near one. The example uses these draws to generate repeatable perturbations for the table. The calculation of recovery rates treats the trials as an enumerated set of scenarios.

### 2.2 Observation schedules

The daily schedule retains the original grid. The jittered schedule adds $0.20 \sin(2\pi i/11)$ days to each nominal timestamp and retains every observation. Four additional schedules use the original timestamps and select days with deterministic masks.

| Schedule | Retained observations | Retention rule |
| --- | ---: | --- |
| Daily | 120 | Keep each day |
| Jittered daily | 120 | Keep each day with timestamp jitter |
| 24-day outage | 96 | Omit days 40 through 63 |
| Five of seven | 86 | Keep offsets 0 through 4 in each week |
| Short campaign | 42 | Keep days 0 through 41 |
| Every third day | 40 | Keep days divisible by three |

*Table 1. The masks cover isolated outages, periodic gaps, a shorter campaign, and uniform decimation.*

![An interrupted synthetic waveform over six raster rows marking the retained times for each schedule.](assets/observation-cadence.png)

*Figure 1. The top panel shows the outage schedule for a 0.2130-cycle-per-day signal at noise scale 0.38 and trial 4. The bottom panel shows every retained timestamp for each schedule.*

The outage and short-campaign examples distinguish loss of observations from loss of elapsed time. The outage removes 24 observations while retaining the first and last days. The short campaign retains only the early part of the survey and also shortens the interval over which phases can diverge.

### 2.3 Pairing the perturbations

For a fixed frequency, noise scale and trial, generate all 120 noise terms in nominal-day order. Use the same sequence for all schedules and apply the observation mask afterward. The jitter case uses the perturbed timestamp in the cosine while retaining the noise associated with its nominal day index.

This pairing holds the input perturbations fixed across schedules. Performance differences can then be read in the context of sample count, time span and cadence. Discarding days before advancing the pseudo-random sequence would give different perturbations to later retained measurements, making the comparison harder to interpret.

```mermaid
flowchart TB
    A["Set frequency, scale and trial"] --> B["Generate phase and 120 noise terms"]
    B --> C["Assign timestamps and apply schedule"]
    C --> D["Fit the same frequency grid"]
    D --> E["Rank the surviving peaks"]
    E --> F["Record error, fit score and gap"]
```

*Diagram 1. Schedule selection sits between data generation and the common frequency-fit procedure.*

## 3. Frequency fitting

### 3.1 Model and score

At each candidate frequency $f$, fit a constant offset plus a cosine and a sine to the available observations. The cosine and sine coefficients account for unknown phase. Fitting the offset jointly with them is the floating-mean model described in the generalized Lomb–Scargle formulation [@zechmeister2009].

$$
m(t;f)=b+a_c\cos(2\pi f t)+a_s\sin(2\pi f t).
$$

Score the fit by the fraction of the constant-model sum of squares explained by the sinusoidal terms. The estimate uses the model with the highest score on the tested grid.

$$
S(f)=1-\frac{\sum_i(y_i-m(t_i;f))^2}{\sum_i(y_i-\bar y)^2}.
$$

The search grid is $f_j=0.025+0.0025j$ cycles per day for integers $j=0,\ldots,184$. Its upper edge is 0.485 cycles per day. In a tie, choose the lower grid frequency. No interpolation between grid points enters the reported estimates.

A useful way to compute the fit is to subtract the mean from each of the cosine and sine vectors at a candidate frequency. With those centered columns denoted $c$ and $s$ and the centered data denoted $v$, solve a two-column normal system.

$$
\begin{bmatrix}c^\top c & c^\top s\\ c^\top s & s^\top s\end{bmatrix}
\begin{bmatrix}a_c\\ a_s\end{bmatrix}
=
\begin{bmatrix}c^\top v\\ s^\top v\end{bmatrix}.
$$

The determinant is positive for every schedule and frequency in this experiment. A study using different timestamps should check the rank or use a rank-revealing least-squares routine. Centering the cosine and sine accounts for the fitted constant without storing another column for every grid point.

### 3.2 Measures of recovery and ambiguity

The signed frequency error is $\hat f-f_0$. An estimate counts as a recovery if its absolute error is at most 0.005 cycles per day, or two grid intervals. For each trial we also record the fitted amplitude $\sqrt{a_c^2+a_s^2}$ and the winning score.

To measure ambiguity, find the largest score at least 0.025 cycles per day away from the winner. The *gap* is the winning score minus this alternative score. The separation rule evaluates a competing region of the frequency grid instead of treating an adjacent bin on the same broad peak as a distinct candidate. This is a geometric readout of the curve, with no distributional calibration attached to its value.

The cadence-only spectrum in Figure 2 evaluates the squared magnitude of the mean complex exponential over the retained timestamps. It depends only on the schedule. Peaks in this spectrum identify frequency separations for which the retained phases tend to recur.

```mermaid
sequenceDiagram
    participant S as Schedule
    participant F as Frequency fit
    participant L as Trial ledger
    S->>F: Retained times and amplitudes
    F->>F: Scan grid with floating mean
    F->>L: Winner, score, amplitude, and gap
    L->>L: Compare winner with injected frequency
```

*Diagram 2. The injected frequency is used for evaluation after the fit has returned a result.*

## 4. Results

![Frequency-fit curves and cadence-only spectra for daily and every-third-day sampling.](assets/cadence-periodogram.png)

*Figure 2. Panel A uses input frequency 0.1250 cycles per day, noise scale 0.38, and trial 4. Panel B shows the spectral window of each schedule over the same frequency grid.*

In the illustrated trial, both schedules select the injected frequency. The daily fit has score 0.7768 and a gap of 0.7525. The every-third-day fit gets a slightly higher score of 0.7975, with a much smaller gap of 0.0102. A strong alternative remains near the results for the decimated schedule.

### 4.1 Recovery counts

Each cell summarizes 36 trials from three injected frequencies and twelve phase and noise combinations. The result is a count observed within the stated grid and tolerance.

| Schedule | 0.08 | 0.20 | 0.38 | 0.60 |
| --- | ---: | ---: | ---: | ---: |
| Daily | 36/36 | 36/36 | 36/36 | 36/36 |
| Jittered daily | 36/36 | 36/36 | 36/36 | 36/36 |
| 24-day outage | 36/36 | 36/36 | 36/36 | 36/36 |
| Five of seven | 36/36 | 36/36 | 36/36 | 36/36 |
| Short campaign | 36/36 | 36/36 | 36/36 | 36/36 |
| Every third day | 16/36 | 23/36 | 22/36 | 19/36 |

*Table 2. Recovered frequencies by schedule and noise scale.*

![Recovery counts for six sampling schedules and four noise levels.](assets/recovery-rates.png)

*Figure 3. Each cell shows the number of frequencies recovered within tolerance out of 36 trials.*

The five schedules that retain a daily grid or perturb it slightly recover all 720 cases within 0.005 cycles per day. The early 42-day schedule has larger errors at the highest two noise scales. Its worst absolute error at $\sigma=0.60$ is 0.0045 cycles per day, which stays inside the study's tolerance.

The every-third-day cases recover 80 of 144 trials. Their count varies nonmonotonically with the noise scale because the discrete samples admit closely competing frequency candidates. Perturbations can change which candidate leads. The median gap for this schedule declines from 0.0262 at $\sigma=0.08$ to 0.0129 at $\sigma=0.60$.

### 4.2 Ambiguity from the cadence

With observations only at $t_i=3m$, adding $1/3$ cycles per day to a frequency adds exactly $m$ cycles at each retained sample. The sine and cosine therefore repeat their values on the observed grid at these two frequencies. Reflection can provide another alias. The narrow search grid samples the alternatives at slightly different distances from their exact frequencies, so the numerical scores can differ even when the continuous search model has equivalent solutions.

Daily sampling removes this specific ambiguity within the stated search interval. Periodic omissions such as five-of-seven sampling still give some separations more weight than others. Outages and shorter records change the spectral window in different ways. Figure 2 shows the recurrence near $1/3$ cycles per day in the decimated cadence-only spectrum.

## 5. Discussion

The recovery count and the gap describe different experimental outcomes. The daily and short schedules both meet the tolerance on this dataset, but the wider spread of short-campaign frequency errors indicates how a stricter tolerance could distinguish them. Likewise, a single correct winner for the every-third-day schedule can carry a small gap and substantial ambiguity.

For a follow-up survey, examine the candidate frequencies before committing the observation calendar. If two proposed periods almost agree at all scheduled timestamps, add observations at times where their predicted phases separate. A regular interval can serve operational needs while occasional offsets provide useful discriminatory measurements. The character of those offsets matters as much as the raw count when the original ambiguity is periodic.

The simulated signal has a constant offset, a single stationary sinusoid and bounded independent perturbations. Real time series can show trends, multiple periodic components, correlated errors, and timing uncertainty. A model for those components changes the fitted subspaces and the interpretation of a score [@lenoir2018]. Segment averaging [@welch1967] addresses variability in spectral estimates with its own assumptions about the record and the windows.

### Reporting decisions

> [!STOP]
> A recovery count from this simulated dataset cannot establish the sensitivity of an observing instrument.

Report the search interval, spacing, tie rule, and minimum competing-peak distance with any quoted peak. In this example, moving the search edge would change which aliases are available to compete, even with the same observations. Finer grid spacing would reduce rounding of some reported frequencies, while frequencies that agree on the retained dates would continue to compete.

The trial ledger records the signed error as well as the selected frequency. This preserves the direction of a large error in a way that a recovery count alone cannot show. The fitted amplitude belongs to the selected frequency. Its physical interpretation depends on the accuracy of that selection and on the chosen model.

## 6. Reproducibility

### 6.1 Random numbers and masks

Index the three input frequencies by $q=1,2,3$ in the order listed and the four noise scales by $s=1,\ldots,4$. For trial $r$, initialize a 32-bit unsigned state to $100000q+1000s+r$. For each of the 120 nominal days, advance the state twelve times and sum the resulting uniforms. Subtract six from that sum to get the day's $z_i$.

```python
def deviations(frequency_index, noise_index, trial):
    state = 100000 * frequency_index + 1000 * noise_index + trial
    modulus = 2 ** 32
    for day in range(120):
        total = 0.0
        for draw in range(12):
            state = (1664525 * state + 1013904223) % modulus
            total += (state + 0.5) / modulus
        yield total - 6.0
```

Use the masks in Table 1 and retain the original absolute day count for the fit. Re-indexing retained observations to an uninterrupted integer grid would alter the continuous-time model.

### 6.2 Ledger data dictionary

| Field | Definition |
| --- | --- |
| Input f | Injected frequency in cycles per day |
| Run | Trial number within one input frequency and noise scale |
| Fitted f | Grid frequency with the highest fit score |
| Error | Fitted frequency minus the injected frequency |
| Gain | Magnitude of the fitted sine and cosine coefficients |
| Score | Fraction of the constant-model residual sum of squares explained |
| Gap | Winning score minus the strongest separated competitor |

The appendices group fixed-width trial records by schedule and noise scale. Within each group, read the three input frequencies in ascending order, with twelve trials for each. A record occupies two lines. The first gives the input frequency, trial, fitted frequency, and error. The second gives the amplitude, score, gap, and recovery outcome. Displayed values are rounded after ranking the grid points and applying the recovery tolerance.

### 6.3 Independent consistency checks

The daily, jittered, and outage schedules retain 120, 120, and 96 observations. The record on the every-third-day grid includes days 0 through 117 at intervals of three days. Its cadence-only spectrum has unit power at exactly $1/3$ cycles per day by construction. The decimal grid approaches that exact value at neighboring frequencies.

At input frequency 0.1250 and noise scale 0.38, trial 4 corresponds to the two curves in Figure 2. Recalculate the score and gap from the stated grid, then check those rows in Appendices A and F. The comparison of candidate frequencies uses the same score normalization within each schedule.

The summary table contains 24 cells with 36 trials each for a total of 864 fits. The fitted scores and gaps can be regenerated from the code fragment, schedule definitions and closed-form normal equations. The per-trial records are included as an audit trail and as a long-manuscript editing example.

## References

Lenoir, G., & Crucifix, M. (2018). A general theory on frequency and time–frequency analysis of irregularly sampled time series based on projection methods – Part 1: Frequency analysis. *Nonlinear Processes in Geophysics*, 25(1), 145–173. [Article and license](https://npg.copernicus.org/articles/25/145/2018/)

Lomb, N. R. (1976). Least-squares frequency analysis of unequally spaced data. *Astrophysics and Space Science*, 39, 447–462. [DOI](https://doi.org/10.1007/BF00648343)

Scargle, J. D. (1982). Studies in astronomical time series analysis. II. Statistical aspects of spectral analysis of unevenly spaced data. *The Astrophysical Journal*, 263, 835–853. [DOI](https://doi.org/10.1086/160554)

Welch, P. D. (1967). The Use of Fast Fourier Transform for the Estimation of Power Spectra. *IEEE Transactions on Audio and Electroacoustics*, 15(2), 70–73. [DOI](https://doi.org/10.1109/TAU.1967.1161901)

Zechmeister, M., & Kürster, M. (2009). The generalised Lomb-Scargle periodogram. *Astronomy & Astrophysics*, 496(2), 577–584. [DOI](https://doi.org/10.1051/0004-6361:200811296)

## Appendix A. Daily

Keep every day on the nominal time grid. The fit uses 120 retained observations.

### A.1 Noise scale 0.08

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9827   0.9882   0.9806   hit
 0.1250    02    0.1250   +0.0000
    0.9944   0.9890   0.9809   hit
 0.1250    03    0.1250   +0.0000
    1.0005   0.9856   0.9783   hit
 0.1250    04    0.1250   +0.0000
    0.9978   0.9900   0.9799   hit
 0.1250    05    0.1250   +0.0000
    1.0089   0.9875   0.9744   hit
 0.1250    06    0.1250   +0.0000
    0.9878   0.9879   0.9801   hit
 0.1250    07    0.1250   +0.0000
    1.0058   0.9875   0.9799   hit
 0.1250    08    0.1250   +0.0000
    0.9781   0.9857   0.9759   hit
 0.1250    09    0.1250   +0.0000
    1.0023   0.9886   0.9810   hit
 0.1250    10    0.1250   +0.0000
    0.9911   0.9887   0.9792   hit
 0.1250    11    0.1250   +0.0000
    0.9894   0.9885   0.9776   hit
 0.1250    12    0.1250   +0.0000
    0.9914   0.9884   0.9805   hit
 0.2130    01    0.2125   -0.0005
    0.9935   0.9777   0.9663   hit
 0.2130    02    0.2125   -0.0005
    0.9732   0.9763   0.9654   hit
 0.2130    03    0.2125   -0.0005
    1.0008   0.9778   0.9693   hit
 0.2130    04    0.2125   -0.0005
    0.9846   0.9722   0.9631   hit
 0.2130    05    0.2125   -0.0005
    0.9942   0.9795   0.9695   hit
 0.2130    06    0.2125   -0.0005
    1.0053   0.9756   0.9672   hit
 0.2130    07    0.2125   -0.0005
    0.9956   0.9805   0.9727   hit
 0.2130    08    0.2125   -0.0005
    1.0191   0.9753   0.9680   hit
 0.2130    09    0.2125   -0.0005
    1.0009   0.9754   0.9662   hit
 0.2130    10    0.2125   -0.0005
    1.0032   0.9787   0.9706   hit
 0.2130    11    0.2125   -0.0005
    1.0027   0.9777   0.9694   hit
 0.2130    12    0.2125   -0.0005
    0.9963   0.9704   0.9646   hit
 0.3387    01    0.3375   -0.0012
    0.9637   0.9315   0.9214   hit
 0.3387    02    0.3375   -0.0012
    0.9689   0.9251   0.9172   hit
 0.3387    03    0.3375   -0.0012
    0.9616   0.9242   0.9154   hit
 0.3387    04    0.3375   -0.0012
    0.9760   0.9243   0.9151   hit
 0.3387    05    0.3375   -0.0012
    0.9668   0.9273   0.9205   hit
 0.3387    06    0.3375   -0.0012
    0.9694   0.9231   0.9154   hit
 0.3387    07    0.3375   -0.0012
    0.9628   0.9311   0.9214   hit
 0.3387    08    0.3375   -0.0012
    0.9558   0.9228   0.9146   hit
 0.3387    09    0.3375   -0.0012
    0.9620   0.9196   0.9104   hit
 0.3387    10    0.3375   -0.0012
    0.9614   0.9233   0.9157   hit
 0.3387    11    0.3375   -0.0012
    0.9473   0.9232   0.9165   hit
 0.3387    12    0.3375   -0.0012
    0.9547   0.9288   0.9172   hit
```

### A.2 Noise scale 0.20

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    1.0124   0.9245   0.9110   hit
 0.1250    02    0.1250   +0.0000
    0.9799   0.9376   0.9194   hit
 0.1250    03    0.1250   +0.0000
    0.9847   0.9233   0.9092   hit
 0.1250    04    0.1250   +0.0000
    1.0123   0.9177   0.9043   hit
 0.1250    05    0.1250   +0.0000
    1.0375   0.9422   0.9347   hit
 0.1250    06    0.1250   +0.0000
    1.0035   0.9204   0.9090   hit
 0.1250    07    0.1250   +0.0000
    1.0080   0.9245   0.9126   hit
 0.1250    08    0.1250   +0.0000
    1.0234   0.9361   0.9192   hit
 0.1250    09    0.1250   +0.0000
    1.0050   0.9228   0.9083   hit
 0.1250    10    0.1250   +0.0000
    1.0091   0.9352   0.9174   hit
 0.1250    11    0.1250   +0.0000
    1.0019   0.9279   0.9153   hit
 0.1250    12    0.1250   +0.0000
    0.9953   0.9185   0.9070   hit
 0.2130    01    0.2125   -0.0005
    0.9859   0.9172   0.9055   hit
 0.2130    02    0.2125   -0.0005
    0.9933   0.9345   0.9215   hit
 0.2130    03    0.2125   -0.0005
    1.0070   0.9372   0.9281   hit
 0.2130    04    0.2125   -0.0005
    1.0242   0.9164   0.9069   hit
 0.2130    05    0.2125   -0.0005
    1.0188   0.9262   0.9141   hit
 0.2130    06    0.2125   -0.0005
    1.0320   0.9350   0.9253   hit
 0.2130    07    0.2125   -0.0005
    0.9311   0.8907   0.8798   hit
 0.2130    08    0.2125   -0.0005
    0.9718   0.9178   0.9105   hit
 0.2130    09    0.2125   -0.0005
    1.0113   0.9135   0.8994   hit
 0.2130    10    0.2125   -0.0005
    1.0295   0.9137   0.9015   hit
 0.2130    11    0.2125   -0.0005
    1.0306   0.9196   0.9089   hit
 0.2130    12    0.2125   -0.0005
    1.0233   0.9173   0.9092   hit
 0.3387    01    0.3375   -0.0012
    1.0037   0.8930   0.8839   hit
 0.3387    02    0.3400   +0.0013
    0.9665   0.8484   0.8385   hit
 0.3387    03    0.3400   +0.0013
    0.9679   0.8776   0.8647   hit
 0.3387    04    0.3375   -0.0012
    0.9941   0.8894   0.8745   hit
 0.3387    05    0.3375   -0.0012
    1.0135   0.8697   0.8574   hit
 0.3387    06    0.3375   -0.0012
    0.9254   0.8502   0.8282   hit
 0.3387    07    0.3375   -0.0012
    0.9770   0.8947   0.8832   hit
 0.3387    08    0.3400   +0.0013
    0.9503   0.8569   0.8400   hit
 0.3387    09    0.3375   -0.0012
    0.9527   0.8679   0.8560   hit
 0.3387    10    0.3375   -0.0012
    0.9537   0.8624   0.8461   hit
 0.3387    11    0.3375   -0.0012
    0.9746   0.8856   0.8779   hit
 0.3387    12    0.3400   +0.0013
    0.9913   0.8710   0.8554   hit
```

### A.3 Noise scale 0.38

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9799   0.8175   0.7960   hit
 0.1250    02    0.1250   +0.0000
    1.0482   0.7869   0.7696   hit
 0.1250    03    0.1250   +0.0000
    0.9593   0.8070   0.7908   hit
 0.1250    04    0.1250   +0.0000
    1.0094   0.7768   0.7525   hit
 0.1250    05    0.1250   +0.0000
    0.9434   0.7588   0.7350   hit
 0.1250    06    0.1250   +0.0000
    0.9780   0.7881   0.7645   hit
 0.1250    07    0.1250   +0.0000
    0.9706   0.7660   0.7336   hit
 0.1250    08    0.1250   +0.0000
    1.0405   0.7816   0.7571   hit
 0.1250    09    0.1250   +0.0000
    1.0255   0.7855   0.7608   hit
 0.1250    10    0.1250   +0.0000
    0.9860   0.7856   0.7592   hit
 0.1250    11    0.1250   +0.0000
    0.9905   0.8139   0.8004   hit
 0.1250    12    0.1250   +0.0000
    0.9657   0.7607   0.7298   hit
 0.2130    01    0.2125   -0.0005
    0.9306   0.7479   0.7235   hit
 0.2130    02    0.2125   -0.0005
    1.0146   0.7637   0.7320   hit
 0.2130    03    0.2125   -0.0005
    1.0351   0.7980   0.7766   hit
 0.2130    04    0.2125   -0.0005
    1.0759   0.8220   0.8057   hit
 0.2130    05    0.2125   -0.0005
    0.9195   0.7895   0.7745   hit
 0.2130    06    0.2125   -0.0005
    0.9407   0.7330   0.7064   hit
 0.2130    07    0.2125   -0.0005
    0.9835   0.7837   0.7634   hit
 0.2130    08    0.2125   -0.0005
    0.9921   0.7795   0.7498   hit
 0.2130    09    0.2125   -0.0005
    0.8890   0.7616   0.7345   hit
 0.2130    10    0.2125   -0.0005
    1.0769   0.7673   0.7477   hit
 0.2130    11    0.2125   -0.0005
    1.0178   0.7805   0.7557   hit
 0.2130    12    0.2125   -0.0005
    1.0395   0.7888   0.7605   hit
 0.3387    01    0.3375   -0.0012
    0.9651   0.7544   0.7222   hit
 0.3387    02    0.3375   -0.0012
    0.9781   0.7549   0.7346   hit
 0.3387    03    0.3375   -0.0012
    0.9734   0.7195   0.6953   hit
 0.3387    04    0.3400   +0.0013
    0.9673   0.7700   0.7403   hit
 0.3387    05    0.3400   +0.0013
    0.9929   0.7459   0.7206   hit
 0.3387    06    0.3375   -0.0012
    0.9912   0.7152   0.6909   hit
 0.3387    07    0.3375   -0.0012
    0.9649   0.7469   0.7255   hit
 0.3387    08    0.3375   -0.0012
    0.9017   0.7438   0.7276   hit
 0.3387    09    0.3375   -0.0012
    0.9096   0.6861   0.6475   hit
 0.3387    10    0.3375   -0.0012
    0.9518   0.7282   0.7042   hit
 0.3387    11    0.3400   +0.0013
    0.8721   0.7315   0.7095   hit
 0.3387    12    0.3375   -0.0012
    1.0218   0.7523   0.7316   hit
```

### A.4 Noise scale 0.60

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.8860   0.5628   0.5125   hit
 0.1250    02    0.1250   +0.0000
    1.1395   0.6826   0.6563   hit
 0.1250    03    0.1250   +0.0000
    1.0633   0.6268   0.5936   hit
 0.1250    04    0.1250   +0.0000
    1.0837   0.6132   0.5625   hit
 0.1250    05    0.1250   +0.0000
    1.0877   0.6412   0.6107   hit
 0.1250    06    0.1250   +0.0000
    0.8726   0.5580   0.4993   hit
 0.1250    07    0.1250   +0.0000
    1.0129   0.6233   0.5895   hit
 0.1250    08    0.1250   +0.0000
    1.1000   0.6818   0.6526   hit
 0.1250    09    0.1250   +0.0000
    0.9308   0.6029   0.5693   hit
 0.1250    10    0.1250   +0.0000
    0.9714   0.5940   0.5533   hit
 0.1250    11    0.1250   +0.0000
    0.9362   0.5236   0.4823   hit
 0.1250    12    0.1250   +0.0000
    1.0037   0.6216   0.5883   hit
 0.2130    01    0.2125   -0.0005
    1.2114   0.6636   0.6292   hit
 0.2130    02    0.2125   -0.0005
    0.9983   0.5282   0.4809   hit
 0.2130    03    0.2125   -0.0005
    1.1149   0.6374   0.6064   hit
 0.2130    04    0.2125   -0.0005
    1.0138   0.5910   0.5364   hit
 0.2130    05    0.2125   -0.0005
    1.0284   0.5926   0.5402   hit
 0.2130    06    0.2125   -0.0005
    1.0494   0.6120   0.5710   hit
 0.2130    07    0.2125   -0.0005
    1.0263   0.6072   0.5666   hit
 0.2130    08    0.2125   -0.0005
    1.0528   0.5787   0.5339   hit
 0.2130    09    0.2125   -0.0005
    0.8854   0.4731   0.4354   hit
 0.2130    10    0.2125   -0.0005
    1.0643   0.6327   0.6071   hit
 0.2130    11    0.2125   -0.0005
    1.0236   0.5656   0.5234   hit
 0.2130    12    0.2125   -0.0005
    1.0355   0.6151   0.5826   hit
 0.3387    01    0.3400   +0.0013
    1.0119   0.6479   0.6261   hit
 0.3387    02    0.3375   -0.0012
    0.9832   0.6155   0.5783   hit
 0.3387    03    0.3400   +0.0013
    1.1014   0.5888   0.5468   hit
 0.3387    04    0.3375   -0.0012
    0.8474   0.4943   0.4626   hit
 0.3387    05    0.3375   -0.0012
    0.8678   0.4862   0.4348   hit
 0.3387    06    0.3375   -0.0012
    1.0315   0.5933   0.5329   hit
 0.3387    07    0.3375   -0.0012
    0.9161   0.5518   0.5134   hit
 0.3387    08    0.3375   -0.0012
    1.0933   0.5788   0.5290   hit
 0.3387    09    0.3375   -0.0012
    0.9521   0.6105   0.5718   hit
 0.3387    10    0.3375   -0.0012
    1.0384   0.5806   0.5419   hit
 0.3387    11    0.3375   -0.0012
    0.9049   0.5300   0.4840   hit
 0.3387    12    0.3400   +0.0013
    0.8754   0.4523   0.3718   hit
```

## Appendix B. Jittered daily

Keep every day and perturb its timestamp with the 11-day sinusoid. The fit uses 120 retained observations.

### B.1 Noise scale 0.08

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9801   0.9883   0.9787   hit
 0.1250    02    0.1250   +0.0000
    0.9960   0.9890   0.9806   hit
 0.1250    03    0.1250   +0.0000
    1.0002   0.9855   0.9772   hit
 0.1250    04    0.1250   +0.0000
    0.9981   0.9900   0.9801   hit
 0.1250    05    0.1250   +0.0000
    1.0110   0.9876   0.9747   hit
 0.1250    06    0.1250   +0.0000
    0.9882   0.9879   0.9797   hit
 0.1250    07    0.1250   +0.0000
    1.0070   0.9876   0.9802   hit
 0.1250    08    0.1250   +0.0000
    0.9786   0.9857   0.9757   hit
 0.1250    09    0.1250   +0.0000
    1.0009   0.9885   0.9801   hit
 0.1250    10    0.1250   +0.0000
    0.9921   0.9887   0.9793   hit
 0.1250    11    0.1250   +0.0000
    0.9892   0.9885   0.9778   hit
 0.1250    12    0.1250   +0.0000
    0.9910   0.9883   0.9801   hit
 0.2130    01    0.2125   -0.0005
    0.9944   0.9773   0.9657   hit
 0.2130    02    0.2125   -0.0005
    0.9714   0.9761   0.9647   hit
 0.2130    03    0.2125   -0.0005
    0.9960   0.9775   0.9682   hit
 0.2130    04    0.2125   -0.0005
    0.9840   0.9721   0.9628   hit
 0.2130    05    0.2125   -0.0005
    0.9947   0.9798   0.9693   hit
 0.2130    06    0.2125   -0.0005
    1.0059   0.9753   0.9663   hit
 0.2130    07    0.2125   -0.0005
    0.9950   0.9802   0.9723   hit
 0.2130    08    0.2125   -0.0005
    1.0187   0.9746   0.9672   hit
 0.2130    09    0.2125   -0.0005
    1.0029   0.9754   0.9660   hit
 0.2130    10    0.2125   -0.0005
    1.0029   0.9785   0.9703   hit
 0.2130    11    0.2125   -0.0005
    1.0024   0.9778   0.9694   hit
 0.2130    12    0.2125   -0.0005
    0.9979   0.9702   0.9634   hit
 0.3387    01    0.3375   -0.0012
    0.9633   0.9332   0.9191   hit
 0.3387    02    0.3375   -0.0012
    0.9682   0.9251   0.9118   hit
 0.3387    03    0.3375   -0.0012
    0.9618   0.9234   0.9059   hit
 0.3387    04    0.3375   -0.0012
    0.9791   0.9269   0.9113   hit
 0.3387    05    0.3375   -0.0012
    0.9644   0.9291   0.9197   hit
 0.3387    06    0.3375   -0.0012
    0.9671   0.9233   0.9115   hit
 0.3387    07    0.3375   -0.0012
    0.9631   0.9314   0.9207   hit
 0.3387    08    0.3400   +0.0013
    0.9526   0.9202   0.9067   hit
 0.3387    09    0.3375   -0.0012
    0.9540   0.9195   0.9020   hit
 0.3387    10    0.3375   -0.0012
    0.9664   0.9229   0.9075   hit
 0.3387    11    0.3375   -0.0012
    0.9463   0.9213   0.9065   hit
 0.3387    12    0.3375   -0.0012
    0.9523   0.9286   0.9175   hit
```

### B.2 Noise scale 0.20

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    1.0133   0.9246   0.9102   hit
 0.1250    02    0.1250   +0.0000
    0.9822   0.9377   0.9199   hit
 0.1250    03    0.1250   +0.0000
    0.9850   0.9230   0.9076   hit
 0.1250    04    0.1250   +0.0000
    1.0125   0.9177   0.9036   hit
 0.1250    05    0.1250   +0.0000
    1.0356   0.9419   0.9347   hit
 0.1250    06    0.1250   +0.0000
    1.0033   0.9203   0.9089   hit
 0.1250    07    0.1250   +0.0000
    1.0096   0.9247   0.9140   hit
 0.1250    08    0.1250   +0.0000
    1.0208   0.9357   0.9187   hit
 0.1250    09    0.1250   +0.0000
    1.0004   0.9219   0.9063   hit
 0.1250    10    0.1250   +0.0000
    1.0095   0.9353   0.9183   hit
 0.1250    11    0.1250   +0.0000
    1.0000   0.9277   0.9137   hit
 0.1250    12    0.1250   +0.0000
    0.9991   0.9193   0.9080   hit
 0.2130    01    0.2125   -0.0005
    0.9831   0.9179   0.9060   hit
 0.2130    02    0.2125   -0.0005
    0.9920   0.9336   0.9207   hit
 0.2130    03    0.2125   -0.0005
    1.0016   0.9363   0.9261   hit
 0.2130    04    0.2125   -0.0005
    1.0157   0.9150   0.9032   hit
 0.2130    05    0.2125   -0.0005
    1.0265   0.9275   0.9120   hit
 0.2130    06    0.2125   -0.0005
    1.0233   0.9335   0.9203   hit
 0.2130    07    0.2125   -0.0005
    0.9269   0.8914   0.8794   hit
 0.2130    08    0.2125   -0.0005
    0.9718   0.9160   0.9055   hit
 0.2130    09    0.2125   -0.0005
    1.0201   0.9134   0.8994   hit
 0.2130    10    0.2125   -0.0005
    1.0367   0.9158   0.9007   hit
 0.2130    11    0.2125   -0.0005
    1.0271   0.9191   0.9090   hit
 0.2130    12    0.2125   -0.0005
    1.0168   0.9164   0.9075   hit
 0.3387    01    0.3375   -0.0012
    0.9899   0.8871   0.8726   hit
 0.3387    02    0.3375   -0.0012
    0.9621   0.8499   0.8287   hit
 0.3387    03    0.3375   -0.0012
    0.9692   0.8709   0.8542   hit
 0.3387    04    0.3375   -0.0012
    0.9939   0.8896   0.8766   hit
 0.3387    05    0.3375   -0.0012
    1.0346   0.8735   0.8593   hit
 0.3387    06    0.3375   -0.0012
    0.9210   0.8521   0.8309   hit
 0.3387    07    0.3375   -0.0012
    0.9589   0.8883   0.8735   hit
 0.3387    08    0.3375   -0.0012
    0.9547   0.8556   0.8352   hit
 0.3387    09    0.3400   +0.0013
    0.9556   0.8727   0.8498   hit
 0.3387    10    0.3375   -0.0012
    0.9631   0.8716   0.8542   hit
 0.3387    11    0.3375   -0.0012
    0.9658   0.8855   0.8739   hit
 0.3387    12    0.3400   +0.0013
    0.9901   0.8687   0.8505   hit
```

### B.3 Noise scale 0.38

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9727   0.8155   0.7929   hit
 0.1250    02    0.1250   +0.0000
    1.0514   0.7884   0.7701   hit
 0.1250    03    0.1250   +0.0000
    0.9601   0.8075   0.7891   hit
 0.1250    04    0.1250   +0.0000
    1.0166   0.7792   0.7544   hit
 0.1250    05    0.1250   +0.0000
    0.9346   0.7559   0.7340   hit
 0.1250    06    0.1250   +0.0000
    0.9760   0.7877   0.7651   hit
 0.1250    07    0.1250   +0.0000
    0.9731   0.7667   0.7324   hit
 0.1250    08    0.1250   +0.0000
    1.0430   0.7822   0.7558   hit
 0.1250    09    0.1250   +0.0000
    1.0259   0.7855   0.7595   hit
 0.1250    10    0.1250   +0.0000
    0.9856   0.7855   0.7590   hit
 0.1250    11    0.1250   +0.0000
    0.9921   0.8147   0.7950   hit
 0.1250    12    0.1250   +0.0000
    0.9732   0.7632   0.7324   hit
 0.2130    01    0.2125   -0.0005
    0.9338   0.7487   0.7230   hit
 0.2130    02    0.2125   -0.0005
    1.0007   0.7591   0.7259   hit
 0.2130    03    0.2125   -0.0005
    1.0403   0.7989   0.7856   hit
 0.2130    04    0.2125   -0.0005
    1.0880   0.8253   0.8101   hit
 0.2130    05    0.2125   -0.0005
    0.9222   0.7913   0.7791   hit
 0.2130    06    0.2125   -0.0005
    0.9437   0.7338   0.7091   hit
 0.2130    07    0.2125   -0.0005
    0.9775   0.7812   0.7636   hit
 0.2130    08    0.2125   -0.0005
    0.9802   0.7724   0.7406   hit
 0.2130    09    0.2125   -0.0005
    0.8767   0.7585   0.7324   hit
 0.2130    10    0.2125   -0.0005
    1.0804   0.7697   0.7482   hit
 0.2130    11    0.2125   -0.0005
    1.0062   0.7762   0.7495   hit
 0.2130    12    0.2125   -0.0005
    1.0254   0.7843   0.7536   hit
 0.3387    01    0.3375   -0.0012
    0.9500   0.7473   0.7158   hit
 0.3387    02    0.3375   -0.0012
    0.9662   0.7506   0.7311   hit
 0.3387    03    0.3375   -0.0012
    0.9637   0.7116   0.6790   hit
 0.3387    04    0.3400   +0.0013
    0.9697   0.7704   0.7424   hit
 0.3387    05    0.3400   +0.0013
    0.9891   0.7493   0.7230   hit
 0.3387    06    0.3375   -0.0012
    0.9815   0.7152   0.6914   hit
 0.3387    07    0.3375   -0.0012
    0.9699   0.7470   0.7202   hit
 0.3387    08    0.3375   -0.0012
    0.9094   0.7490   0.7263   hit
 0.3387    09    0.3375   -0.0012
    0.9367   0.6907   0.6546   hit
 0.3387    10    0.3375   -0.0012
    0.9490   0.7326   0.7103   hit
 0.3387    11    0.3375   -0.0012
    0.8741   0.7331   0.7062   hit
 0.3387    12    0.3375   -0.0012
    1.0412   0.7613   0.7283   hit
```

### B.4 Noise scale 0.60

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.8792   0.5595   0.5081   hit
 0.1250    02    0.1250   +0.0000
    1.1487   0.6869   0.6647   hit
 0.1250    03    0.1250   +0.0000
    1.0571   0.6232   0.5903   hit
 0.1250    04    0.1250   +0.0000
    1.0895   0.6158   0.5719   hit
 0.1250    05    0.1250   +0.0000
    1.0938   0.6445   0.6131   hit
 0.1250    06    0.1250   +0.0000
    0.8721   0.5562   0.4961   hit
 0.1250    07    0.1250   +0.0000
    1.0170   0.6249   0.5898   hit
 0.1250    08    0.1250   +0.0000
    1.0962   0.6797   0.6510   hit
 0.1250    09    0.1250   +0.0000
    0.9440   0.6086   0.5746   hit
 0.1250    10    0.1250   +0.0000
    0.9679   0.5930   0.5532   hit
 0.1250    11    0.1250   +0.0000
    0.9537   0.5317   0.4860   hit
 0.1250    12    0.1250   +0.0000
    1.0126   0.6244   0.5896   hit
 0.2130    01    0.2125   -0.0005
    1.2051   0.6604   0.6229   hit
 0.2130    02    0.2125   -0.0005
    0.9811   0.5203   0.4599   hit
 0.2130    03    0.2125   -0.0005
    1.1192   0.6400   0.6109   hit
 0.2130    04    0.2125   -0.0005
    1.0233   0.5958   0.5404   hit
 0.2130    05    0.2125   -0.0005
    1.0351   0.5945   0.5392   hit
 0.2130    06    0.2125   -0.0005
    1.0569   0.6155   0.5749   hit
 0.2130    07    0.2125   -0.0005
    1.0329   0.6091   0.5687   hit
 0.2130    08    0.2125   -0.0005
    1.0624   0.5824   0.5387   hit
 0.2130    09    0.2125   -0.0005
    0.8733   0.4679   0.4123   hit
 0.2130    10    0.2125   -0.0005
    1.0481   0.6242   0.5973   hit
 0.2130    11    0.2125   -0.0005
    1.0288   0.5688   0.5277   hit
 0.2130    12    0.2125   -0.0005
    1.0300   0.6123   0.5790   hit
 0.3387    01    0.3400   +0.0013
    0.9460   0.6180   0.5841   hit
 0.3387    02    0.3375   -0.0012
    0.9745   0.6125   0.5747   hit
 0.3387    03    0.3400   +0.0013
    1.0823   0.5859   0.5423   hit
 0.3387    04    0.3375   -0.0012
    0.8533   0.4960   0.4565   hit
 0.3387    05    0.3375   -0.0012
    0.8498   0.4788   0.4269   hit
 0.3387    06    0.3375   -0.0012
    1.0294   0.5911   0.5359   hit
 0.3387    07    0.3375   -0.0012
    0.9045   0.5458   0.5074   hit
 0.3387    08    0.3375   -0.0012
    1.0845   0.5680   0.5177   hit
 0.3387    09    0.3375   -0.0012
    0.9784   0.6169   0.5809   hit
 0.3387    10    0.3375   -0.0012
    1.0075   0.5654   0.5172   hit
 0.3387    11    0.3375   -0.0012
    0.8799   0.5200   0.4744   hit
 0.3387    12    0.3400   +0.0013
    0.9283   0.4768   0.4132   hit
```

## Appendix C. 24-day outage

Omit days 40 through 63 and retain both ends. The fit uses 96 retained observations.

### C.1 Noise scale 0.08

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9831   0.9877   0.9648   hit
 0.1250    02    0.1250   +0.0000
    0.9979   0.9895   0.9560   hit
 0.1250    03    0.1250   +0.0000
    1.0048   0.9846   0.9570   hit
 0.1250    04    0.1250   +0.0000
    0.9853   0.9897   0.9594   hit
 0.1250    05    0.1250   +0.0000
    1.0068   0.9866   0.9514   hit
 0.1250    06    0.1250   +0.0000
    0.9823   0.9871   0.9633   hit
 0.1250    07    0.1250   +0.0000
    1.0017   0.9889   0.9641   hit
 0.1250    08    0.1250   +0.0000
    0.9759   0.9843   0.9504   hit
 0.1250    09    0.1250   +0.0000
    1.0091   0.9882   0.9651   hit
 0.1250    10    0.1250   +0.0000
    0.9954   0.9884   0.9600   hit
 0.1250    11    0.1250   +0.0000
    0.9894   0.9882   0.9552   hit
 0.1250    12    0.1250   +0.0000
    0.9910   0.9880   0.9563   hit
 0.2130    01    0.2125   -0.0005
    0.9919   0.9760   0.9469   hit
 0.2130    02    0.2125   -0.0005
    0.9790   0.9734   0.9434   hit
 0.2130    03    0.2125   -0.0005
    0.9992   0.9758   0.9460   hit
 0.2130    04    0.2125   -0.0005
    0.9830   0.9686   0.9447   hit
 0.2130    05    0.2125   -0.0005
    0.9925   0.9783   0.9495   hit
 0.2130    06    0.2125   -0.0005
    1.0116   0.9721   0.9476   hit
 0.2130    07    0.2125   -0.0005
    0.9952   0.9806   0.9561   hit
 0.2130    08    0.2125   -0.0005
    1.0318   0.9736   0.9485   hit
 0.2130    09    0.2125   -0.0005
    1.0162   0.9748   0.9472   hit
 0.2130    10    0.2125   -0.0005
    1.0043   0.9761   0.9525   hit
 0.2130    11    0.2125   -0.0005
    0.9909   0.9757   0.9482   hit
 0.2130    12    0.2125   -0.0005
    0.9992   0.9675   0.9461   hit
 0.3387    01    0.3375   -0.0012
    0.9516   0.9168   0.8881   hit
 0.3387    02    0.3375   -0.0012
    0.9586   0.9092   0.8854   hit
 0.3387    03    0.3375   -0.0012
    0.9560   0.9105   0.8832   hit
 0.3387    04    0.3375   -0.0012
    0.9828   0.9124   0.8850   hit
 0.3387    05    0.3375   -0.0012
    0.9608   0.9139   0.8903   hit
 0.3387    06    0.3375   -0.0012
    0.9721   0.9097   0.8850   hit
 0.3387    07    0.3375   -0.0012
    0.9541   0.9166   0.8941   hit
 0.3387    08    0.3375   -0.0012
    0.9421   0.9063   0.8841   hit
 0.3387    09    0.3375   -0.0012
    0.9584   0.9053   0.8816   hit
 0.3387    10    0.3375   -0.0012
    0.9626   0.9086   0.8793   hit
 0.3387    11    0.3375   -0.0012
    0.9513   0.9106   0.8861   hit
 0.3387    12    0.3375   -0.0012
    0.9466   0.9173   0.8881   hit
```

### C.2 Noise scale 0.20

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9953   0.9183   0.8878   hit
 0.1250    02    0.1250   +0.0000
    0.9829   0.9384   0.9082   hit
 0.1250    03    0.1250   +0.0000
    0.9726   0.9242   0.8952   hit
 0.1250    04    0.1250   +0.0000
    1.0069   0.9233   0.8835   hit
 0.1250    05    0.1250   +0.0000
    1.0430   0.9425   0.9187   hit
 0.1250    06    0.1250   +0.0000
    0.9897   0.9243   0.9046   hit
 0.1250    07    0.1250   +0.0000
    0.9950   0.9246   0.8793   hit
 0.1250    08    0.1250   +0.0000
    1.0213   0.9289   0.8969   hit
 0.1250    09    0.1250   +0.0000
    1.0134   0.9225   0.8948   hit
 0.1250    10    0.1250   +0.0000
    1.0026   0.9363   0.8974   hit
 0.1250    11    0.1250   +0.0000
    1.0076   0.9323   0.9027   hit
 0.1250    12    0.1250   +0.0000
    0.9785   0.9168   0.8716   hit
 0.2130    01    0.2125   -0.0005
    1.0115   0.9146   0.8901   hit
 0.2130    02    0.2125   -0.0005
    0.9973   0.9345   0.9005   hit
 0.2130    03    0.2125   -0.0005
    1.0104   0.9338   0.9107   hit
 0.2130    04    0.2125   -0.0005
    0.9983   0.9129   0.8800   hit
 0.2130    05    0.2125   -0.0005
    1.0182   0.9244   0.8914   hit
 0.2130    06    0.2125   -0.0005
    1.0262   0.9351   0.9032   hit
 0.2130    07    0.2125   -0.0005
    0.9174   0.8904   0.8632   hit
 0.2130    08    0.2125   -0.0005
    0.9735   0.9170   0.8928   hit
 0.2130    09    0.2125   -0.0005
    1.0017   0.9049   0.8872   hit
 0.2130    10    0.2125   -0.0005
    1.0451   0.9131   0.8844   hit
 0.2130    11    0.2125   -0.0005
    1.0370   0.9164   0.8873   hit
 0.2130    12    0.2125   -0.0005
    1.0410   0.9286   0.9057   hit
 0.3387    01    0.3375   -0.0012
    0.9793   0.8788   0.8491   hit
 0.3387    02    0.3375   -0.0012
    0.9622   0.8334   0.8024   hit
 0.3387    03    0.3400   +0.0013
    0.9533   0.8678   0.8384   hit
 0.3387    04    0.3375   -0.0012
    0.9972   0.8775   0.8423   hit
 0.3387    05    0.3375   -0.0012
    0.9894   0.8564   0.8321   hit
 0.3387    06    0.3375   -0.0012
    0.9338   0.8374   0.8022   hit
 0.3387    07    0.3375   -0.0012
    0.9725   0.8842   0.8468   hit
 0.3387    08    0.3400   +0.0013
    0.9429   0.8373   0.8174   hit
 0.3387    09    0.3375   -0.0012
    0.9516   0.8554   0.8353   hit
 0.3387    10    0.3375   -0.0012
    0.9657   0.8530   0.8133   hit
 0.3387    11    0.3375   -0.0012
    0.9652   0.8838   0.8567   hit
 0.3387    12    0.3400   +0.0013
    0.9785   0.8597   0.8256   hit
```

### C.3 Noise scale 0.38

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9661   0.8325   0.8021   hit
 0.1250    02    0.1250   +0.0000
    1.0328   0.8016   0.7639   hit
 0.1250    03    0.1250   +0.0000
    0.9408   0.8053   0.7514   hit
 0.1250    04    0.1250   +0.0000
    1.0106   0.7564   0.7000   hit
 0.1250    05    0.1250   +0.0000
    0.9383   0.7809   0.7594   hit
 0.1250    06    0.1250   +0.0000
    1.0137   0.7999   0.7648   hit
 0.1250    07    0.1250   +0.0000
    0.9599   0.7648   0.7297   hit
 0.1250    08    0.1250   +0.0000
    1.0461   0.7893   0.7520   hit
 0.1250    09    0.1250   +0.0000
    1.0296   0.7890   0.7561   hit
 0.1250    10    0.1250   +0.0000
    0.9662   0.7696   0.7129   hit
 0.1250    11    0.1250   +0.0000
    0.9790   0.8048   0.7668   hit
 0.1250    12    0.1250   +0.0000
    0.9509   0.7717   0.7384   hit
 0.2130    01    0.2125   -0.0005
    0.9416   0.7494   0.7239   hit
 0.2130    02    0.2125   -0.0005
    1.0428   0.7939   0.7374   hit
 0.2130    03    0.2125   -0.0005
    1.0338   0.8011   0.7718   hit
 0.2130    04    0.2125   -0.0005
    1.0470   0.8224   0.7623   hit
 0.2130    05    0.2125   -0.0005
    0.9354   0.7929   0.7540   hit
 0.2130    06    0.2125   -0.0005
    0.9332   0.7404   0.7033   hit
 0.2130    07    0.2125   -0.0005
    0.9393   0.7514   0.7154   hit
 0.2130    08    0.2125   -0.0005
    0.9736   0.7597   0.7299   hit
 0.2130    09    0.2125   -0.0005
    0.8410   0.7514   0.7043   hit
 0.2130    10    0.2125   -0.0005
    1.0738   0.7616   0.7197   hit
 0.2130    11    0.2125   -0.0005
    1.0265   0.7716   0.7376   hit
 0.2130    12    0.2125   -0.0005
    1.0458   0.8146   0.7301   hit
 0.3387    01    0.3375   -0.0012
    0.9748   0.7540   0.7087   hit
 0.3387    02    0.3375   -0.0012
    0.9747   0.7532   0.7003   hit
 0.3387    03    0.3375   -0.0012
    0.9505   0.7174   0.6860   hit
 0.3387    04    0.3400   +0.0013
    0.9273   0.7400   0.6852   hit
 0.3387    05    0.3400   +0.0013
    0.9949   0.7459   0.7177   hit
 0.3387    06    0.3375   -0.0012
    1.0071   0.7232   0.6837   hit
 0.3387    07    0.3375   -0.0012
    1.0017   0.7546   0.7039   hit
 0.3387    08    0.3375   -0.0012
    0.9104   0.7448   0.7109   hit
 0.3387    09    0.3375   -0.0012
    0.9036   0.6889   0.6431   hit
 0.3387    10    0.3375   -0.0012
    0.9579   0.7347   0.7001   hit
 0.3387    11    0.3400   +0.0013
    0.8625   0.7360   0.6988   hit
 0.3387    12    0.3375   -0.0012
    1.0424   0.7652   0.7311   hit
```

### C.4 Noise scale 0.60

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.8882   0.5409   0.4526   hit
 0.1250    02    0.1250   +0.0000
    1.1112   0.7151   0.6836   hit
 0.1250    03    0.1250   +0.0000
    1.0452   0.5984   0.5420   hit
 0.1250    04    0.1250   +0.0000
    1.0761   0.6150   0.5666   hit
 0.1250    05    0.1250   +0.0000
    1.1052   0.6705   0.6113   hit
 0.1250    06    0.1250   +0.0000
    0.9114   0.5554   0.4976   hit
 0.1250    07    0.1250   +0.0000
    1.0658   0.6396   0.5989   hit
 0.1250    08    0.1250   +0.0000
    1.0293   0.6391   0.5922   hit
 0.1250    09    0.1250   +0.0000
    0.9369   0.5967   0.5314   hit
 0.1250    10    0.1250   +0.0000
    0.9597   0.5908   0.5398   hit
 0.1250    11    0.1250   +0.0000
    1.0163   0.5984   0.5573   hit
 0.1250    12    0.1250   +0.0000
    0.9786   0.5873   0.5312   hit
 0.2130    01    0.2125   -0.0005
    1.2227   0.6725   0.6161   hit
 0.2130    02    0.2125   -0.0005
    1.0622   0.5462   0.4935   hit
 0.2130    03    0.2125   -0.0005
    1.1404   0.6483   0.6039   hit
 0.2130    04    0.2125   -0.0005
    0.9542   0.5888   0.5341   hit
 0.2130    05    0.2125   -0.0005
    1.0316   0.5927   0.5362   hit
 0.2130    06    0.2125   -0.0005
    1.0776   0.6302   0.5703   hit
 0.2130    07    0.2125   -0.0005
    1.0337   0.5858   0.5396   hit
 0.2130    08    0.2150   +0.0020
    1.1052   0.5888   0.5334   hit
 0.2130    09    0.2125   -0.0005
    0.8736   0.4915   0.4379   hit
 0.2130    10    0.2125   -0.0005
    1.1228   0.6592   0.6133   hit
 0.2130    11    0.2125   -0.0005
    0.9451   0.5397   0.4804   hit
 0.2130    12    0.2125   -0.0005
    1.0747   0.6681   0.6245   hit
 0.3387    01    0.3400   +0.0013
    0.9409   0.5961   0.5510   hit
 0.3387    02    0.3375   -0.0012
    0.9795   0.6063   0.5540   hit
 0.3387    03    0.3400   +0.0013
    1.0954   0.5993   0.5498   hit
 0.3387    04    0.3375   -0.0012
    0.7931   0.4759   0.4249   hit
 0.3387    05    0.3375   -0.0012
    0.8869   0.5316   0.4778   hit
 0.3387    06    0.3375   -0.0012
    0.9440   0.5274   0.4637   hit
 0.3387    07    0.3375   -0.0012
    0.8879   0.5244   0.4500   hit
 0.3387    08    0.3375   -0.0012
    1.0602   0.5504   0.5056   hit
 0.3387    09    0.3375   -0.0012
    0.9773   0.6098   0.5650   hit
 0.3387    10    0.3375   -0.0012
    0.9748   0.5744   0.4805   hit
 0.3387    11    0.3375   -0.0012
    0.8990   0.5321   0.4728   hit
 0.3387    12    0.3400   +0.0013
    0.8833   0.4613   0.3621   hit
```

## Appendix D. Five of seven

Omit offsets 5 and 6 in each seven-day cycle. The fit uses 86 retained observations.

### D.1 Noise scale 0.08

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9846   0.9878   0.8742   hit
 0.1250    02    0.1250   +0.0000
    0.9952   0.9904   0.8659   hit
 0.1250    03    0.1250   +0.0000
    1.0070   0.9844   0.8671   hit
 0.1250    04    0.1250   +0.0000
    0.9953   0.9907   0.8645   hit
 0.1250    05    0.1250   +0.0000
    1.0027   0.9861   0.8728   hit
 0.1250    06    0.1250   +0.0000
    0.9958   0.9869   0.8592   hit
 0.1250    07    0.1250   +0.0000
    1.0034   0.9881   0.8785   hit
 0.1250    08    0.1250   +0.0000
    0.9800   0.9861   0.8692   hit
 0.1250    09    0.1250   +0.0000
    0.9920   0.9883   0.8446   hit
 0.1250    10    0.1250   +0.0000
    1.0015   0.9889   0.8569   hit
 0.1250    11    0.1250   +0.0000
    0.9753   0.9881   0.8619   hit
 0.1250    12    0.1250   +0.0000
    0.9890   0.9890   0.8594   hit
 0.2130    01    0.2125   -0.0005
    0.9869   0.9763   0.6759   hit
 0.2130    02    0.2125   -0.0005
    0.9794   0.9784   0.7893   hit
 0.2130    03    0.2125   -0.0005
    1.0085   0.9777   0.7560   hit
 0.2130    04    0.2125   -0.0005
    0.9776   0.9770   0.8048   hit
 0.2130    05    0.2125   -0.0005
    0.9868   0.9771   0.5683   hit
 0.2130    06    0.2125   -0.0005
    1.0119   0.9746   0.4630   hit
 0.2130    07    0.2125   -0.0005
    1.0028   0.9804   0.6568   hit
 0.2130    08    0.2125   -0.0005
    1.0332   0.9770   0.7935   hit
 0.2130    09    0.2125   -0.0005
    1.0119   0.9769   0.7628   hit
 0.2130    10    0.2125   -0.0005
    1.0149   0.9809   0.8133   hit
 0.2130    11    0.2125   -0.0005
    1.0092   0.9782   0.5717   hit
 0.2130    12    0.2125   -0.0005
    0.9860   0.9690   0.4667   hit
 0.3387    01    0.3375   -0.0012
    0.9628   0.9296   0.8038   hit
 0.3387    02    0.3400   +0.0013
    0.9791   0.9253   0.8000   hit
 0.3387    03    0.3375   -0.0012
    0.9720   0.9260   0.8014   hit
 0.3387    04    0.3375   -0.0012
    0.9751   0.9237   0.8029   hit
 0.3387    05    0.3375   -0.0012
    0.9633   0.9235   0.7902   hit
 0.3387    06    0.3375   -0.0012
    0.9603   0.9203   0.7926   hit
 0.3387    07    0.3375   -0.0012
    0.9536   0.9215   0.7971   hit
 0.3387    08    0.3375   -0.0012
    0.9582   0.9266   0.8096   hit
 0.3387    09    0.3375   -0.0012
    0.9766   0.9254   0.8164   hit
 0.3387    10    0.3375   -0.0012
    0.9581   0.9260   0.7922   hit
 0.3387    11    0.3375   -0.0012
    0.9380   0.9189   0.7872   hit
 0.3387    12    0.3375   -0.0012
    0.9524   0.9184   0.7940   hit
```

### D.2 Noise scale 0.20

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    1.0159   0.9225   0.7794   hit
 0.1250    02    0.1250   +0.0000
    0.9989   0.9425   0.8336   hit
 0.1250    03    0.1250   +0.0000
    0.9921   0.9291   0.8065   hit
 0.1250    04    0.1250   +0.0000
    1.0147   0.9194   0.7703   hit
 0.1250    05    0.1250   +0.0000
    1.0485   0.9378   0.8392   hit
 0.1250    06    0.1250   +0.0000
    0.9999   0.9206   0.8210   hit
 0.1250    07    0.1250   +0.0000
    1.0057   0.9273   0.8349   hit
 0.1250    08    0.1250   +0.0000
    0.9901   0.9290   0.8226   hit
 0.1250    09    0.1250   +0.0000
    0.9903   0.9177   0.7938   hit
 0.1250    10    0.1250   +0.0000
    1.0074   0.9310   0.8424   hit
 0.1250    11    0.1250   +0.0000
    1.0150   0.9304   0.8291   hit
 0.1250    12    0.1250   +0.0000
    0.9773   0.9197   0.8131   hit
 0.2130    01    0.2125   -0.0005
    0.9883   0.9187   0.6048   hit
 0.2130    02    0.2125   -0.0005
    0.9856   0.9326   0.7317   hit
 0.2130    03    0.2125   -0.0005
    1.0161   0.9424   0.7259   hit
 0.2130    04    0.2125   -0.0005
    1.0167   0.9102   0.6998   hit
 0.2130    05    0.2125   -0.0005
    0.9980   0.9141   0.5023   hit
 0.2130    06    0.2125   -0.0005
    1.0047   0.9366   0.4601   hit
 0.2130    07    0.2125   -0.0005
    0.9475   0.9059   0.6556   hit
 0.2130    08    0.2125   -0.0005
    0.9679   0.9178   0.7539   hit
 0.2130    09    0.2125   -0.0005
    1.0350   0.9187   0.7412   hit
 0.2130    10    0.2125   -0.0005
    1.0371   0.9183   0.7629   hit
 0.2130    11    0.2125   -0.0005
    1.0552   0.9256   0.4885   hit
 0.2130    12    0.2125   -0.0005
    0.9690   0.9052   0.4376   hit
 0.3387    01    0.3400   +0.0013
    0.9876   0.8893   0.7711   hit
 0.3387    02    0.3400   +0.0013
    0.9997   0.8717   0.7543   hit
 0.3387    03    0.3400   +0.0013
    0.9740   0.8851   0.7649   hit
 0.3387    04    0.3400   +0.0013
    1.0083   0.8933   0.7763   hit
 0.3387    05    0.3375   -0.0012
    1.0095   0.8594   0.7219   hit
 0.3387    06    0.3375   -0.0012
    0.8970   0.8397   0.7098   hit
 0.3387    07    0.3375   -0.0012
    0.9650   0.8885   0.7648   hit
 0.3387    08    0.3400   +0.0013
    0.9558   0.8626   0.7417   hit
 0.3387    09    0.3400   +0.0013
    0.9364   0.8770   0.7541   hit
 0.3387    10    0.3375   -0.0012
    0.9656   0.8587   0.7557   hit
 0.3387    11    0.3375   -0.0012
    0.9856   0.8799   0.7706   hit
 0.3387    12    0.3400   +0.0013
    0.9652   0.8584   0.7508   hit
```

### D.3 Noise scale 0.38

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9981   0.8223   0.7153   hit
 0.1250    02    0.1250   +0.0000
    1.0393   0.7884   0.6872   hit
 0.1250    03    0.1250   +0.0000
    1.0067   0.8310   0.6971   hit
 0.1250    04    0.1250   +0.0000
    0.9876   0.7611   0.6166   hit
 0.1250    05    0.1250   +0.0000
    0.9368   0.8140   0.7179   hit
 0.1250    06    0.1250   +0.0000
    0.9408   0.7791   0.6741   hit
 0.1250    07    0.1250   +0.0000
    1.0076   0.7768   0.6983   hit
 0.1250    08    0.1250   +0.0000
    1.0359   0.7863   0.6616   hit
 0.1250    09    0.1250   +0.0000
    1.0291   0.7925   0.7109   hit
 0.1250    10    0.1250   +0.0000
    1.0049   0.7894   0.6726   hit
 0.1250    11    0.1250   +0.0000
    0.9457   0.8055   0.6880   hit
 0.1250    12    0.1250   +0.0000
    0.9735   0.7674   0.6618   hit
 0.2130    01    0.2125   -0.0005
    0.9670   0.7360   0.4961   hit
 0.2130    02    0.2125   -0.0005
    0.9902   0.7667   0.6020   hit
 0.2130    03    0.2125   -0.0005
    1.0142   0.8067   0.6681   hit
 0.2130    04    0.2125   -0.0005
    1.0678   0.8360   0.6954   hit
 0.2130    05    0.2125   -0.0005
    0.9354   0.7983   0.3965   hit
 0.2130    06    0.2125   -0.0005
    0.9648   0.7423   0.2766   hit
 0.2130    07    0.2125   -0.0005
    0.9882   0.7689   0.5209   hit
 0.2130    08    0.2125   -0.0005
    0.9093   0.7434   0.6186   hit
 0.2130    09    0.2125   -0.0005
    0.8704   0.7755   0.6257   hit
 0.2130    10    0.2125   -0.0005
    1.0627   0.7850   0.6263   hit
 0.2130    11    0.2125   -0.0005
    1.0167   0.7534   0.4023   hit
 0.2130    12    0.2125   -0.0005
    1.0139   0.7639   0.3238   hit
 0.3387    01    0.3375   -0.0012
    0.9770   0.7548   0.6489   hit
 0.3387    02    0.3375   -0.0012
    1.0044   0.7829   0.6577   hit
 0.3387    03    0.3375   -0.0012
    0.9501   0.6858   0.5359   hit
 0.3387    04    0.3400   +0.0013
    0.9282   0.7641   0.5944   hit
 0.3387    05    0.3400   +0.0013
    1.0028   0.7266   0.5696   hit
 0.3387    06    0.3400   +0.0013
    0.9607   0.6751   0.5263   hit
 0.3387    07    0.3375   -0.0012
    0.9633   0.7385   0.6172   hit
 0.3387    08    0.3375   -0.0012
    0.9163   0.7369   0.6068   hit
 0.3387    09    0.3375   -0.0012
    0.9032   0.6919   0.5805   hit
 0.3387    10    0.3375   -0.0012
    0.9412   0.7423   0.5611   hit
 0.3387    11    0.3400   +0.0013
    0.8668   0.7545   0.6441   hit
 0.3387    12    0.3375   -0.0012
    0.9789   0.7726   0.6496   hit
```

### D.4 Noise scale 0.60

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9397   0.5870   0.5175   hit
 0.1250    02    0.1250   +0.0000
    1.0983   0.6852   0.6209   hit
 0.1250    03    0.1250   +0.0000
    1.0092   0.6808   0.5759   hit
 0.1250    04    0.1250   +0.0000
    1.1019   0.6115   0.5099   hit
 0.1250    05    0.1250   +0.0000
    1.0630   0.6473   0.5787   hit
 0.1250    06    0.1250   +0.0000
    0.8244   0.5457   0.4535   hit
 0.1250    07    0.1250   +0.0000
    0.9883   0.6158   0.5453   hit
 0.1250    08    0.1250   +0.0000
    1.1566   0.7071   0.6074   hit
 0.1250    09    0.1250   +0.0000
    0.9900   0.6481   0.5325   hit
 0.1250    10    0.1250   +0.0000
    0.8949   0.5587   0.4822   hit
 0.1250    11    0.1250   +0.0000
    0.9686   0.5270   0.4142   hit
 0.1250    12    0.1250   +0.0000
    0.9770   0.5849   0.4674   hit
 0.2130    01    0.2125   -0.0005
    1.1532   0.6266   0.3581   hit
 0.2130    02    0.2125   -0.0005
    1.0036   0.5638   0.4073   hit
 0.2130    03    0.2125   -0.0005
    1.1194   0.6578   0.5064   hit
 0.2130    04    0.2125   -0.0005
    0.9856   0.5865   0.4081   hit
 0.2130    05    0.2125   -0.0005
    0.9713   0.5677   0.2898   hit
 0.2130    06    0.2125   -0.0005
    1.0620   0.6147   0.3379   hit
 0.2130    07    0.2125   -0.0005
    1.1010   0.6299   0.4406   hit
 0.2130    08    0.2125   -0.0005
    1.0718   0.5890   0.3957   hit
 0.2130    09    0.2125   -0.0005
    0.8588   0.4612   0.1616   hit
 0.2130    10    0.2125   -0.0005
    1.0911   0.6439   0.5245   hit
 0.2130    11    0.2125   -0.0005
    0.9983   0.5578   0.2212   hit
 0.2130    12    0.2125   -0.0005
    1.0831   0.6218   0.3263   hit
 0.3387    01    0.3400   +0.0013
    1.0290   0.6652   0.5215   hit
 0.3387    02    0.3375   -0.0012
    1.0684   0.6352   0.5067   hit
 0.3387    03    0.3400   +0.0013
    1.1052   0.5815   0.4597   hit
 0.3387    04    0.3375   -0.0012
    0.8880   0.5025   0.4136   hit
 0.3387    05    0.3375   -0.0012
    0.9197   0.5374   0.4392   hit
 0.3387    06    0.3375   -0.0012
    0.9958   0.5688   0.4693   hit
 0.3387    07    0.3375   -0.0012
    0.8783   0.4979   0.4250   hit
 0.3387    08    0.3375   -0.0012
    1.0297   0.5724   0.4820   hit
 0.3387    09    0.3375   -0.0012
    0.9690   0.6113   0.4982   hit
 0.3387    10    0.3375   -0.0012
    1.0097   0.6184   0.4890   hit
 0.3387    11    0.3375   -0.0012
    1.0086   0.5743   0.4208   hit
 0.3387    12    0.3400   +0.0013
    0.8269   0.4270   0.3112   hit
```

## Appendix E. Short campaign

Retain the first 42 days only. The fit uses 42 retained observations.

### E.1 Noise scale 0.08

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9760   0.9878   0.9419   hit
 0.1250    02    0.1250   +0.0000
    1.0146   0.9910   0.9494   hit
 0.1250    03    0.1250   +0.0000
    1.0064   0.9872   0.9347   hit
 0.1250    04    0.1250   +0.0000
    0.9941   0.9900   0.9427   hit
 0.1250    05    0.1250   +0.0000
    1.0090   0.9921   0.9390   hit
 0.1250    06    0.1250   +0.0000
    0.9539   0.9857   0.9282   hit
 0.1250    07    0.1250   +0.0000
    1.0203   0.9917   0.9329   hit
 0.1250    08    0.1250   +0.0000
    0.9782   0.9847   0.9287   hit
 0.1250    09    0.1250   +0.0000
    1.0018   0.9895   0.9450   hit
 0.1250    10    0.1250   +0.0000
    0.9901   0.9854   0.9384   hit
 0.1250    11    0.1250   +0.0000
    0.9879   0.9939   0.9472   hit
 0.1250    12    0.1250   +0.0000
    0.9964   0.9921   0.9348   hit
 0.2130    01    0.2125   -0.0005
    1.0141   0.9862   0.9381   hit
 0.2130    02    0.2125   -0.0005
    1.0038   0.9911   0.9401   hit
 0.2130    03    0.2125   -0.0005
    0.9929   0.9855   0.9236   hit
 0.2130    04    0.2125   -0.0005
    1.0255   0.9899   0.9460   hit
 0.2130    05    0.2125   -0.0005
    0.9873   0.9868   0.9204   hit
 0.2130    06    0.2125   -0.0005
    1.0150   0.9863   0.9173   hit
 0.2130    07    0.2125   -0.0005
    0.9925   0.9878   0.9279   hit
 0.2130    08    0.2125   -0.0005
    1.0653   0.9891   0.9374   hit
 0.2130    09    0.2125   -0.0005
    1.0238   0.9832   0.9175   hit
 0.2130    10    0.2125   -0.0005
    1.0209   0.9881   0.9431   hit
 0.2130    11    0.2125   -0.0005
    1.0123   0.9878   0.9190   hit
 0.2130    12    0.2125   -0.0005
    1.0142   0.9780   0.9294   hit
 0.3387    01    0.3400   +0.0013
    0.9914   0.9851   0.9390   hit
 0.3387    02    0.3375   -0.0012
    0.9970   0.9862   0.9363   hit
 0.3387    03    0.3375   -0.0012
    0.9910   0.9813   0.9238   hit
 0.3387    04    0.3400   +0.0013
    1.0036   0.9800   0.9239   hit
 0.3387    05    0.3400   +0.0013
    0.9979   0.9790   0.9292   hit
 0.3387    06    0.3375   -0.0012
    1.0121   0.9871   0.9447   hit
 0.3387    07    0.3375   -0.0012
    0.9927   0.9855   0.9439   hit
 0.3387    08    0.3400   +0.0013
    0.9834   0.9797   0.9274   hit
 0.3387    09    0.3375   -0.0012
    0.9731   0.9847   0.9236   hit
 0.3387    10    0.3400   +0.0013
    0.9870   0.9816   0.9368   hit
 0.3387    11    0.3400   +0.0013
    0.9869   0.9772   0.9268   hit
 0.3387    12    0.3375   -0.0012
    0.9845   0.9858   0.9363   hit
```

### E.2 Noise scale 0.20

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9791   0.9081   0.8517   hit
 0.1250    02    0.1250   +0.0000
    0.9937   0.9422   0.8793   hit
 0.1250    03    0.1250   +0.0000
    0.9554   0.9061   0.7988   hit
 0.1250    04    0.1250   +0.0000
    1.0288   0.9382   0.8754   hit
 0.1250    05    0.1250   +0.0000
    1.0337   0.9402   0.8895   hit
 0.1250    06    0.1250   +0.0000
    0.9639   0.9464   0.8884   hit
 0.1250    07    0.1250   +0.0000
    0.9202   0.9160   0.8414   hit
 0.1250    08    0.1250   +0.0000
    1.0313   0.9397   0.8952   hit
 0.1250    09    0.1250   +0.0000
    1.0032   0.9224   0.8746   hit
 0.1250    10    0.1250   +0.0000
    1.0501   0.9262   0.8563   hit
 0.1250    11    0.1250   +0.0000
    0.9955   0.9278   0.8883   hit
 0.1250    12    0.1250   +0.0000
    0.9597   0.9155   0.8555   hit
 0.2130    01    0.2125   -0.0005
    0.9900   0.9095   0.8669   hit
 0.2130    02    0.2125   -0.0005
    1.0164   0.9502   0.8474   hit
 0.2130    03    0.2125   -0.0005
    1.0240   0.9471   0.8727   hit
 0.2130    04    0.2125   -0.0005
    1.0044   0.9023   0.8554   hit
 0.2130    05    0.2150   +0.0020
    1.0332   0.9429   0.8740   hit
 0.2130    06    0.2125   -0.0005
    1.0492   0.9555   0.9013   hit
 0.2130    07    0.2125   -0.0005
    0.9282   0.8877   0.8471   hit
 0.2130    08    0.2125   -0.0005
    0.9460   0.9104   0.8747   hit
 0.2130    09    0.2125   -0.0005
    1.0024   0.9013   0.8667   hit
 0.2130    10    0.2125   -0.0005
    1.1079   0.9503   0.9022   hit
 0.2130    11    0.2125   -0.0005
    1.0168   0.9303   0.8936   hit
 0.2130    12    0.2125   -0.0005
    1.0899   0.9425   0.9009   hit
 0.3387    01    0.3400   +0.0013
    1.0232   0.9565   0.8946   hit
 0.3387    02    0.3375   -0.0012
    1.0002   0.9131   0.8539   hit
 0.3387    03    0.3375   -0.0012
    0.9797   0.9396   0.8914   hit
 0.3387    04    0.3400   +0.0013
    1.0354   0.9538   0.8901   hit
 0.3387    05    0.3375   -0.0012
    1.0569   0.9340   0.8850   hit
 0.3387    06    0.3375   -0.0012
    1.0128   0.9123   0.8328   hit
 0.3387    07    0.3400   +0.0013
    1.0028   0.9392   0.8786   hit
 0.3387    08    0.3375   -0.0012
    1.0122   0.9210   0.8811   hit
 0.3387    09    0.3375   -0.0012
    1.0666   0.9408   0.8968   hit
 0.3387    10    0.3375   -0.0012
    0.9961   0.9216   0.8424   hit
 0.3387    11    0.3375   -0.0012
    1.0247   0.9442   0.9152   hit
 0.3387    12    0.3400   +0.0013
    1.0128   0.9315   0.8833   hit
```

### E.3 Noise scale 0.38

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    1.0378   0.8820   0.8282   hit
 0.1250    02    0.1250   +0.0000
    0.9116   0.8258   0.7502   hit
 0.1250    03    0.1250   +0.0000
    0.9612   0.8184   0.7459   hit
 0.1250    04    0.1250   +0.0000
    1.0819   0.8200   0.7291   hit
 0.1250    05    0.1250   +0.0000
    0.8879   0.7345   0.6522   hit
 0.1250    06    0.1275   +0.0025
    1.1231   0.8211   0.7675   hit
 0.1250    07    0.1250   +0.0000
    1.0007   0.7933   0.7234   hit
 0.1250    08    0.1250   +0.0000
    0.9684   0.8011   0.7415   hit
 0.1250    09    0.1250   +0.0000
    1.0315   0.7776   0.6927   hit
 0.1250    10    0.1275   +0.0025
    0.9813   0.7681   0.6924   hit
 0.1250    11    0.1250   +0.0000
    0.9148   0.7647   0.6650   hit
 0.1250    12    0.1250   +0.0000
    1.0094   0.7593   0.6727   hit
 0.2130    01    0.2125   -0.0005
    1.0109   0.7958   0.7398   hit
 0.2130    02    0.2150   +0.0020
    1.1038   0.8052   0.7296   hit
 0.2130    03    0.2125   -0.0005
    1.0761   0.8028   0.7295   hit
 0.2130    04    0.2150   +0.0020
    1.1173   0.8442   0.7332   hit
 0.2130    05    0.2125   -0.0005
    0.9866   0.8258   0.7619   hit
 0.2130    06    0.2125   -0.0005
    0.9244   0.7223   0.6350   hit
 0.2130    07    0.2150   +0.0020
    0.9333   0.7681   0.6800   hit
 0.2130    08    0.2125   -0.0005
    1.0035   0.8136   0.7534   hit
 0.2130    09    0.2150   +0.0020
    0.8122   0.7571   0.6113   hit
 0.2130    10    0.2150   +0.0020
    0.9505   0.8283   0.7778   hit
 0.2130    11    0.2150   +0.0020
    1.0702   0.8356   0.7624   hit
 0.2130    12    0.2125   -0.0005
    0.9703   0.7820   0.7254   hit
 0.3387    01    0.3375   -0.0012
    0.9559   0.7818   0.6648   hit
 0.3387    02    0.3400   +0.0013
    1.0715   0.8573   0.8134   hit
 0.3387    03    0.3400   +0.0013
    0.9232   0.7237   0.6536   hit
 0.3387    04    0.3375   -0.0012
    0.9681   0.7708   0.6856   hit
 0.3387    05    0.3400   +0.0013
    0.9661   0.7658   0.6884   hit
 0.3387    06    0.3400   +0.0013
    1.1368   0.8278   0.7549   hit
 0.3387    07    0.3375   -0.0012
    1.0353   0.7619   0.7125   hit
 0.3387    08    0.3400   +0.0013
    1.0214   0.8534   0.7867   hit
 0.3387    09    0.3350   -0.0037
    0.8949   0.7028   0.6041   hit
 0.3387    10    0.3400   +0.0013
    1.0126   0.8463   0.7826   hit
 0.3387    11    0.3400   +0.0013
    0.8423   0.7677   0.6904   hit
 0.3387    12    0.3400   +0.0013
    1.1830   0.8418   0.7496   hit
```

### E.4 Noise scale 0.60

36 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1225   -0.0025
    0.9391   0.6558   0.5614   hit
 0.1250    02    0.1250   +0.0000
    1.1211   0.7248   0.6463   hit
 0.1250    03    0.1250   +0.0000
    1.0873   0.6390   0.5267   hit
 0.1250    04    0.1250   +0.0000
    1.1185   0.6646   0.5689   hit
 0.1250    05    0.1250   +0.0000
    1.3357   0.7561   0.6775   hit
 0.1250    06    0.1250   +0.0000
    1.0277   0.6891   0.6220   hit
 0.1250    07    0.1250   +0.0000
    1.0139   0.5778   0.4649   hit
 0.1250    08    0.1225   -0.0025
    1.0587   0.6873   0.6230   hit
 0.1250    09    0.1250   +0.0000
    1.0510   0.6560   0.5719   hit
 0.1250    10    0.1250   +0.0000
    0.9443   0.5322   0.4569   hit
 0.1250    11    0.1250   +0.0000
    0.9762   0.5939   0.5192   hit
 0.1250    12    0.1225   -0.0025
    1.0315   0.6410   0.5605   hit
 0.2130    01    0.2125   -0.0005
    1.2354   0.7354   0.6162   hit
 0.2130    02    0.2125   -0.0005
    0.9818   0.5185   0.3929   hit
 0.2130    03    0.2125   -0.0005
    1.1392   0.7227   0.6529   hit
 0.2130    04    0.2125   -0.0005
    1.0358   0.7166   0.6086   hit
 0.2130    05    0.2125   -0.0005
    0.9037   0.5501   0.2978   hit
 0.2130    06    0.2150   +0.0020
    1.0539   0.6219   0.4885   hit
 0.2130    07    0.2150   +0.0020
    1.1429   0.7183   0.6399   hit
 0.2130    08    0.2150   +0.0020
    0.9593   0.5391   0.4283   hit
 0.2130    09    0.2175   +0.0045
    0.7681   0.4950   0.3815   hit
 0.2130    10    0.2125   -0.0005
    0.9375   0.5776   0.4742   hit
 0.2130    11    0.2125   -0.0005
    1.0095   0.5786   0.4490   hit
 0.2130    12    0.2125   -0.0005
    0.9722   0.6307   0.5536   hit
 0.3387    01    0.3375   -0.0012
    1.1737   0.7519   0.6888   hit
 0.3387    02    0.3400   +0.0013
    1.0203   0.6954   0.6042   hit
 0.3387    03    0.3375   -0.0012
    1.1036   0.6760   0.5880   hit
 0.3387    04    0.3400   +0.0013
    0.9083   0.5190   0.4176   hit
 0.3387    05    0.3425   +0.0038
    1.1034   0.7231   0.6338   hit
 0.3387    06    0.3400   +0.0013
    1.1030   0.6866   0.5557   hit
 0.3387    07    0.3375   -0.0012
    0.9134   0.5538   0.4301   hit
 0.3387    08    0.3375   -0.0012
    1.2624   0.6272   0.5526   hit
 0.3387    09    0.3400   +0.0013
    0.9646   0.6088   0.4684   hit
 0.3387    10    0.3350   -0.0037
    1.0502   0.6593   0.5043   hit
 0.3387    11    0.3375   -0.0012
    0.8868   0.5566   0.4437   hit
 0.3387    12    0.3400   +0.0013
    1.0247   0.5688   0.3883   hit
```

## Appendix F. Every third day

Retain days divisible by three. The fit uses 40 retained observations.

### F.1 Noise scale 0.08

16 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9521   0.9878   0.0260   hit
 0.1250    02    0.1250   +0.0000
    0.9986   0.9881   0.0239   hit
 0.1250    03    0.1250   +0.0000
    1.0069   0.9854   0.0294   hit
 0.1250    04    0.1250   +0.0000
    0.9984   0.9890   0.0268   hit
 0.1250    05    0.1250   +0.0000
    0.9985   0.9883   0.0310   hit
 0.1250    06    0.1250   +0.0000
    0.9837   0.9893   0.0263   hit
 0.1250    07    0.1250   +0.0000
    0.9895   0.9901   0.0309   hit
 0.1250    08    0.1250   +0.0000
    0.9693   0.9927   0.0317   hit
 0.1250    09    0.1250   +0.0000
    0.9909   0.9895   0.0254   hit
 0.1250    10    0.1250   +0.0000
    0.9850   0.9878   0.0222   hit
 0.1250    11    0.1250   +0.0000
    0.9814   0.9869   0.0238   hit
 0.1250    12    0.1250   +0.0000
    0.9738   0.9845   0.0224   hit
 0.2130    01    0.1200   -0.0930
    1.0144   0.9797   0.0016   miss
 0.2130    02    0.1200   -0.0930
    0.9636   0.9859   0.0076   miss
 0.2130    03    0.2125   -0.0005
    0.9649   0.9813   0.0024   hit
 0.2130    04    0.1200   -0.0930
    0.9980   0.9899   0.0188   miss
 0.2130    05    0.1200   -0.0930
    0.9988   0.9791   0.0077   miss
 0.2130    06    0.1200   -0.0930
    1.0234   0.9777   0.0021   miss
 0.2130    07    0.2125   -0.0005
    1.0173   0.9809   0.0011   hit
 0.2130    08    0.1200   -0.0930
    1.0299   0.9825   0.0053   miss
 0.2130    09    0.1200   -0.0930
    0.9954   0.9831   0.0072   miss
 0.2130    10    0.1200   -0.0930
    1.0048   0.9852   0.0075   miss
 0.2130    11    0.1200   -0.0930
    1.0156   0.9794   0.0022   miss
 0.2130    12    0.1200   -0.0930
    1.0004   0.9799   0.0109   miss
 0.3387    01    0.3275   -0.0112
    0.9655   0.9920   0.9540   miss
 0.3387    02    0.3275   -0.0112
    0.9303   0.9862   0.9159   miss
 0.3387    03    0.3275   -0.0112
    0.8924   0.9814   0.8411   miss
 0.3387    04    0.3275   -0.0112
    0.9237   0.9739   0.8540   miss
 0.3387    05    0.3375   -0.0012
    1.2407   0.9853   0.9431   hit
 0.3387    06    0.3275   -0.0112
    0.9945   0.9874   0.9499   miss
 0.3387    07    0.3275   -0.0112
    0.9502   0.9870   0.9503   miss
 0.3387    08    0.3275   -0.0112
    0.9369   0.9801   0.8909   miss
 0.3387    09    0.3275   -0.0112
    0.9055   0.9644   0.8108   miss
 0.3387    10    0.3375   -0.0012
    1.3860   0.9749   0.8900   hit
 0.3387    11    0.3275   -0.0112
    0.9309   0.9854   0.9206   miss
 0.3387    12    0.3275   -0.0112
    0.9882   0.9850   0.9466   miss
```

### F.2 Noise scale 0.20

23 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9908   0.9173   0.0173   hit
 0.1250    02    0.1250   +0.0000
    0.9374   0.9447   0.0260   hit
 0.1250    03    0.1250   +0.0000
    1.0184   0.9340   0.0147   hit
 0.1250    04    0.1250   +0.0000
    0.9893   0.9391   0.0283   hit
 0.1250    05    0.1250   +0.0000
    1.0039   0.9395   0.0111   hit
 0.1250    06    0.1250   +0.0000
    0.9703   0.9002   0.0284   hit
 0.1250    07    0.1250   +0.0000
    1.0049   0.9405   0.0276   hit
 0.1250    08    0.1250   +0.0000
    1.0308   0.9446   0.0301   hit
 0.1250    09    0.1250   +0.0000
    1.0223   0.9334   0.0229   hit
 0.1250    10    0.1250   +0.0000
    1.0201   0.9374   0.0217   hit
 0.1250    11    0.1250   +0.0000
    0.9742   0.9244   0.0224   hit
 0.1250    12    0.1250   +0.0000
    0.9723   0.9276   0.0213   hit
 0.2130    01    0.1200   -0.0930
    0.9698   0.9314   0.0110   miss
 0.2130    02    0.2125   -0.0005
    0.9705   0.9403   0.0095   hit
 0.2130    03    0.2125   -0.0005
    1.0408   0.9532   0.0065   hit
 0.2130    04    0.2125   -0.0005
    1.0366   0.9392   0.0235   hit
 0.2130    05    0.1200   -0.0930
    1.0160   0.9542   0.0321   miss
 0.2130    06    0.2125   -0.0005
    1.0593   0.9532   0.0035   hit
 0.2130    07    0.4525   +0.2395
    0.9147   0.9209   0.0046   miss
 0.2130    08    0.2125   -0.0005
    0.9944   0.9139   0.0186   hit
 0.2130    09    0.2125   -0.0005
    1.0702   0.9415   0.0219   hit
 0.2130    10    0.1200   -0.0930
    1.0510   0.9355   0.0013   miss
 0.2130    11    0.1200   -0.0930
    1.1100   0.9431   0.0227   miss
 0.2130    12    0.1200   -0.0930
    1.0857   0.9461   0.0121   miss
 0.3387    01    0.3375   -0.0012
    1.2783   0.9712   0.9285   hit
 0.3387    02    0.3300   -0.0087
    1.6626   0.8814   0.8219   miss
 0.3387    03    0.3400   +0.0013
    0.7172   0.8578   0.6664   hit
 0.3387    04    0.3275   -0.0112
    0.8830   0.8804   0.7622   miss
 0.3387    05    0.3275   -0.0112
    1.0046   0.9261   0.8966   miss
 0.3387    06    0.3375   -0.0012
    0.9945   0.9321   0.8873   hit
 0.3387    07    0.3275   -0.0112
    0.9514   0.9436   0.9051   miss
 0.3387    08    0.3275   -0.0112
    0.9112   0.9474   0.8645   miss
 0.3387    09    0.3375   -0.0012
    1.4281   0.8625   0.7575   hit
 0.3387    10    0.3300   -0.0087
    1.7297   0.8775   0.7789   miss
 0.3387    11    0.3275   -0.0112
    0.9464   0.9524   0.9141   miss
 0.3387    12    0.3375   -0.0012
    1.0957   0.9259   0.9015   hit
```

### F.3 Noise scale 0.38

22 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.1250   +0.0000
    0.9674   0.8291   0.0186   hit
 0.1250    02    0.1250   +0.0000
    0.9860   0.8214   0.0119   hit
 0.1250    03    0.1250   +0.0000
    0.9399   0.8102   0.0044   hit
 0.1250    04    0.1250   +0.0000
    1.0029   0.7975   0.0102   hit
 0.1250    05    0.1250   +0.0000
    0.8564   0.6902   0.0155   hit
 0.1250    06    0.1250   +0.0000
    0.9637   0.7802   0.0130   hit
 0.1250    07    0.1250   +0.0000
    0.8766   0.7843   0.0091   hit
 0.1250    08    0.1250   +0.0000
    1.0985   0.7911   0.0258   hit
 0.1250    09    0.2075   +0.0825
    0.9946   0.7927   0.0139   miss
 0.1250    10    0.1250   +0.0000
    0.9229   0.7583   0.0183   hit
 0.1250    11    0.1250   +0.0000
    1.0242   0.8355   0.0175   hit
 0.1250    12    0.1250   +0.0000
    0.9242   0.7714   0.0075   hit
 0.2130    01    0.1200   -0.0930
    1.0250   0.7945   0.0130   miss
 0.2130    02    0.1200   -0.0930
    1.1400   0.8349   0.0065   miss
 0.2130    03    0.1200   -0.0930
    1.0041   0.8098   0.0041   miss
 0.2130    04    0.2125   -0.0005
    0.9209   0.7740   0.0167   hit
 0.2130    05    0.1200   -0.0930
    0.9004   0.7659   0.0006   miss
 0.2130    06    0.1200   -0.0930
    1.0039   0.8327   0.0198   miss
 0.2130    07    0.1200   -0.0930
    0.9961   0.7933   0.0208   miss
 0.2130    08    0.2125   -0.0005
    1.0629   0.8152   0.0028   hit
 0.2130    09    0.2125   -0.0005
    0.8547   0.7665   0.0051   hit
 0.2130    10    0.1200   -0.0930
    1.1301   0.8468   0.0222   miss
 0.2130    11    0.1200   -0.0930
    1.1039   0.7934   0.0193   miss
 0.2130    12    0.2125   -0.0005
    1.0584   0.7923   0.0208   hit
 0.3387    01    0.3275   -0.0112
    0.9283   0.7958   0.7210   miss
 0.3387    02    0.3375   -0.0012
    1.6176   0.7707   0.6952   hit
 0.3387    03    0.3375   -0.0012
    1.6731   0.6049   0.4819   hit
 0.3387    04    0.3300   -0.0087
    2.4384   0.7969   0.7013   miss
 0.3387    05    0.3375   -0.0012
    1.3073   0.6907   0.5841   hit
 0.3387    06    0.3375   -0.0012
    1.1619   0.7809   0.7233   hit
 0.3387    07    0.3375   -0.0012
    1.1155   0.8447   0.7762   hit
 0.3387    08    0.3350   -0.0037
    4.1898   0.7835   0.7012   hit
 0.3387    09    0.3250   -0.0137
    0.5203   0.4387   0.3210   miss
 0.3387    10    0.3325   -0.0062
    25.6686  0.5679   0.4812   miss
 0.3387    11    0.3375   -0.0012
    1.1127   0.7535   0.6986   hit
 0.3387    12    0.3275   -0.0112
    1.0729   0.8178   0.7820   miss
```

### F.4 Noise scale 0.60

19 of 36 trials recovered the injected frequency within the tolerance.

```text
Input f   Run  Fitted f   Error
    Gain     Score    Gap      Outcome

 0.1250    01    0.2075   +0.0825
    0.8714   0.6264   0.0068   miss
 0.1250    02    0.4575   +0.3325
    1.1305   0.6799   0.0082   miss
 0.1250    03    0.1250   +0.0000
    0.9744   0.5861   0.0100   hit
 0.1250    04    0.4575   +0.3325
    1.0851   0.6684   0.0130   miss
 0.1250    05    0.4575   +0.3325
    1.0889   0.7142   0.0167   miss
 0.1250    06    0.1225   -0.0025
    0.8640   0.6194   0.0036   hit
 0.1250    07    0.1250   +0.0000
    1.0725   0.6301   0.0129   hit
 0.1250    08    0.1250   +0.0000
    0.9897   0.6758   0.0112   hit
 0.1250    09    0.1250   +0.0000
    0.8754   0.5447   0.0092   hit
 0.1250    10    0.1250   +0.0000
    1.0062   0.5993   0.0172   hit
 0.1250    11    0.4575   +0.3325
    0.8980   0.5512   0.0117   miss
 0.1250    12    0.2100   +0.0850
    0.8722   0.5542   0.0066   miss
 0.2130    01    0.2125   -0.0005
    1.0994   0.5789   0.0046   hit
 0.2130    02    0.4550   +0.2420
    0.8501   0.4444   0.0100   miss
 0.2130    03    0.2125   -0.0005
    1.0515   0.6506   0.0077   hit
 0.2130    04    0.1200   -0.0930
    1.0667   0.6250   0.0146   miss
 0.2130    05    0.1200   -0.0930
    1.2014   0.6997   0.0254   miss
 0.2130    06    0.2125   -0.0005
    1.1389   0.7272   0.0092   hit
 0.2130    07    0.1200   -0.0930
    1.1359   0.6704   0.0012   miss
 0.2130    08    0.1200   -0.0930
    1.0052   0.6130   0.0088   miss
 0.2130    09    0.1200   -0.0930
    0.7506   0.3983   0.0065   miss
 0.2130    10    0.4525   +0.2395
    1.1223   0.7325   0.0071   miss
 0.2130    11    0.2125   -0.0005
    0.9620   0.5239   0.0172   hit
 0.2130    12    0.2125   -0.0005
    1.0892   0.6904   0.0051   hit
 0.3387    01    0.3400   +0.0013
    1.0802   0.7069   0.6390   hit
 0.3387    02    0.3400   +0.0013
    0.6058   0.4308   0.2042   hit
 0.3387    03    0.3400   +0.0013
    0.6107   0.3429   0.2003   hit
 0.3387    04    0.3375   -0.0012
    1.2427   0.3737   0.1790   hit
 0.3387    05    0.3275   -0.0112
    0.9533   0.6498   0.5650   miss
 0.3387    06    0.3325   -0.0062
    14.1645  0.5975   0.3960   miss
 0.3387    07    0.3275   -0.0112
    0.7565   0.5019   0.3635   miss
 0.3387    08    0.3375   -0.0012
    1.6207   0.7129   0.6556   hit
 0.3387    09    0.3325   -0.0062
    30.5915  0.4676   0.2761   miss
 0.3387    10    0.3350   -0.0037
    6.9495   0.4458   0.3115   hit
 0.3387    11    0.3400   +0.0013
    0.8065   0.5154   0.4008   hit
 0.3387    12    0.3375   -0.0012
    0.9652   0.4812   0.3124   hit
```
