# Standalone display math

Open with RichMarkdown and a DxUi build that supports complete-line dollar pairs. In Compose and Split,
the first four sections should show native display equations. Source and F2 show the authored notation.

## Simple and extended formulas

$$x$$

$$\frac{1}{2}+\sqrt[3]{x}$$

## Adjacent equations

$$x^2$$
$$y^2$$

## Containers

> $$\sum_{k=1}^{n}k$$

- $$\sqrt{x^2+y^2}$$

## After a table

| Quantity | Symbol |
| --- | --- |
| Width | w |
$$w^2$$

## Source editing and print

Press F2 on the fraction, change its denominator and apply the edit. Undo and redo it. Repeat with Escape
to cancel. Compare the source and Print Preview with the Compose display. The source keeps each pair of
dollar delimiters. Print Preview uses the native equation geometry.

## Literal controls

Energy $$x$$ stays in this sentence.

$$x$$ and $$y$$ share a sentence.

\$\$x$$

$$x\$$

$$  $$

$$x$$$

`$$x$$`

\[x\]

The [intentional fallback sample](rendering-fallback-cases.md#x13--unsupported-standalone-display) shows
an unsupported command beside a native equation.
