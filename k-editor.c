#define _DEFAULT_SOURCE
#define _BSD_SOURCE
#define _GNU_SOURCE

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include <ncurses.h>


#define EDITOR_VERSION      "0.0.1"
#define TAB_STOP            4
#define QUIT_CONFIRM_TIMES  1

#define CTRL_KEY(c) ((c) & 0x1f)

enum editorKey {
  BACKSPACE = 127,
  ARROW_LEFT = 1000,
  ARROW_RIGHT,
  ARROW_UP,
  ARROW_DOWN,
  DEL_KEY,
  HOME_KEY,
  END_KEY,
  PAGE_UP,
  PAGE_DOWN
};

typedef struct Row {
  int size;
  int rsize;
  char *chars;
  char *render;
} Row;

typedef struct Editor {
    int cx, cy;
    int rx;

    int rowoff;
    int coloff;
 
    int term_rows;
    int term_cols;

    int numrows;
    Row *rows;

    int dirty;
    char *filename;
  
    char statusmsg[160];
    time_t statusmsg_time;

} Editor;

static Editor E;
  
void die(const char *msg) {
  endwin();
  perror(msg);
  exit(1);
}

static void *xmalloc(size_t n) { 
    void *p = malloc(n);
    if (!p) die("malloc"); 
    return p; 
}

static void *xrealloc(void *p, size_t n) { 
    void *q = realloc(p, n);
    if (!q) die("realloc"); 
    return q; 
}

static char *xstrdup(const char *s) { 
    char *p = strdup(s);
    if (!p) die("strdup"); 
    return p; 
}

void setStatusMessage(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(E.statusmsg, sizeof(E.statusmsg), fmt, ap);
    va_end(ap);
    E.statusmsg_time = time(NULL);
}

static int editorReadKey(void) {
    int c = getch();
    switch (c) {
        case KEY_HOME: return HOME_KEY;
        case KEY_END: return END_KEY;
        case KEY_UP: return ARROW_UP;
        case KEY_DOWN: return ARROW_DOWN;
        case KEY_RIGHT: return ARROW_RIGHT;
        case KEY_LEFT: return ARROW_LEFT;
        case KEY_BACKSPACE: return BACKSPACE;
        case KEY_DC: return DEL_KEY;
	    default: return c;
    }
}

int rowCxToRx(const Row *row, int cx) {
    if (cx > row->size) cx = row->size;
    int rx = 0;
    for (int j = 0; j < cx; j++) {
        if (row->chars[j] == '\t') rx += (TAB_STOP - 1) - (rx % TAB_STOP);

        rx++;
    }
    return rx;
}

void updateRow(Row *row) {
    int tabs = 0;

    for (int j = 0; j < row->size; j++) {
        if (row->chars[j] == '\t') tabs++;
    }

    free(row->render);
    row->render = xmalloc((size_t)row->size + (size_t)tabs*(TAB_STOP - 1) + 1);

    int idx = 0;
    for (int j = 0; j < row->size; j++) {
        if (row->chars[j] == '\t') {
            row->render[idx++] = ' ';
        while (idx % TAB_STOP != 0) row->render[idx++] = ' ';
        } else {
            row->render[idx++] = row->chars[j];
        }
    }
    row->render[idx] = '\0';
    row->rsize = idx;
}

void insertRow(int at, char *s, size_t len) {
    if (at < 0 || at > E.numrows) return;

    E.rows = xrealloc(E.rows, sizeof(Row) * (E.numrows + 1));
    memmove(&E.rows[at + 1], &E.rows[at], sizeof(Row) * (E.numrows - at));

    Row *row = &E.rows[at];
    row->size = (int)len;
    row->chars = xmalloc(len + 1);
    memcpy(row->chars, s, len);
    row->chars[len] = '\0';

    row->rsize = 0;
    row->render = NULL;
    updateRow(row);

    E.numrows++;
    E.dirty = 1;
}

void freeRow(Row *row) {
    free(row->render);
    free(row->chars);
    row->render = NULL;
    row->chars = NULL;
    row->size = row->rsize = 0;
}

void delRow(int at) {
    if (at < 0 || at >= E.numrows) return;
    freeRow(&E.rows[at]);
    memmove(&E.rows[at], &E.rows[at + 1], sizeof(Row) * (size_t)(E.numrows - at - 1));
    E.numrows--;
    E.dirty = 1;
}

