#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Alvaro Alea
"""
cpm68k.py - where QL_CPM68K is (run as a program, it prints it)

The CAD is built with the tools, libgem and the mouse drivers of
https://github.com/alvaroalea/QL_CPM68K. It is looked for in $CPM68K, in ../.. (this is
extras/cad of it, a git subtree) and in ../QL_CPM68K, next to this project.
"""
import os
import sys

CAD = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PARENT = os.path.dirname(os.path.dirname(CAD))


def valid(d):
    return all(os.path.exists(os.path.join(d, *f)) for f in (('gem', 'tools', 'mkgem.py'), ('tools', 'cpmdisk.py')))


def find():
    env = os.environ.get('CPM68K')
    if env:
        env = os.path.abspath(os.path.expanduser(env))
        if not valid(env):
            raise SystemExit('CPM68K=%s: QL_CPM68K is not there' % env)
        return env
    for d in (PARENT, os.path.join(os.path.dirname(CAD), 'QL_CPM68K')):
        if valid(d):
            return d
    raise SystemExit('QL_CPM68K not found: git clone https://github.com/alvaroalea/QL_CPM68K.git\n'
                     'next to this project, or set CPM68K to its directory')


TOP = find()
# inside QL_CPM68K, its build directory
OUT = os.path.join(PARENT, 'build', 'cad') if valid(PARENT) else os.path.join(CAD, 'build')

if __name__ == '__main__':
    sys.stdout.write(TOP + '\n')
