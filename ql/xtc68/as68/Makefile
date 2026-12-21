# host test build of the Minix as68
SRC = cbuf.c gen.c lex.c main.c ops.c opt.c parse.c pass.c scan.c sym.c cross.c minixobj.c
as68: $(SRC)
	gcc -O1 -w -DMINIX -DMINIXOBJ -DLABELDIFF -DHOST_LITTLE_ENDIAN -I. -Ihost -o ../../build/host/as68 $(SRC)