static void rowInsertChar(Row *row, int at, int c) {
    if (at < 0 || at > row->size) at = row->size;
    row->chars = xrealloc(row->chars, (size_t)row->size + 2);
    memmove(&row->chars[at + 1], &row->chars[at], row->size - at + 1);
    row->size++;
    row->chars[at] = (char)c;
    updateRow(row);
    E.dirty = 1;
}

static void rowAppendString(Row *row, char *s, size_t len) {
    row->chars = xrealloc(row->chars, (size_t)row->size + len + 1);
    memcpy(&row->chars[row->size], s, len);
    row->size += len;
    row->chars[row->size] = '\0';
    updateRow(row);
    E.dirty = 1;
}

static void rowDelChar(Row *row, int at) {
    if (at < 0 || at >= row->size) return;
    memmove(&row->chars[at], &row->chars[at + 1], row->size - at);
    row->size--;
    updateRow(row);
    E.dirty = 1;
}

static void insertChar(int c) {
    if (E.cy == E.numrows) {
        insertRow(E.numrows, "", 0);
    }
    rowInsertChar(&E.rows[E.cy], E.cx, c);
    E.cx++;
}

void insertNewLine() {
    if (E.cx == 0) {
        insertRow(E.cy, "", 0);
    } else {
        Row *row = &E.rows[E.cy];
        insertRow(E.cy + 1, &row->chars[E.cx], row->size - E.cx);
        row = &E.rows[E.cy];
        row->size = E.cx;
        row->chars[row->size] = '\0';
        updateRow(row);
    }
  
    E.cy++;
    E.cx = 0;
}

static void delChar() {
    if (E.cy == E.numrows) return;
    if (E.cx == 0 && E.cy == 0) return;

    Row *row = &E.rows[E.cy];
    if (E.cx > 0) {
        rowDelChar(row, E.cx - 1);
        E.cx--;
    } else {
        E.cx = E.rows[E.cy - 1].size;
        rowAppendString(&E.rows[E.cy - 1], row->chars, row->size);
        delRow(E.cy);
        E.cy--;
    }
}

char *editorRowsToString(int *buflen) {
    int totlen = 0;

    for (int j = 0; j < E.numrows; j++) {
        totlen += E.rows[j].size + 1;
    }

    *buflen = totlen;

    char *buf = xmalloc(totlen ? totlen : 1);
    char *p = buf;
    for (int j = 0; j < E.numrows; j++) {
        memcpy(p, E.rows[j].chars, E.rows[j].size);
        p += E.rows[j].size;
        *p = '\n';
        p++;
    }

    return buf;
}

void editorOpen(char *filename) {
    free(E.filename);
    E.filename = xstrdup(filename);

    FILE *fp = fopen(filename, "r");
    if (!fp) die("fopen");

    char *line = NULL;
    size_t linecap = 0;
    ssize_t linelen;
    while ((linelen = getline(&line, &linecap, fp)) != -1) {
        while (linelen > 0 && (line[linelen - 1] == '\n' ||
                           line[linelen - 1] == '\r')) {
            linelen--;
        }
        insertRow(E.numrows, line, linelen);
    }

    free(line);
    fclose(fp);
    E.dirty = 0;
}

static char *editorPrompt(const char *prompt) {
    size_t bufsize = 128;
    char *buf = xmalloc(bufsize);

    size_t buflen = 0;
    buf[0] = '\0';

    while (1) {
        setStatusMessage(prompt, buf);
        refreshScreen();


        int c = editorReadKey();
        refresh();
        if (c == DEL_KEY || c == CTRL_KEY('h') || c == BACKSPACE) {
          if (buflen != 0) buf[--buflen] = '\0';
        } else if (c == '\x1b') {
        setStatusMessage("");
        free(buf);
        return NULL;
        } else if (c == '\n') {
            if (buflen != 0) {
                setStatusMessage("");
                return buf;
            }
        } else if (isprint(c)) {
            if (buflen == bufsize - 1) {
                bufsize *= 2;
                buf = xrealloc(buf, bufsize);
            }
            buf[buflen++] = c;
            buf[buflen] = '\0';
        }
    }
}

