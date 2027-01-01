# Command sets shared by mkroot.sh, mkdisk.sh and mkwin (sourced, not run).
# ROOTCMDS : /bin of the root file system (hard disk image and sQLux floppy directory)
# FLOPPYCMDS: /bin of the 720 KB floppy (FLOPPYBLOCKS-block root; the floppy has no /usr)
# Everything else compiled in build/bin goes to /usr/bin of the WIN image (mkwin).
ROOTCMDS="sh ls cat echo cp mv rm mkdir rmdir ln chmod chown pwd date df du ps mount umount sync kill sleep head wc grep more sort ed od dd tar sed cmp diff mkfs fsck login getty passwd stty uname printroot fmap ramsize qlrtc qdos update shutdown"
# The floppy has no room for all of ROOTCMDS (the kernel image takes 230 KB): these are left out.
FLOPPYOUT="diff od du wc"
FLOPPYCMDS=$(for c in $ROOTCMDS; do case " $FLOPPYOUT " in *" $c "*) ;; *) echo -n "$c ";; esac; done)
FLOPPYBLOCKS=452	# 906 sectors is what boot + qlboot + minix_img leave free (the file has 64 bytes more)
# built here but not user commands (login2, pt, bad: system test programs), not in the images
NOTUSR="login2 pt bad c68.elf cpp.elf"	# (the .elf ones are the host's copies with symbols)
