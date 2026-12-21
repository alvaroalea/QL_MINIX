/* listing.c - listing files are not supported in the Minix/QL assembler */
#include "vasm.h"

int produce_listing,listena,listnosyms;
int listformfeed=1,listlinesperpage=40;
listing *first_listing,*last_listing,*cur_listing;

int init_listing(void) { return 1; }
int listing_option(char *arg) { return 0; }
listing *new_listing(source *src) { return NULL; }
void del_last_listing(void) { }
void set_listing(int on) { }
void set_list_title(char *p,int len) { }
void set_listformat(const char *fmtname) { }
void write_listing(char *listname,section *first_section) { }
