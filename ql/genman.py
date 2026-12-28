#!/usr/bin/env python3
"""genman.py: make doc/man/auto/*.txt, pages for the commands and games that have no hand-written page in doc/man.

The pages come from the documentation of each program: the .6 page of the BSD games (needs groff) and, for the
Minix commands (whose sources have no manual), the first comments and the usage message of the source.
Run it by hand when a source changes: the pages are kept in the repository, so mkman.py does not need groff.
At the end it lists the programs that have no page."""
import glob, os, re, subprocess
os.chdir(os.path.dirname(os.path.abspath(__file__)))
OUT = 'doc/man/auto'
WIDTH = 62
C = '../src/commands/'
G = '../BSDGames/'

root = re.search(r'^NOTUSR="(.*?)"', open('rootcmds.sh').read(), re.M).group(1).split()
files = lambda d: sorted(f for f in os.listdir(d) if os.path.isfile(os.path.join(d, f)) and f not in root)
cmds, games = files('build/bin'), files('build/games')
hand = set()
for f in glob.glob('doc/man/*.txt'):
    hand |= {n.strip() for n in open(f).readline().split(',')}

# --- games: page file (default BSDGames/NAME/NAME.6[.in]) and other names of the page
GPAGE = {'backgammon': 'backgammon/backgammon/backgammon.6.in', 'snake': 'snake/snake/snake.6.in'}
GALIAS = {'bcd': ['morse', 'ppt'], 'backgammon': ['teachgammon']}
# --- commands whose source is not src/commands/NAME.c
SRC = {'sh': None, 'test_bitblit': None}
for t in ('blitbench', 'blitdemo', 'cols', 'mousetest', 'ptytest', 'vdutest'):
    SRC[t] = 'test/%s.c' % t


def write(names, text, origin):
    lines = [l.rstrip().expandtabs(8) for l in text.strip('\n').split('\n')]
    body = '\n'.join(' ' + l if l.startswith('#') else l for l in lines)
    body = re.sub(r'\n{3,}', '\n\n', body)
    open('%s/%s.txt' % (OUT, names[0]), 'w').write('%s\n%s\n\n  (From %s)\n' % (', '.join(names), body, origin))


def groff(path):
    t = open(path, encoding='latin-1').read()
    d = os.path.basename(path).split('.')[0]
    t = t.replace('@hack_dir@', '/usr/games/lib/hack').replace('@pager@', '/bin/more')
    t = re.sub(r'@(\w+?)_dir@', r'/usr/games/lib/\1', t)
    t = re.sub(r'@(\w+?)_(\w*file)@', r'/usr/games/lib/\1.\2', t)
    t = t.replace('@gamesdir@', '/usr/games').replace('@docdir@', 'BSDGames')
    left = re.findall(r'@\w+@', t)
    if left: print('genman: %s: not replaced: %s' % (path, left))
    r = subprocess.run(['groff', '-t', '-mandoc', '-Tascii', '-P-cbou', '-rLL=%dn' % WIDTH, '-rLT=%dn' % WIDTH, '-rHY=0'],
                       input=t.encode('latin-1'), stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=True).stdout.decode()
    # not the header and the footer of the page
    return re.sub(r'\A\s*\S+\(\d\).*\n', '', r).rstrip().rsplit('\n', 1)[0]


def strings(t):
    """The string literals of the C source, the adjacent calls of std_err() included."""
    return [bytes(s, 'latin-1').decode('unicode_escape') for s in re.findall(r'"((?:[^"\\\n]|\\.)*)"', re.sub(r'/\*.*?\*/', '', t, flags=re.S))]


# The comments that document the command (most are history or notes for whoever compiles it): the first line to
# take ('' = all) and the line where the documentation ends (both are regular expressions).
BODY = {n: ('', None) for n in """backup blitbench blitdemo btoa cols cpdir expand fix fold gather machine man mousetest
    pretty ptytest qdos qlrtc readall readfs treecmp vdutest vol width""".split()}
