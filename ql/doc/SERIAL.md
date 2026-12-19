# Serial ports

## How it works today (through the QDOS ROM)

`/dev/tty1` = QDOS `ser1`, `/dev/tty2` = `ser2` (`/dev/tty0` is the console).
Everything is in `src/kernel/qlio.c`, in the same task that owns the disk files
and the keyboard, so it uses the same method as the disks: the QDOS traps,
called from user mode, with the whole of Minix waiting while QDOS works.

- Open: `ser<n>[o|e]ir` (`i` ignore handshake, `r` raw; `h` stalls when CTS is
  not wired; a parity letter `o`/`e` only when the line has parity).
- Baud/parity/bits come from the usual `stty` / `sgtty` ioctls
  (`set_uart()`): a change closes and reopens the QDOS channel and sets the
  rate with `MT.BAUD`. **QDOS has one baud rate for both lines**, so the last
  `stty` on either of them wins.
- Input: once per clock tick (50 Hz) the task reads up to 64 bytes per line with
  `IO.FBYTE` (timeout 0) and hands them to the TTY task (`kbdput`). The loop
  stops **before** reading when the driver buffer or the line's input queue is
  nearly full, so nothing is dropped inside Minix: the bytes stay in QDOS' own
  queue and the sender is held back by the handshake or lost in QDOS' queue
  (see the limits below).
- Output: bytes are pushed with `IO.SBYTE` every tick until the QDOS queue is
  full.
- Limits: about 64 x 50 = 3200 bytes/s in, so 19200 baud (1920 B/s) is the
  practical maximum and a slow reader (a program that reads byte by byte) can
  overflow QDOS' small serial queue first. Use 9600 baud or less on a real QL
  unless a test shows more. Real hardware has not been tested; sQLux only has
  the ideal, unthrottled pty (`SER1 = <pty>`).

## Tested in sQLux (`ql/tools/runcmds.py`, `SERPTY=1`)

`SERPTY=1 HOSTCMD='...' tools/runcmds.py minixwin.ini 25 'cmd' ...` connects
`ser1` to a host pty pair (socat); `0:@host` starts `$HOSTCMD` on the other end
(`$SER`). Results:
- `echo x > /dev/tty1` and `head -1 < /dev/tty1`: both directions work.
- ZMODEM, host `sz` -> Minix `rz` (3000 bytes, CRC-32): OK when the host side is
  limited to about 1500 B/s (a pty has no baud rate; unthrottled it overruns
  QDOS' queue and the transfer fails with "Bad CRC" retries, as a real line
  without handshake would).
- ZMODEM, Minix `sz` -> host `rz` (30-byte file): OK, a couple of retries at the start.
- `kermit -l /dev/tty1 -b 9600 -c` (connect mode) against a host that echoes: OK.

## Direct access to the serial hardware with a Hermes: is it worth it?

Background (to be checked against the QL Technical Guide and the Hermes
documentation before any work is started): in the QL the transmitter of both
serial lines is in the ZX8302, but the **receiver and the keyboard are behind the
IPC** (the Intel 8049/8047-family microcontroller), which the 68008 talks to
through a slow bit-banged link in the ZX8302. A Hermes replaces the IPC with a
faster microcontroller and new firmware: same link protocol, better serial
speed/handshake and keyboard handling. QDOS/Minerva already drive it, so
`ser1`/`ser2` get the benefit without extra code.

"Direct" access would mean the kernel talks the IPC protocol itself (reads the
receive buffer, sends the serial commands) instead of calling the ROM.

Pros
- No 50 Hz polling granularity: lower latency, could read the Hermes' own
  buffer in bigger chunks; the ceiling would be the Hermes/link speed
  (19200 baud and above) instead of "64 bytes per tick".
- No dependence on QDOS' small serial queues (fewer overruns at high speed).
- Does not make Minix wait inside QDOS calls.

Cons
- **The IPC is shared with the keyboard**, which Minix still reads through
  QDOS (its keyboard queue, `SV_KEYQ`), and QDOS scans/polls the IPC itself.
  Two masters on the same link need strict locking and the IPC protocol is
  timing critical (loops with interrupts off), at odds with the 50 Hz
  preemption and the QDOS poll list. A mistake loses keys or hangs the
  keyboard.
- Detecting Hermes (an extended IPC command) and handling the 8049 without it
  means two code paths; the Hermes firmware has several versions.
- It cannot be tested in sQLux (the IPC is not emulated at that level); every
  step needs real hardware, with a risk of corrupting QDOS' own state.
- Only the receive side is affected; the transmit side is already direct
  hardware in QDOS and is fine.
- It replaces something that works with something that only helps one
  hardware variant; any other QL (and the Q40/Q68-like emulations, QPC, sQLux)
  would keep using the QDOS path anyway.

Decision: **not worth it for now.** Keep QDOS as the only access path. If more
speed is needed, cheaper steps come first and can be tested without Hermes:
(1) poll the serial queues more often than 50 Hz (a faster poll or a
`MT.LPOLL` routine that only drains the queues), (2) read the queue with one
`IO.FLINE`/`IO.FSTRG` call per tick instead of a byte per call, (3) ask QDOS
for a bigger input queue. Revisit direct IPC access only if measurements on a
real QL with a Hermes show a real limit.