static void editorSave() {
  if (E.filename == NULL) {
    char *name = editorPrompt("Save as: %s (ESC to cancel)");
    if (!name) {
      setStatusMessage("Save aborted");
      return;
    }
    E.filename = name;
  }

  int len;
  char *buf = editorRowsToString(&len);

  int fd = open(E.filename, O_RDWR | O_CREAT, 0644);
  if (fd != -1) {
    if (ftruncate(fd, len) != -1) {
      if (write(fd, buf, len) == len) {
        close(fd);
        free(buf);
        E.dirty = 0;
        setStatusMessage("%d bytes written to disk", len);
        return;
      }
    }
    close(fd);
  }

  free(buf);
  setStatusMessage("Can't save! I/O error: %s", strerror(errno));
}

void updateWindowSize() {
    getmaxyx(stdscr, E.term_rows, E.term_cols);
    if (E.term_rows < 3) E.term_rows = 3;
    if (E.term_cols < 10) E.term_cols = 10;
}

void clampCursor() {
    if (E.cy < 0) E.cy = 0;
    if (E.cy > E.numrows) E.cy = E.numrows;

    int rowlen = (E.cy < E.numrows) ? E.rows[E.cy].size : 0;
    if (E.cx < 0) E.cx = 0;
    if (E.cx > rowlen) E.cx = rowlen;
}

void editorScroll() {
    clampCursor();
    E.rx = 0;
    if (E.cy < E.numrows) {
        E.rx = rowCxToRx(&E.rows[E.cy], E.cx);
    }

    int screenrows = E.term_rows - 2;
    int screencols = E.term_cols;

    if (E.cy < E.rowoff) E.rowoff = E.cy;
    
    if (E.cy >= E.rowoff + screenrows) E.rowoff = E.cy - screenrows + 1;
    
    if (E.rx < E.coloff) E.coloff = E.rx;

    if (E.rx >= E.coloff + screencols) E.coloff = E.rx - screencols + 1;
}

void editorDrawRows() {
  int screenrows = E.term_rows - 2;
  int screencols = E.term_cols;

  for (int y = 0; y < screenrows; y++) {
    int filerow = y + E.rowoff;

    move(y, 0);
    clrtoeol();

    if (filerow >= E.numrows) {
      if (E.numrows == 0 && y == screenrows / 3) {
        char welcome[128];
        int welcomelen = snprintf(welcome, sizeof(welcome),
                "K-editor %s | Ctrl-S save Ctrl-Q quit",
                EDITOR_VERSION);
        if (welcomelen > screencols) welcomelen = screencols;
        int padding = (screencols - welcomelen) / 2;
        if (padding < 0) padding = 0;
        mvaddnstr(y, padding, welcome, welcomelen);
      } else {
        mvaddch(y, 0, '~');
      }
    } else {
      Row *row = &E.rows[filerow];
      int len = row->rsize - E.coloff;
      if (len < 0) len = 0;
      if (len > screencols) len = screencols;
      if (len > 0) mvaddnstr(y, 0, &row->render[E.coloff], len);
    }
  }
}


void editorDrawStatusBar() {
    int y = E.term_rows - 2;
    int w = E.term_cols;

    attron(A_REVERSE);
    move(y, 0);
    clrtoeol();

    char left[160];
    char right[80];
    int l = snprintf(left, sizeof(left), "%.20s - %d lines %s",
                   E.filename ? E.filename : "[No Name]",
                   E.numrows,
                   E.dirty ? "(modified)" : "");

    int r = snprintf(right, sizeof(right), "%d/%d",
                   (E.numrows == 0) ? 0 : (E.cy + 1),
                   E.numrows);

    if (l > w) l = w;
    mvaddnstr(y, 0, left, l);

    int rx = w - r;
    if (rx < 0) rx = 0;
    if (r > 0 && rx < w) mvaddnstr(y, rx, right, (rx + r <= w) ? r : (w - rx));

    attroff(A_REVERSE);
}

void editorDrawMessageBar() {
  int y = E.term_rows - 1;
  int w = E.term_cols;

  move(y, 0);
  clrtoeol();

  int msglen = strlen(E.statusmsg);
  if (msglen > w) msglen = w;

  if (msglen && time(NULL) - E.statusmsg_time < 5) {
    mvaddnstr(y, 0, E.statusmsg, msglen);
  }
}

