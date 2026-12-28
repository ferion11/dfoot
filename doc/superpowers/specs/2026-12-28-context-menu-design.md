# Context menu, and answering questions with the mouse

Status: approved by the maintainer on 2026-12-28.

## Why

With the hand already on the mouse, copying, pasting and answering "close the
window?" should not need the keyboard. urxvt has this in its `selection-popup`
extension, which is the model.

## Context menu

- `Control+BTN_RIGHT` opens it (`context-menu` in `[mouse-bindings]`; can be
  changed or disabled). `select-extend-character-wise` had that binding, and
  is no longer bound by default.
- It opens even when the application uses the mouse, like in urxvt.
- Entries: copy to the clipboard, paste the clipboard, paste the primary
  selection, newlines to spaces, shell quote; open link, only when the
  selection is one. Unavailable entries are dimmed.
- "The selection" is what is selected in the terminal or, without that, the
  primary selection if dfoot owns it.
- Newlines to spaces and shell quote replace the *primary selection*, ready to
  be pasted. The text on the screen does not change; it is unselected, since
  it is not the selection anymore.
- Click an entry, or hold the button, drag, and release. Escape, a click
  outside, or losing the keyboard focus closes it.

Not included: urxvt's rot13, perl, unicode, URI, vi and number entries.

## Questions

Closing several tabs, and pasting, are answered by clicking on *Yes* or *No*;
the keys still work. Clicks elsewhere on the terminal do nothing: they used to
reach the application behind the question.

## Approaches

- **Drawn in the existing overlay surface (chosen)**: like the questions; one
  mechanism for both. It cannot extend outside the window.
- `xdg_popup`: can extend outside the window, but needs its own surface, grab,
  scaling and input handling, for little gain in a terminal.
- An external program (`fuzzel`, `wofi`): one more dependency, and it does not
  open at the pointer.
