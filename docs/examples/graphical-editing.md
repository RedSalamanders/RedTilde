# Graphical editing

Exercise these examples in Compose and again with Compose active in Split. In Split, use the Source
pane to inspect bytes and Undo or Redo to repeat an operation.

## Caret boundaries

For each `ab` example, place the caret after `b` and press Backspace twice in succession. Both characters
and their formatting disappear, with the caret between the two spaces. Undo restores one character with
its formatting. Repeat with Delete from before `a`. In Source, a single key edits the raw character at the caret.

Before **ab** after.

Before `ab` after.

Before [ab](#café-1) after.

### Title ready for demotion

Press Backspace at the start of the title text to turn it into a paragraph. Undo restores the heading.

Before \# a literal hash and an inline equation $x_i^2$ after. Try arrow movement across the equation.

- [ ] An unchecked task with *emphasis* and ~~strike~~.
  1. Code fences, list prefixes, escape sequences and task brackets are visible in Source.

> A quote with [a reference link][fixture-reference] and **café** after it. Try selecting across the wrapper.

## Keyboard navigation

Narrow the window or make the text larger so this paragraph wraps. Press End on its first
line, then Home. The caret should stay on that displayed line. Try Shift+End to select
to its right edge, then Ctrl+Shift+Down to extend to the paragraph end.

Use Ctrl+Up and Ctrl+Down to move between paragraphs. In **word**, try Ctrl+Backspace
from the end and Ctrl+Delete from the beginning. Undo restores the entire edit, including
the original styling.

Place the caret before First in the next sentence. Ctrl+Right should land just before
the bold letter w. Hold Shift with Ctrl+Right to extend the selection. Use Shift+Page Down
and Shift+Page Up in a small window to extend and contract it across a page.

First **word** in a paragraph.

## Floating tools while reading

Select **careful** in the next sentence, then scroll down to the table while keeping the selection.
Choose Text style from the floating toolbar, apply Heading 1 and undo it. Try Link again, first
with Esc and then with Ctrl+Enter. The current view should stay at the table. Repeat in Split with
linked scrolling on, then off. Use Ctrl+Shift+Y to switch between the two settings.

A careful study.

## Spelling across formatting

With an English dictionary active, check the next line in Compose and in the Source pane of Split.
The first word after Please has a deliberate spelling mistake. Check the word as a whole,
leave the asterisks unmarked and try replacing it with “recommend”. Undo restores the original
text and formatting. The same spelling inside inline code should stay unmarked.

Please **re**commnd this. The token `recommnd` is code.

## Copy a code block

Hover over the example and choose **Copy code**. The icon becomes a check after copying.
You can also put the caret in the block and press Ctrl+Shift+C. Paste in Source to see the
code body and its indentation.

```cpp
if (ready)
    write_report();
```

## Anchor return

Follow the [second Café heading](#caf%C3%A9-1). Use Alt+Left to return to the same selection and scroll
position. In Split, try F6 at the destination before returning. The [missing heading](#no-such-heading)
leaves the document and selection intact. Try collapsing this section in the outline before following the link.
Follow the second heading again and rename its title. Alt+Left leaves the caret on the renamed title.
Undo the rename and follow the link again to get a fresh return to the original selection.

### Café

The first copy of the heading.

### Café

The second copy is the encoded link's destination.

## Table range

Drag from Birch to the empty Description cell beside Pine. Try the same selection with Shift+click or
Shift+Down followed by Shift+Right. Paste a 2×2 block from a spreadsheet, or clear the four cells with Delete.
Use Undo and Redo. Resize the window to wrap the description and repeat with the generated final cell.
Press Escape to clear the range and leave the caret in the active cell.
Click Birch, press Alt+F10 and choose **Select row**. Delete should clear the row contents and
leave the three columns intact. Undo once. Try **Select column** and **Select table** as well.
Both include the header. Check that the generated empty cell beside Fir is included in the table.

Type into a cell and use **+ Row** in the contextual toolbar. Undo the two edits separately,
then redo them. Save a copy and reopen it to check the edited cells, inserted row and original alignment.

| Tree | Name | Description |
| --- | :---: | --- |
| 1 | Birch | A long description that wraps as the editor or the Split pane narrows. |
| 2 | Pine | |
| 3 | Fir |

## Move a column and return to the text

Place the caret in Birch. Open **Table options** and choose **Move column right**.
The header, its alignment and all three names should move together, including Fir
beside the missing last cell. Undo once. Try **Align column right**, then Undo.
Press Tab in Birch to move to its description and Shift+Tab to return.
Press Tab in the final cell to create a row, then undo the row insertion.

## Rapid edits

In the second nested item, put the caret after the exclamation mark.
Press Backspace twice quickly and compare the result with two slow presses.
Undo the edits. Repeat from the opposite direction with Delete.

- Draft
  - First
  - A!
  - Last

Place the caret before “Start” on the next line. Press Ctrl+Shift+Right and
Delete. The remaining word should keep its bold style. Undo once to restore the
text and selection. Repeat with Backspace, then try it in the other view.

Start **here**.

[fixture-reference]: #café-1