BODY.update({
    'cron': (r'Cron is', r'Version'),
    'atrun': (r'atrun scans', r'\W*-{9}'),
    'badblocks': (r'This program', None),
    'compress': (r'Inputs:', r'Algorithm:'),
    'cpdir': (r'Use "cpdir', r'Work yet'),
    'diff': (r"Poor man", r'- Bug fixes'),
    'find': (r'Differences', r'Please'),
    'fix': (r'Notes', None),
    'grep': (r'Grep searches', r'External'),
    'last': (r'Last\(1\) searches', None),
    'look': (r'Looks for', None),
    'modem': (r'Exit:', r'Version'),
    'pretty': (r'This program', None),
    'printroot': (r'This program', r'9 Dec'),
    'ps': (r'Most fields', None),
    'recover': (r'Unlike', None),
    'sort': (r'\[opts\]', None),
    'strings': (r'Flags:', r'P\.S\.'),
    'tr': (r'c: take', None),
    'test': (r'Grammar', r'Author'),
    'users': (r'A simple', r'See last'),
    'uud': (r'Uud --', r'From'),
    'uue': (r'Uue --', r'Slightly'),
    'who': (r'The user', r'Usage'),
    'write': (r'-c Read', r'Version'),
})
# Usage messages that cannot be read from the source as they are.
USAGE = {
    'chown': ['Usage: chown owner[.group] file ...'], 'chgrp': ['Usage: chgrp group file ...'],
    'compress': ['Usage: compress [-dfvcV] [-b maxbits] [file ...]'],
    'cut': ["Usage: cut [-f{args} [-i] [-d'x']]|[-c{args}] [filename [...]]"],
    'expand': [], 'fold': [], 'paste': ['Usage: paste [-s] [-d<delimiter>] file1 file2 ...'],
    'find': ['Usage: find path-list predicate-list'], 'ls': ['Usage: ls -%s [file ...]'],
    'more': ['Usage: more [-dfln] [+linenum | +/pattern] name1 name2 ...'],
    'mknod': ['Usage: mknod name c major minor', '       mknod name b major minor size_in_blocks'],
    'tsort': ['Usage: tsort [infile] [outfile]'], 'width': [],
}
TITLE = {'crc': 'crc - compute checksum', 'more': 'more - show a file page by page', 'find': 'find - look for files satisfying a predicate',
         'fix': 'fix - update a file from a list of differences: fix file difflist', 'paste': 'paste - laminate files',
         'machine': 'machine - print or test the machine name', 'tsort': 'tsort - topological sort of the output of lorder',
         'cpdir': 'cpdir - copy a directory', 'cron': 'cron - clock daemon', 'last': 'last - display the login history'}


def comment(c):
    """Lines of a C comment, without the stars."""
    ls = [l.expandtabs(8) for l in ('  ' + c[2:-2]).split('\n')]
    ls = [re.sub(r'^(\s*)\*+(?=\s|$)', lambda m: ' ' * len(m.group()), l) for l in ls]
    return [re.sub(r'\s+\*$', '', l).rstrip() for l in ls]