void refreshScreen() {
    updateWindowSize();
    editorScroll();

    erase();

    editorDrawRows();
    editorDrawStatusBar();
    editorDrawMessageBar();

    int screenrows = E.term_rows - 2;
    int cy = E.cy - E.rowoff;
    int cx = E.rx - E.coloff;
    if (cy < 0) cy = 0;
    if (cy >= screenrows) cy = screenrows - 1;
    if (cx < 0) cx = 0;
    if (cx >= E.term_cols) cx = E.term_cols - 1;

    move(cy, cx);
    refresh(); 
}


void moveCursor(int key) {
  Row *row = (E.cy >= E.numrows) ? NULL : &E.rows[E.cy];

  switch (key) {
    case ARROW_LEFT:
      if (E.cx != 0) {
        E.cx--;
      } else if (E.cy > 0) {
        E.cy--;
        E.cx = E.rows[E.cy].size;
      }
      break;
    case ARROW_RIGHT:
      if (row && E.cx < row->size) {
        E.cx++;
      } else if (row && E.cx == row->size) {
        E.cy++;
        E.cx = 0;
      }
      break;
    case ARROW_UP:
      if (E.cy != 0) {
        E.cy--;
      }
      break;
    case ARROW_DOWN:
      if (E.cy < E.numrows) {
        E.cy++;
      }
      break;
  }

  row = (E.cy >= E.numrows) ? NULL : &E.rows[E.cy];
  int rowlen = row ? row->size : 0;
  if (E.cx > rowlen) {
    E.cx = rowlen;
  }
}

void processKeyPress() {
  static int quit_times = QUIT_CONFIRM_TIMES;

  int c = editorReadKey();

  switch (c) {
    case '\n':
    case '\r':
      insertNewLine();
      break;

    case CTRL_KEY('q'):
      if (E.dirty && quit_times > 0) {
        setStatusMessage("Unsaved changes. Press Ctrl-Q %d more times to quit.", quit_times);
        quit_times--;
        return;
      }
      endwin();
      exit(0);
      break;

    case CTRL_KEY('s'):
      editorSave();
      break;

    case HOME_KEY:
      E.cx = 0;
      break;

    case END_KEY:
      if (E.cy < E.numrows) {
        E.cx = E.rows[E.cy].size;
      }
      break;

    case BACKSPACE:
    case CTRL_KEY('h'):
    case DEL_KEY:
      if (c == DEL_KEY) moveCursor(ARROW_RIGHT);
      delChar();
      break;

    case PAGE_UP:
    case PAGE_DOWN: {
        int screenrows = E.term_rows - 2;
        if (c == PAGE_UP) {
          E.cy = E.rowoff;
        } else {
          E.cy = E.rowoff + screenrows - 1;
          if (E.cy > E.numrows) E.cy = E.numrows;
        }

        int times = screenrows;
        while (times--) {
          moveCursor(c == PAGE_UP ? ARROW_UP : ARROW_DOWN);
        }
    } break;

    case ARROW_UP:
    case ARROW_DOWN:
    case ARROW_LEFT:
    case ARROW_RIGHT:
      moveCursor(c);
      break;

    case CTRL_KEY('l'):
    case '\x1b':
      break;

    default:
      if (isprint(c) && c < 128) {
          insertChar(c);
      }
      break;
  }

  quit_times = QUIT_CONFIRM_TIMES;
}

void initEditor() {
    memset(&E, 0, sizeof(E));

    updateWindowSize();

    E.cx = 0;
    E.cy = 0;
    E.rx = 0;
    E.rowoff = 0;
    E.coloff = 0;
    E.numrows = 0;
    E.rows = NULL;
    E.dirty = 0;
    E.filename = NULL;
    E.statusmsg[0] = '\0';
    E.statusmsg_time = 0;

}

int main(int argc, char *argv[]) {
    initscr();
    raw();
    noecho();
    keypad(stdscr, TRUE);  
    initEditor();
    
    if (argc >= 2) {
        editorOpen(argv[1]);
    }

    setStatusMessage("HELP: Ctrl-S = save | Ctrl-Q = quit");
    
    while (1) {
        refreshScreen();
        processKeyPress();
    }

    endwin();
    return 0;
}
