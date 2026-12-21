/* Minix a.out output driver for vasm (m68k).
   Derived from vasm's output_tos.c (c) 2009-2026 Frank Wille.
   "minix"    relocatable object (header 48, struct reloc, 8 char symbols)
   "minixexe" executable as loaded by src/mm/exec.c (GEMDOS relocation table) */

#include "vasm.h"
#include "output_minix.h"
#if defined(OUTMINIX) && defined(VASM_CPU_M68K)
static char *copyright="vasm Minix a.out output module (c) Frank Wille, Volker Barthelmann";

enum { S_T, S_D, S_B };
static section *sections[3];
static utaddr secsize[3], secoffs[3];
static rlist **sorted_rlist;
static int max_relocs_per_atom, strip, stack_size = 0x3000;

#define SECT_ALIGN 2

static int minix_initwrite(section *sec,symbol *sym)
{
  int nsyms = 0,i;

  sections[S_T] = sections[S_D] = sections[S_B] = NULL;
  secsize[S_T] = secsize[S_D] = secsize[S_B] = 0;
  for (; sec; sec=sec->next) {
    if (get_sec_size(sec) > 0 || (sec->flags & HAS_SYMBOLS)) {
      i = get_sec_type(sec);
      if (i<S_TEXT || i>S_BSS) {
        output_error(3,sec->attr);
        i = S_TEXT;
      }
      if (!sections[i]) {
        sec->idx = i;
        sections[i] = sec;
        secsize[i] = (get_sec_size(sec) + SECT_ALIGN-1) / SECT_ALIGN * SECT_ALIGN;
      }
      else
        output_error(7,sec->name);
    }
  }
  max_relocs_per_atom = 1;
  secoffs[S_T] = 0;
  secoffs[S_D] = secsize[S_T];
  secoffs[S_B] = secoffs[S_D] + secsize[S_D];

  for (; sym; sym=sym->next) {
    if (*sym->name!='.' && *sym->name!=' ' && !(sym->flags & VASMINTERN)) {
      if (sym->flags & WEAK)
        output_error(10,sym->name);
      /* only global symbols are written (statics are reached through
         section relocations, and their names would clash after the cut
         to 8 characters); an executable has defined labels only */
      if (exec_out ? (!(sym->flags & COMMON) && sym->type==LABSYM
                      && (sym->flags & EXPORT))
                   : ((sym->flags & EXPORT) || sym->type==IMPORT))
        sym->idx = (unsigned long)nsyms++;
      else
        sym->flags |= VASMINTERN;
    }
    else
      sym->flags |= VASMINTERN;
  }
  return (exec_out && strip) ? 0 : nsyms;
}

static taddr minix_sym_value(symbol *sym)
{
  taddr val = get_sym_value(sym);
  if (exec_out && sym->type==LABSYM && sym->sec!=NULL)
    val += secoffs[sym->sec->idx];
  return val;
}

static void do_relocs(section *asec,taddr pc,atom *a)
{
  rlist *rl = get_relocs(a);
  int rcnt = 0;
  section *sec;

  while (rl) {
    if (exec_out) {
      switch (std_reloc(rl)) {
        case REL_PC:
          checkdefined(rl,asec,pc,a);
          patch_nreloc(a,rl,
                       (minix_sym_value(((nreloc *)rl->reloc)->sym)
                        + nreloc_real_addend(rl->reloc)) -
                       (secoffs[asec->idx] + pc +
                        ((nreloc *)rl->reloc)->byteoffset),1);
          break;
        case REL_ABS:
          checkdefined(rl,asec,pc,a);
          sec = ((nreloc *)rl->reloc)->sym->sec;
          if (!patch_nreloc(a,rl,secoffs[sec?sec->idx:0] +
                            ((nreloc *)rl->reloc)->addend,1))
            break;
          if (((nreloc *)rl->reloc)->size == 32)
            break;
        default:
          unsupp_reloc_error(a,rl);
          break;
      }
    }
    else {
      /* object: the addend is stored in the section contents */
      switch (std_reloc(rl)) {
        case REL_ABS:
        case REL_PC:
          {
            symbol *rs = ((nreloc *)rl->reloc)->sym;
            taddr ad = nreloc_real_addend(rl->reloc);

            /* a label is referenced as section + offset of the label */
            if (rs->type==LABSYM && rs->sec!=NULL)
              ad += get_sym_value(rs);
            patch_nreloc(a,rl,ad,1);
          }
          break;
      }
    }
    rcnt++;
    if (a->type == SPACE)
      break;
    rl = rl->next;
  }
  if (rcnt > max_relocs_per_atom)
    max_relocs_per_atom = rcnt;
}

