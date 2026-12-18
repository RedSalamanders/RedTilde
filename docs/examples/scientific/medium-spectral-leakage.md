---
title: "Measuring leakage from an off-grid tone"
author:
  - name: "Tomás Vela"
    affiliations: ["RedTilde Example Series"]
  - name: "Lina Sørensen"
    affiliations: ["RedTilde Example Series"]
date: "2026-12-18"
keywords: [spectral leakage, discrete Fourier transform, taper]
bibliography: references.bib
running-title: "Measuring spectral leakage"
paper:
  size: Letter
  columns: 2
  margins-mm: {top: 20, right: 18, bottom: 20, left: 18}
  column-gap-mm: 6
  body-size-pt: 11
  line-spacing: 1.15
fonts:
  title: "Cambria"
  body: "Cambria"
  headings: "Segoe UI"
  code: "Consolas"
  math: "Cambria Math"
---

## Abstract

A finite observation window sends an off-grid tone into several Fourier bins. We measure the effect from a noiseless unit-amplitude cosine with 256 equally spaced observations. Two window choices, a rectangular window and a periodic Hann window, receive the same input and use the same amplitude calibration.

At 37.375 Hz, **power within 2 Hz of the input frequency** accounts for 91.507% of the positive-frequency squared amplitude with the rectangular window and 99.918% with the Hann window. A frequency-offset sweep records how the peak-bin amplitude, nearby concentration and bin assignment vary across *one complete bin interval*.

## Introduction

The discrete Fourier transform evaluates a fixed set of frequencies. An input sinusoid that completes an integer number of cycles in the record maps directly onto a bin under a rectangular window. A sinusoid between bins has a different periodic continuation at the record boundary. Its discrete Fourier coefficients spread across the grid, a basic consequence of finite-window analysis [@harris1978, pp. 51–53].

A taper reduces the weight of samples near the boundary and changes how the spread is distributed. A short demonstration can isolate this effect by fixing the record length, frequency grid, input phase and window calibration. Averaging multiple windowed records, as in Welch's spectral estimator [@welch1967], addresses a different question about noise variability.

The experiment tracks two quantities. The first is the largest calibrated amplitude over the interior positive-frequency bins, which is an estimate a reader might take from a spectrum plot. The second is the fraction of squared amplitude close to the known input frequency. Using both measures distinguishes the reading at the tallest bin from the distribution of the response.

## Methods

### Input and frequency grid

Use the first $N=256$ observations of a unit-amplitude cosine at a sample rate $f_s=256$ Hz. The phase at the first sample is zero and the record contains no added noise. The observation indices run from 0 to 255. The analysis treats the grid as one second of sample intervals.

$$
\begin{aligned}
x[n] &= \cos\left(2\pi f_0 n/f_s\right), \\
f_k &= kf_s/N .
\end{aligned}
$$

The positive frequency bins are spaced by 1 Hz. The control places $f_0$ at 37 Hz, and the illustrated off-grid case places it at 37.375 Hz. The sweep sets $f_0=37+j/32$ Hz for integer $j$ from 0 through 31. It includes the half-bin case and stops one step before the next integer frequency.

### Window calibration

The rectangular weights are all one. The periodic Hann weights use the same denominator $N$ as the transform length.

$$
w_{\mathrm{H}}[n]=\frac{1}{2}-\frac{1}{2}\cos\left(2\pi n/N\right).
$$

Let $X_w[k]$ be the transform coefficient after applying $w[n]$. Scale the magnitudes of the interior positive bins using the sum of the weights. This corrects the window's coherent amplitude gain at an on-grid tone under the conditions of this experiment.

$$
A_k=\frac{2|X_w[k]|}{\sum_{n=0}^{N-1}w[n]}, \qquad 1\leq k<128.
$$

The factor of two applies to interior bins of this real-valued record. The DC and Nyquist terms are outside the measured interval. The study also assumes the *periodic* Hann window; a symmetric window uses a different last-sample weight and yields slightly different numbers.

### Readouts

For each window, record the bin of the largest $A_k$ and its amplitude. A second readout divides the squared amplitudes within 2 Hz of $f_0$ by the sum of squared amplitudes over all interior positive bins.

$$
C_2=\frac{\sum_{k: |f_k-f_0|\leq 2} A_k^2}
{\sum_{k=1}^{127} A_k^2}.
$$

The numerator follows the injected tone as it moves between bins. Membership can change when a bin reaches the window boundary. This concentration is a dimensionless ratio for the chosen window and frequency band.[^units]

