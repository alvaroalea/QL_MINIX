# Command sets shared by mkroot.sh, mkdisk.sh and mkwin (sourced, not run).
# ROOTCMDS : /bin of the root file system (hard disk image and sQLux floppy directory)
# FLOPPYCMDS: /bin of the 720 KB floppy (FLOPPYBLOCKS-block root; the floppy has no /usr)
# Everything else compiled in build/bin goes to /usr/bin of the WIN image (mkwin).
ROOTCMDS="bad sh ls cat echo cp mv rm mkdir rmdir ln chmod chown pwd date df du ps mount umount sync kill sleep head wc grep more sort ed od dd tar sed cmp diff mkfs fsck login getty passwd stty uname printroot fmap qlrtc qdos"
FLOPPYCMDS="$ROOTCMDS cal whatsnew"
FLOPPYBLOCKS=488
# built here but not user commands (login2, pt: system test programs)
NOTUSR="login2 pt"
