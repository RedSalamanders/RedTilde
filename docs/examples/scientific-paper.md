---
title: "Sampling intervals and signal recovery"
author:
  - name: "Mira Vale"
    affiliations: ["Signal Processing Laboratory"]
date: "2026-12-16"
keywords: [sampling, signal processing]
running-title: "Sampling intervals"
paper:
  size: A4
  columns: 2
  margins-mm: {top: 22, right: 20, bottom: 22, left: 20}
  column-gap-mm: 6
  body-size-pt: 11
  line-spacing: 1.15
fonts:
  body: serif
  headings: "Libertinus Sans"
  code: monospace
  math: "Libertinus Math"
---

## Abstract

We compare reconstruction error across sampling intervals using a *synthetic* reference waveform.
**Primary outcome.** Each run measures root mean square error $e_{\mathrm{RMS}}$ on a common time grid.
The analysis keeps the waveform, reconstruction method and reporting units consistent across runs.

This second paragraph records the conditions under which the comparison can be reproduced.

## Introduction

Sampling interval determines how often the experiment records the signal. We compare three intervals
in a simulated study.

## Methods

Let $y_i$ be the reference and $\hat y_i$ the reconstruction at the same time. We compute

$$
e_{\mathrm{RMS}} = \sqrt{\frac{1}{n}\sum_{i=1}^{n}(\hat y_i-y_i)^2}.
$$

## Results

| Sampling interval (ms) | RMS error |
| ---: | ---: |
| 2 | 0.02 |
| 4 | 0.04 |
| 8 | 0.09 |

These illustrative values belong to the sample manuscript.

## Discussion

The comparison applies to the simulated waveform and reconstruction method introduced above.
