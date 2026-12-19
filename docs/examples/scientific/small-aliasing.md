---
title: "Two tones at one sampling rate"
author:
  - name: "Lina Sørensen"
    affiliations: ["RedTilde Example Series"]
date: "2026-12-18"
keywords: [aliasing, sampling, simulation]
bibliography: references.bib
csl: apa
running-title: "Two tones at one sampling rate"
paper:
  size: A4
  columns: 1
---

## Abstract

We compare the samples of two unit-amplitude tones on grids spaced $\frac{1}{8}$ and $\frac{1}{12}$ seconds apart.
At 8 samples per second, the 3 Hz and 5 Hz tones produce **the same measured values** even though their continuous waveforms diverge between observations.

Increasing the rate to 12 samples per second distinguishes them. The observations are *synthetic* and follow directly from the stated cosine model.

## Introduction

A digital trace is a set of values at specific instants. A continuous signal with content above half the sampling rate can produce the same trace as a lower-frequency signal. This experiment builds a pair of such signals from the sampling relationship discussed by @shannon1949 (see pages 11–12).

> [!NOTE]
> The two curves and the sample values come from the stated cosine model. The same calculation can be reproduced without recorded audio.

## Methods

Let $f$ be the frequency in hertz, $f_s$ the sampling rate, and $t_n=n/f_s$ the time of sample $n$. Generate phase-zero cosines of unit amplitude and inspect their values at the same sample indices.

$$
x_f[n]=\cos(2\pi f t_n), \qquad t_n=\frac{n}{f_s}.
$$

A fine drawing grid of 1,201 points on $[0,1]$ seconds shows the underlying curves. Only the points on the coarser acquisition grid enter the comparison.

```mermaid
flowchart LR
    A["Generate 3 Hz tone"] --> C["Sample on the same grid"]
    B["Generate 5 Hz tone"] --> C
    C --> D["Compare by sample index"]
```

*Diagram 1. Two reference signals pass through the same sampling operation.*

## Results

At $f_s=8$ Hz, $5=f_s-3$. The discrete phase of the 5 Hz tone equals $2\pi n$ minus the phase of the 3 Hz tone. Whole turns and the even symmetry of cosine give identical values at every integer $n$.

$$
\cos\left(2\pi \frac{5n}{8}\right)=
\cos\left(2\pi n-2\pi \frac{3n}{8}\right)=
\cos\left(2\pi \frac{3n}{8}\right).
$$

![The two time-domain curves cross at every 8 Hz measurement shown in the one-second window. \label{fig:aliasing}](assets/aliasing.png)

The original acquisitions are compared in \ref:{fig:aliasing}. The vector diagram in \ref:{fig:pace} contrasts the time between observations on the two grids.

![Illustrative acquisition grids over one quarter of a second. The upper grid has 8 samples per second and the lower grid has 12. \label{fig:pace}](<assets/acquisition-grids.svg>)

| Sample $n$ | Time (s) | 3 Hz at 8 Hz | 5 Hz at 8 Hz |
| ---: | ---: | ---: | ---: |
| 0 | 0.000 | 1.000000 | 1.000000 |
| 1 | 0.125 | −0.707107 | −0.707107 |
| 2 | 0.250 | 0.000000 | 0.000000 |
| 3 | 0.375 | 0.707107 | 0.707107 |
| 4 | 0.500 | −1.000000 | −1.000000 |

At 12 Hz the first sample after time zero falls at $t_1=1/12$ seconds. The 3 Hz tone gives zero there, while the 5 Hz tone gives approximately −0.866025.[^rounding]

## Discussion

Both frequencies lie below the 6 Hz Nyquist frequency of the second grid. The changed sample values come from the additional measurement times. More measurements on the original 8 Hz grid would preserve the ambiguity for this pair of tones.

The equality depends on how phase is defined. For a general phase $\phi$, reflection about the sampling frequency reverses the discrete-time phase. The chosen cosines use $\phi=0$, so no phase adjustment is necessary to make this pair coincide.

An acquisition system with unknown high-frequency input can use an analog low-pass filter ahead of sampling. For example, a filter that attenuates the 5 Hz component before the 8 Hz sampler removes the ambiguous contribution from that component. A practical design would specify allowable passband variation and required stopband attenuation.

## Reproducibility

Evaluate the stated cosine on the specified grids with angles in radians. To regenerate Figure 1, draw the two cosine curves and place one marker at each integer $n$ from 0 through 8 at $n/8$ seconds. The table shows the first five marker ordinates rounded to six decimal places.

[^rounding]: The analysis uses the exact cosine. A floating-point evaluation at $\pi/2$ can retain a small rounding residual.