static void minix_writesection(FILE *f,section *sec)
{
  if (sec) {
    utaddr pc;
    atom *a;

    for (a=sec->first,pc=0; a!=sec->end; a=a->next) {
      pc = fwpcalign(f,a,sec,pc);
      do_relocs(sec,pc,a);
      if (a->type == DATA)
        fwdata(f,a->content.db->data,a->content.db->size);
      else if (a->type == SPACE)
        fwsblock(f,a->content.sb);
      pc += atom_size(a,sec,pc);
    }
    fwalign(f,pc,SECT_ALIGN);
  }
}

static void write_sym(FILE *f,symbol *sym)
{
  struct mnlist n;
  int sect,cls;
  taddr val;

  memset(&n,0,sizeof(n));
  strncpy(n.n_name,sym->name,M_NAMELEN);
  if (strlen(sym->name) > M_NAMELEN)
    output_error(28,sym->name);
  cls = (sym->flags & EXPORT) ? C_EXT : C_STAT;
  switch (sym->type) {
    case LABSYM:
      sect = N_TEXT + sym->sec->idx;
      val = minix_sym_value(sym);
      break;
    case IMPORT:
      cls = C_EXT;
      if (sym->flags & COMMON) { sect = N_COMM; val = get_sym_size(sym); }
      else { sect = N_UNDF; val = 0; }
      break;
    default:
      sect = N_ABS;
      val = get_sym_value(sym);
      break;
  }
  n.n_sclass = (uint8_t)(sect | cls);
  setval(1,n.n_value,4,val);
  fwdata(f,&n,sizeof(n));
}

static void minix_symboltable(FILE *f,symbol *sym)
{
  for (; sym; sym=sym->next)
    if (!(sym->flags & VASMINTERN))
      write_sym(f,sym);
}

static int offscmp(const void *left,const void *right)
{
  return (int)((nreloc *)(*(rlist **)left)->reloc)->byteoffset
         - (int)((nreloc *)(*(rlist **)right)->reloc)->byteoffset;
}

static int get_sorted_rlist(atom *a)
{
  rlist *rl = get_relocs(a);
  int nrel = 0;

  while (rl) {
    if (nrel >= max_relocs_per_atom) {
      max_relocs_per_atom++;
      sorted_rlist = myrealloc(sorted_rlist,max_relocs_per_atom*sizeof(rlist *));
    }
    sorted_rlist[nrel++] = rl;
    rl = rl->next;
  }
  if (nrel > 1)
    qsort(sorted_rlist,nrel,sizeof(rlist *),offscmp);
  return nrel;
}

/* executable: GEMDOS table (first long offset, then byte deltas, 0 ends) */
static int exe_writerelocs(FILE *f,section *sec)
{
  static utaddr lastoffs = ~0;
  int n = 0;

  if (sec) {
    utaddr so = secoffs[sec->idx],pc = 0;
    atom *a;

    for (a=sec->first; a!=sec->end; a=a->next) {
      int nrel,i;

      pc = pcalign(a,pc);
      if ((nrel = get_sorted_rlist(a))) {
        for (i=0; i<nrel; i++) {
          if (std_reloc(sorted_rlist[i])==REL_ABS
              && ((nreloc *)sorted_rlist[i]->reloc)->size==32) {
            utaddr newoffs = so + pc + ((nreloc *)sorted_rlist[i]->reloc)->byteoffset;

            if (lastoffs != ~0) {
              taddr diff = newoffs - lastoffs;

              if (diff < 0)
                ierror(0);
              while (diff > 254) {
                fw8(f,1);
                diff -= 254;
              }
              fw8(f,(uint8_t)diff);
            }
            else
              fw32(f,newoffs,1);
            lastoffs = newoffs;
            n++;
          }
        }
      }
      pc += atom_size(a,sec,pc);
    }
  }
  return n;
}

