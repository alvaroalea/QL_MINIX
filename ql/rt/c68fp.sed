# gcc's soft-float libcalls -> the names rt/softdf.c exports with -DC68FP (and c68 uses)
s/\b__adddf3\b/_dfadd/g
s/\b__subdf3\b/_dfsub/g
s/\b__muldf3\b/_dfmul/g
s/\b__divdf3\b/_dfdiv/g
s/\b__negdf2\b/_dfneg/g
s/\b__floatsidf\b/_dfltodf/g
s/\b__floatunsidf\b/_dfutodf/g
s/\b__fixdfsi\b/_dftol/g
s/\b__fixunsdfsi\b/_dftoul/g
s/\b__extendsfdf2\b/_sftodf/g
s/\b__truncdfsf2\b/_dftosf/g
