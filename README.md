# k-editor

`k-editor` is a terminal-based text editor written in C, using **ncurses** for rendering and input handling.

The editor is inspired by minimalist terminal editors such as *kilo* and serves as a learning project focused on editor internals and low-level terminal interaction.

## Goals

This project exists to explore and practice:

- Low-level terminal I/O and rendering
- Cursor positioning, scrolling, and viewport logic
- Text buffer representation and mutation
- Editor state management
- Refactoring monolithic C programs into modular systems

---

## Current features

- Open and edit text files
- Insert and delete characters and lines
- Cursor movement with arrow keys
- Vertical and horizontal scrolling
- Status bar and message bar
- Save to disk (`Ctrl-S`)
- Quit with confirmation on unsaved changes (`Ctrl-Q`)
- Dynamic terminal resize handling

---

## Key bindings

| Key        | Action                |
|------------|-----------------------|
| Arrow keys | Move cursor           |
| Enter      | Insert new line       |
| Backspace  | Delete character      |
| Ctrl-S     | Save file             |
| Ctrl-Q     | Quit editor           |

---

## Build

Dependencies:
- ncurses

Compile:

```sh
make
```

Usage:

```sh
./k-editor [optional-file]
```

## Roadmap

Planned improvements:
- Modularizing the codebase (input, rendering, buffer, editor core)

- Replacing the current row-based buffer with a more efficient structure (gap buffer, piece table, or rope)

- Search and navigation

- Undo / redo support

- Syntax highlighting