/* object: struct reloc list of one section */
static void obj_writerelocs(FILE *f,section *sec)
{
  static const uint16_t segs[] = { MS_TEXT,MS_DATA,MS_BSS };
  utaddr pc = 0;
  atom *a;

  if (!sec)
    return;
  for (a=sec->first; a!=sec->end; a=a->next) {
    int nrel,i;

    pc = pcalign(a,pc);
    nrel = get_sorted_rlist(a);
    for (i=0; i<nrel; i++) {
      nreloc *r = (nreloc *)sorted_rlist[i]->reloc;
      symbol *sym = r->sym;
      struct mreloc m;
      int t = -1;

      switch (std_reloc(sorted_rlist[i])) {
        case REL_ABS:
          if (r->size==32) t = R_RELLONG;
          else if (r->size==16) t = R_RELWORD;
          else if (r->size==8) t = R_RELLBYTE;
          break;
        case REL_PC:
          if (r->size==16) t = R_PCRWORD;
          else if (r->size==32) t = R_PCRLONG;
          else if (r->size==8) t = R_PCRBYTE;
          break;
      }
      if (t<0 || r->bitoffset!=0 || r->mask!=DEFMASK) {
        unsupp_reloc_error(a,sorted_rlist[i]);
        continue;
      }
      setval(1,m.r_vaddr,4,pc + r->byteoffset);
      if (sym->type==LABSYM && sym->sec)
        setval(1,m.r_symndx,2,segs[sym->sec->idx]);
      else {
        if (sym->idx > 0x7fff)
          output_error(19,"");
        setval(1,m.r_symndx,2,sym->idx);
      }
      setval(1,m.r_type,2,t);
      fwdata(f,&m,sizeof(m));
    }
    pc += atom_size(a,sec,pc);
  }
}

static int count_relocs(section *sec,int objmode)
{
  utaddr pc = 0;
  int n = 0;
  atom *a;

  if (sec)
    for (a=sec->first; a!=sec->end; a=a->next) {
      rlist *rl;

      pc = pcalign(a,pc);
      for (rl=get_relocs(a); rl; rl=rl->next) {
        if (objmode || (std_reloc(rl)==REL_ABS && ((nreloc *)rl->reloc)->size==32))
          n++;
        if (a->type == SPACE)
          break;
      }
      pc += atom_size(a,sec,pc);
    }
  return n;
}

static void write_output(FILE *f,section *sec,symbol *sym)
{
  struct mexec h;
  int nsyms = minix_initwrite(sec,sym);
  uint32_t total;

  memset(&h,0,sizeof(h));
  h.a_magic[0] = A_MAGIC0;
  h.a_magic[1] = A_MAGIC1;
  setval(1,h.a_text,4,secsize[S_T]);
  setval(1,h.a_data,4,secsize[S_D]);
  setval(1,h.a_bss,4,secsize[S_B]);
  setval(1,h.a_syms,4,nsyms*sizeof(struct mnlist));
  if (exec_out) {
    h.a_cpu = A_CPU_EXEC;
    h.a_flags = A_EXEC;
    h.a_hdrlen = A_SHORTHDR;
    total = secsize[S_T]+secsize[S_D]+secsize[S_B]+stack_size;
    total = (total + 3) & ~3;
    setval(1,h.a_total,4,total);
    fwdata(f,&h,A_SHORTHDR);
  }
  else {
    h.a_cpu = A_CPU_M68K;
    h.a_hdrlen = A_LONGHDR;
    setval(1,h.a_trsize,4,count_relocs(sections[S_T],1)*sizeof(struct mreloc));
    setval(1,h.a_drsize,4,count_relocs(sections[S_D],1)*sizeof(struct mreloc));
    fwdata(f,&h,A_LONGHDR);
  }

  sorted_rlist = mymalloc(max_relocs_per_atom*sizeof(rlist *));
  minix_writesection(f,sections[S_T]);
  minix_writesection(f,sections[S_D]);
  if (exec_out) {
    int n;

    if (nsyms)
      minix_symboltable(f,sym);
    n = exe_writerelocs(f,sections[S_T]);
    n += exe_writerelocs(f,sections[S_D]);
    if (n)
      fw8(f,0);
    else
      fw32(f,0,1);
  }
  else {
    obj_writerelocs(f,sections[S_T]);
    obj_writerelocs(f,sections[S_D]);
    if (nsyms)
      minix_symboltable(f,sym);
  }
  myfree(sorted_rlist);
}

static int output_args(char *p)
{
  if (!strcmp(p,"-s")) {
    strip = 1;
    return 1;
  }
  if (!strncmp(p,"-stack=",7)) {
    stack_size = atoi(p+7);
    return 1;
  }
  return 0;
}

int init_output_minix(char **cp,void (**wo)(FILE *,section *,symbol *),
                      int (**oa)(char *))
{
  *cp = copyright;
  *wo = write_output;
  *oa = output_args;
  unnamed_sections = 1;
  secname_attr = 1;
  return 1;
}

#else

int init_output_minix(char **cp,void (**wo)(FILE *,section *,symbol *),
                      int (**oa)(char *))
{
  return 0;
}
#endif
