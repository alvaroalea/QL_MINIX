#This shell script installs new binaries, changing sizes and modes
#Call: fixbin src_dir dst_dir
#Example: fixbin /usr/src/commands/bin /bin

#Check for args
case $# in
2) ;;
*) echo Usage: $0 src_dir dst_dir
   exit 1
   ;;
esac

src=$1
dst=$2
if test -d $src; then : ; else echo $src is not a directory; exit 1; fi
if test -d $dst; then : ; else echo $dst is not a directory; exit 1; fi

#Is dst dir writable?
date >$dst/$$
if test -r $dst/$$
   then :
   else echo $0: $dst is not writable
        exit 1
fi

#Is this script running as superuser?
if chown bin $dst/$$ >/dev/null 2>&1
   then rm $dst/$$
   else echo You must be superuser to run $0
	rm $dst/$$
	exit 1
fi
	
#Copy all the files into position if needed
if test $src = $dst
   then :			# e.g., $0 /bin /bin
   else cd $src
	cp * $dst
fi
	
#Set owner
cd $dst
chown bin *

#The following files are setuid root
chown root $dst/at
chown root $dst/df
chown root $dst/login
chown root $dst/mv
chown root $dst/passwd
chown root $dst/recover
chown root $dst/su

chmod 4755 $dst/at
chmod 4755 $dst/df
chmod 4755 $dst/login
chmod 4755 $dst/mv
chmod 4755 $dst/passwd
chmod 4755 $dst/recover
chmod 4755 $dst/su

#Increase default stack size from 8K to more for selected programs
#(Minix/QL: the stack+heap size of every command is chosen when it is linked,
# see ql/build_cmds.sh, so there is nothing to chmem here)

# remove old linked files and make new ones
rm -rf chip uncompress zcat ex vi
ln machine chip
ln compress uncompress
ln compress zcat
test -f elvis && ln elvis ex
test -f elvis && ln elvis vi