```mermaid
flowchart TB
    A["Synthesize a unit tone"] --> B["Apply rectangular weights"]
    A --> C["Apply periodic Hann weights"]
    B --> D["Transform on the fixed 1 Hz grid"]
    C --> D
    D --> E["Scale by coherent gain"]
    E --> F["Record peak and concentration"]
```

*Diagram 1. The input, transform grid and reporting rules are shared by both branches.*

## Results

![Window weights and calibrated spectra for the same 37.375 Hz tone.](assets/spectral-leakage.png)

*Figure 1. Panel A compares the sample weights. Panel B shows calibrated positive-bin amplitudes on a decibel scale. The vertical dotted line marks the injected frequency.*

| Input (Hz) | Window | Peak bin (Hz) | Peak amplitude | Within 2 Hz (%) |
| ---: | --- | ---: | ---: | ---: |
| 37.000 | Rectangular | 37 | 1.00000 | 100.000 |
| 37.000 | Periodic Hann | 37 | 1.00000 | 100.000 |
| 37.250 | Rectangular | 37 | 0.90309 | 94.966 |
| 37.250 | Periodic Hann | 37 | 0.96034 | 99.943 |
| 37.375 | Rectangular | 37 | 0.78483 | 91.507 |
| 37.375 | Periodic Hann | 37 | 0.91254 | 99.918 |
| 37.500 | Rectangular | 38 | 0.63959 | 90.073 |
| 37.500 | Periodic Hann | 37 | 0.84883 | 99.910 |

*Table 1. Selected input frequencies from the offset sweep. Positive-bin amplitude and the concentration denominator use the same calibration within each window.*

Both windows recover the expected amplitude at the 37 Hz control. The periodic Hann response also places power in the adjacent bins at that frequency. Those bins lie inside the reporting band, so both concentrations round to 100%.

The illustrated off-grid case puts the largest coefficient at 37 Hz for both windows. The Hann peak is about 0.128 amplitude units higher than the rectangular peak. Its distant bins also decay more rapidly. The figure conveys the distinction between the near-peak width and the response farther from the input frequency.

At 37.5 Hz, the two bins flanking the input are nearly tied. The real cosine includes a negative-frequency component; its leakage, the selected phase and numerical precision affect the small difference between those bins. The experiment keeps a consistent rule of selecting the first maximum in ascending frequency in the event of an exact tie. Either reported bin at half-bin offset has a frequency error of 0.5 Hz.

## Discussion

A calibrated maximum is an interpretable amplitude estimate for the on-grid control, while its response to offset depends on the window. Across the sweep, the rectangular window gives a narrower central response and larger distant coefficients. The Hann taper redistributes more of the response near the input frequency and reduces the loss at the largest sampled bin in these cases.

In an experiment with a nearby weak tone, a wider central response can make the weak component harder to distinguish. For a distant weak tone, lower sidelobes can make it easier to see. These questions require their own two-tone input, spacing, phase and decision rule. The current one-tone sweep gives a calibrated starting point for choosing those conditions.

Taking more samples at the same rate increases the record duration and gives a denser transform grid. Zero padding the existing record yields more frequency evaluation points within the same windowed response. That can improve visualization or peak interpolation. The observation span and the time-domain weights still set the shape of the response.

### Limits of the comparison

The tables are a deterministic enumeration over frequency offset. They represent one duration, one sample rate, two exact window definitions and one input phase. The concentration is reported in a fixed ±2 Hz band around a known signal. A practitioner estimating an unknown frequency would have to choose a band from the data or a prior model.

Adding white noise, nearby tones, a varying phase, or an input whose amplitude changes during the record would define a new experiment. For a power spectral density comparison estimated from noisy segments, report the window energy normalization, segment length, overlap, and the units of the estimate as part of the method.

## Reproducibility

For each input, generate all 256 samples before evaluating the transform. Save the largest interior bin and its amplitude before rounding. Sum squared amplitudes on the full interior grid and then on the subset satisfying the concentration rule. Use the same input frequency when selecting the subset in both branches.

```python
from math import cos, pi

count = 256
frequency = 37.375
samples = [cos(2 * pi * frequency * n / count) for n in range(count)]
periodic_hann = [0.5 - 0.5 * cos(2 * pi * n / count) for n in range(count)]
```

The calculation can use a direct discrete Fourier transform or an FFT with the same unnormalized forward sign convention. Frequency values in the table come from the bin indices, while the illustrated input frequency comes from the cosine model.

