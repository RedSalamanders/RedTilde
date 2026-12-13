# Complex native flowcharts

These examples exercise word boundaries in Compose, Source and Split. Check
the end of the heading and the opening word separately. Dictionary results
depend on the installed languages. The deliberate errors below are in English.

## D01 — Words and formatting

We **re**commnd a second review. We recommend a second review.

The edi**to**rs checked a [mispelled word](#d02-two-columns-and-three-rows) and a well-written sentence.
The same term appears as mispelled, **mis**pelled and mis*pel*led.

Correct the first error with F7 and undo it. In Source, the two runs of
letters should be underlined separately. The stars should stay intact.

## D02 Two columns and three rows

| Morning | Evening |
| --- | --- |
| flower | pot |
| note | book |
| quiet | mispelled |

Check that the last word of a cell never joins the next one.

- The last word is rain
- bow starts a new item

> This quotation ends with sun

light begins a new paragraph.

## D03 — Punctuation, accents and scripts

Don't change the editor’s choice. L’observateur n’a pas compté l’oiseau.
Compare café with café. One uses a single accented letter and the other
uses a combining accent. Read the pairs before and after the emoji 🐦.

Check the literal tilde ~ between spaces, the escaped \~ character, and the
struck text ~~old figures~~. No underline should cross a line break.

## D04 — Exclusions

The typo mispelled is prose. The same spelling appears inside
`mispelled`, in the destination of [a correct label](https://example.org/mispelled)
and in the expression $\text{mispelled}=x_i+1$. Only visible prose is checked.

```text
mispelled
recommnd
```

## D05 — A project term

Eldermere is a fictional site. Eldermere appears twice on this line.

Try Ignore Once and then Ignore All. Reopen the document to check the
session behavior. Add the term to your custom dictionary only if you want to
keep it after restarting. Look for eldermere and ELDERMERE with the option
to ignore uppercase words turned off.
