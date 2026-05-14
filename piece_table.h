#ifndef PIECE_TABLE_H
#define PIECE_TABLE_H

#include <stddef.h>

enum operation {
    ADD_BUF = 0,
    DEL_BUF = 1
};

enum keyType {
    ORIGINAL = 0,
    ADD = 1
};

struct table {
    int type;
    int start;
    int length;
};

struct tableBuf {
    struct table *data;
    int table_len;
};

struct piece {
    char *original;
    char *add;
    struct tableBuf *t;
};

struct piece *piece_init(const char *text);
void piece_free(struct piece *p);

void add_to_piece(struct piece **p, const char *c, int position);
void remove_from_piece(struct piece **p, int position);

int total_len(struct tableBuf *t);
void printtable(struct piece *p);
void print_table_text(struct piece *p);

#endif
