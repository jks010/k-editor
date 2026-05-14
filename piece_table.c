#include "piece_table.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static void die(const char *msg) {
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
    size_t len = strlen(s) + 1;
    char *p = xmalloc(len);
    memcpy(p, s, len);
    return p;
}

void piece_free(struct piece *p) {
	free(p->add);
	free(p->original);
	free(p->t->data);
	free(p->t);
	free(p);
}

void add_to_table(struct tableBuf **t, int type, int start, int length) {
	int index = (*t)->table_len;
    (*t)->data = xrealloc((*t)->data, sizeof(struct table) * (index + 1));
	
    (*t)->data[index].type = type;
    (*t)->data[index].start = start;
    (*t)->data[index].length = length;
	(*t)->table_len+=1;
}

void printtable(struct piece *p) {

    printf("print table \n\n");
    printf("type\t\t|\tstart\t|\tlength\n"); 
    for (int i = 0; i < p->t->table_len; i++) {  
        printf("%s|\t%d\t|\t%d\n", p->t->data[i].type == 1 ? "add\t\t" : "original\t" , p->t->data[i].start, p->t->data[i].length);
    }
}

int total_len(struct tableBuf *t) {
    int n = 0;
    for (int i = 0; i < t->table_len; i++)
        n += t->data[i].length;
    return n;
}

void print_table_text(struct piece *p) {
	int text_len = total_len(p->t);
    char *text = xmalloc(sizeof(char)* (text_len + 1));
	int t_index = 0;

    printf("\nadd = %s\n", p->add);
    printf("original = %s\n\n", p->original);

    for (int i = 0; i < p->t->table_len; i++) {

        int start = p->t->data[i].start;
        int len = p->t->data[i].length;
		if (len > 0) {
	        if (p->t->data[i].type == ORIGINAL) {
    	        for (int c = 0; c < len; c++) {
					text[t_index++] = p->original[start++];
            	}
	        } else {
    	        for (int c = 0; c < len; c++) {
					text[t_index++] = p->add[start++];
	            }
	        }
		}

    }
	text[text_len] = '\0';
    printf("%s\n", text);
	free(text);
}

void edit_piece_table(struct piece **p, int position, int add_index, int add_len, enum operation op) {
    int count_len = 0;

   	struct tableBuf *update = xmalloc(sizeof(struct tableBuf));
	update->table_len = 0;
	update->data = NULL;

   	struct table *t = (*p)->t->data; 

    int ch = 0;
    for (ch = 0; ch < (*p)->t->table_len; ch++) {
        count_len += t[ch].length;
        int type = t[ch].type;
        int start = t[ch].start;
        int length = t[ch].length;
        if (count_len >= position) {
            int before_index = count_len - position;
            if (before_index > 0) {
                                        
                int current_piece_index = length - before_index;
				
				current_piece_index+=1;
				before_index-=1;
				
				add_to_table(&update, type, start, current_piece_index);
				if (op == ADD_BUF) {
                	add_to_table(&update, ADD, add_index, add_len);
				} else {
					current_piece_index+=1;
					before_index-=1;
				}
				if (before_index > 0) {
	                add_to_table(&update,type, current_piece_index, before_index); 
				}
            } else {
                        
                add_to_table(&update, type, start, length);
				if (op == ADD_BUF) {
               		add_to_table(&update,ADD, add_index, add_len);
				}
            }
            ch++;
            break;
       
        } else {
            add_to_table(&update, type, start, length);
        }
    }


    for (; ch < (*p)->t->table_len; ch ++) {
        add_to_table(&update, t[ch].type, t[ch].start, t[ch].length);
    }   
    
	free((*p)->t->data);
	free((*p)->t);
	
    (*p)->t = update;
}

struct piece * piece_init(const char *text) {
	struct piece *p = xmalloc(sizeof(*p));
    p->original = xstrdup(text);
	p->t = xmalloc(sizeof(*p->t));
	p->t->table_len = 0;
	p->t->data = NULL;
	add_to_table(&(p->t), ORIGINAL, 0, strlen(text));
	p->add = NULL;

	#ifdef DEBUG
    	printtable(p);
	#endif

	return p;
}

void add_to_piece(struct piece **p, const char *c, int position) {
	int add_index;
	size_t c_len = strlen(c);
	if ((*p)->add == NULL) {
		(*p)->add = xstrdup(c);
		add_index = 0;
	} else {
		add_index = strlen((*p)->add);
		size_t new_len = add_index + c_len + 1;
		(*p)->add = xrealloc((*p)->add, new_len);
		strcat((*p)->add, c);
	}
	edit_piece_table(p, position, add_index, c_len, ADD_BUF);
	#ifdef DEBUG
    	printtable((*p));
	#endif
	
}

void remove_from_piece(struct piece **p, int position) {
	if (total_len((*p)->t) < 1) {
		die("Invalid buffer size to delete");
	}
	edit_piece_table(p, position, 0, 1, DEL_BUF);

	#ifdef DEBUG
    	printtable((*p));
	#endif
}