def command(n):
    path = SRC.get(n, C + n + '.c')
    if not path: return None
    t = open(path, encoding='latin-1').read()
    head = re.split(r'^#\s*(?:include|define|if)', t, maxsplit=1, flags=re.M)[0]
    head = re.findall(r'/\*.*?\*/', head, re.S)
    title, doc = '', []
    if head:
        c = comment(head[0])
        while c and not c[0].strip(): c.pop(0)
        title = re.split(r'\s+(?:Co-)?Authors?\s*:', c[0] if c else '')[0].strip(' :.')
        doc = c[1:]
        for h in head[1:]: doc += [''] + comment(h)
        if path.startswith('test/'):	# our test programs: the comment is "name [arguments]: text"
            doc = [re.sub(r'^\s*%s\b' % n, '  ' + n, c[0])] + c[1:]
            title = n + ' - test program of Minix/QL'
    body = []
    if n in BODY:
        first, last = BODY[n]
        i = next((i for i, l in enumerate(doc) if l.strip() and re.match(r'\s*' + first, l)), None)
        assert i is not None, (n, doc)
        j = next((j for j in range(i, len(doc)) if last and re.match(r'\s*' + last, doc[j])), len(doc))
        body = doc[i:j]
        while not body[-1].strip(): body.pop()
    use = []
    for s in strings(t):
        if re.match(r'\s*usage', s, re.I):
            for l in s.replace('%s', n, 1).rstrip().split('\n'):
                if l.strip() and l not in use: use.append(l)
    if n in USAGE:
        use = USAGE[n]
        if n == 'ls': use = [use[0] % re.search(r'define\s+VALID_FLAGS\s+"([^"]*)"', t).group(1)]
    if not use and not body: return None
    out = [TITLE.get(n, title)] + ([''] + ['  ' + l for l in use] if use else []) + ([''] + fold(body) if body else [])
    return '\n'.join(out), path


def fold(lines):
    """Move the block to column 2 and fill again the paragraphs if some line is too long."""
    ind = min(len(l) - len(l.lstrip()) for l in lines if l.strip())
    lines = ['  ' + l[ind:] if l.strip() else '' for l in lines]
    if max(map(len, lines)) <= WIDTH: return lines
    big = max(map(len, lines))
    # tables, grammars and commands with their explanation stay as they are
    raw = lambda l: re.search(r'# | #|::=|[^\s.] {4,}\S', l.strip()) and not re.match(r'\s*-\w.{0,24}? {3,}\S', l)
    indent = lambda l: len(l) - len(l.lstrip())
    r = []
    i = 0
    while i < len(lines):
        l = lines[i]; i += 1
        if not l or raw(l): r.append(l); continue
        m = re.match(r'\s*([A-Z]+\s+- |-\S*( \S+)?|\d+\.|\S+:|[A-Z]+)\s*(?<=\s)-?\s*(?=\S)', l)	# "-x   text": the rest goes below the text
        h = m.end() if m and m.end() - indent(l) < 26 and (m.group(1)[-2:] == '- ' or m.group(1)[0] in '-0123456789' or '  ' in m.group().lstrip()) else indent(l)
        words = l[h:].split()
        last = l
        # the next line is the same paragraph if its first word did not fit in this one
        while i < len(lines) and lines[i] and indent(lines[i]) == h and not raw(lines[i]) and not re.match(r'\s*(-\w|\d+\.|[A-Z]+\s+-) ', lines[i]) \
                and len(last) + 1 + len(lines[i].split()[0]) > big - 9:
            last = lines[i]; words += last.split(); i += 1
        if last is l and len(l) <= WIDTH: r.append(l); continue
        cur = l[:h].ljust(h) if l[:h].strip() else ' ' * h
        start = True
        for w in words:
            if not start and len(cur) + 1 + len(w) > WIDTH: r.append(cur); cur = ' ' * h; start = True
            cur += w if start else ' ' + w
            start = False
        r.append(cur)
    return r


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    for f in glob.glob(OUT + '/*.txt'): os.unlink(f)
    done = set(hand)
    for g in games:
        p = next((x for x in (G + GPAGE.get(g, '-'), G + '%s/%s.6' % (g, g), G + '%s/%s.6.in' % (g, g)) if os.path.exists(x)), None)
        if p and g not in done:
            names = [g] + GALIAS.get(g, [])
            write(names, groff(p), p[3:]); done |= set(names)
    for n in cmds:
        r = None if n in done else command(n)
        if r: write([n] + (['['] if n == 'test' else []), r[0], r[1].replace('../', '') if r[1].startswith('../') else 'ql/' + r[1]); done.add(n)
    for d, l in (('commands', cmds), ('games', games)):
        print('%s without a page: %s' % (d, ' '.join(n for n in l if n not in done) or 'none'))