## Appendix A. Offset sweep

Each row uses the same phase and sample count. Rectangular and Hann amplitudes use their respective coherent-gain corrections. The power columns report $100 C_2$.

| True f (Hz) | Rect. bin | Rect. amplitude | Rect. power (%) | Hann bin | Hann amplitude | Hann power (%) |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 37.00000 | 37 | 1.00000 | 100.000 | 37 | 1.00000 | 100.000 |
| 37.03125 | 37 | 0.99876 | 99.899 | 37 | 0.99937 | 99.998 |
| 37.06250 | 37 | 0.99443 | 99.602 | 37 | 0.99748 | 99.993 |
| 37.09375 | 37 | 0.98697 | 99.125 | 37 | 0.99434 | 99.986 |
| 37.12500 | 37 | 0.97637 | 98.491 | 37 | 0.98996 | 99.978 |
| 37.15625 | 37 | 0.96265 | 97.725 | 37 | 0.98435 | 99.969 |
| 37.18750 | 37 | 0.94582 | 96.860 | 37 | 0.97753 | 99.960 |
| 37.21875 | 37 | 0.92594 | 95.928 | 37 | 0.96952 | 99.951 |
| 37.25000 | 37 | 0.90309 | 94.966 | 37 | 0.96034 | 99.943 |
| 37.28125 | 37 | 0.87739 | 94.009 | 37 | 0.95002 | 99.935 |
| 37.31250 | 37 | 0.84899 | 93.091 | 37 | 0.93859 | 99.929 |
| 37.34375 | 37 | 0.81807 | 92.247 | 37 | 0.92608 | 99.923 |
| 37.37500 | 37 | 0.78483 | 91.507 | 37 | 0.91254 | 99.918 |
| 37.40625 | 37 | 0.74951 | 90.900 | 37 | 0.89800 | 99.915 |
| 37.43750 | 37 | 0.71236 | 90.449 | 37 | 0.88250 | 99.912 |
| 37.46875 | 37 | 0.67365 | 90.169 | 37 | 0.86610 | 99.911 |
| 37.50000 | 38 | 0.63959 | 90.073 | 37 | 0.84883 | 99.910 |
| 37.53125 | 38 | 0.67944 | 90.164 | 38 | 0.86609 | 99.911 |
| 37.56250 | 38 | 0.71773 | 90.438 | 38 | 0.88250 | 99.912 |
| 37.59375 | 38 | 0.75421 | 90.885 | 38 | 0.89800 | 99.915 |
| 37.62500 | 38 | 0.78868 | 91.488 | 38 | 0.91254 | 99.918 |
| 37.65625 | 38 | 0.82095 | 92.225 | 38 | 0.92608 | 99.923 |
| 37.68750 | 38 | 0.85086 | 93.070 | 38 | 0.93859 | 99.929 |
| 37.71875 | 38 | 0.87827 | 93.990 | 38 | 0.95002 | 99.935 |
| 37.75000 | 38 | 0.90308 | 94.952 | 38 | 0.96034 | 99.943 |
| 37.78125 | 38 | 0.92519 | 95.921 | 38 | 0.96952 | 99.951 |
| 37.81250 | 38 | 0.94455 | 96.859 | 38 | 0.97753 | 99.960 |
| 37.84375 | 38 | 0.96109 | 97.729 | 38 | 0.98435 | 99.969 |
| 37.87500 | 38 | 0.97477 | 98.498 | 38 | 0.98996 | 99.978 |
| 37.90625 | 38 | 0.98553 | 99.132 | 38 | 0.99434 | 99.986 |
| 37.93750 | 38 | 0.99336 | 99.607 | 38 | 0.99748 | 99.993 |
| 37.96875 | 38 | 0.99819 | 99.900 | 38 | 0.99937 | 99.998 |

## References

Harris, F. J. (1978). On the Use of Windows for Harmonic Analysis with the Discrete Fourier Transform. *Proceedings of the IEEE*, 66(1), 51–83. [DOI](https://doi.org/10.1109/PROC.1978.10837)

Welch, P. D. (1967). The Use of Fast Fourier Transform for the Estimation of Power Spectra. *IEEE Transactions on Audio and Electroacoustics*, 15(2), 70–73. [DOI](https://doi.org/10.1109/TAU.1967.1161901)

[^units]: A density estimate would have power per hertz as its unit. Here the numerator and denominator share the same arbitrary power units.
