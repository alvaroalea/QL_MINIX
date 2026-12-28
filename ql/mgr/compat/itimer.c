/* itimer PID FIRST EVERY: send SIGALRM to PID after FIRST clock ticks (1/50 s) and then every
 * EVERY ticks (0: only once), until PID is gone.  See setitimer() in qlclient.c. */
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>
extern void ql_sleep_ticks();

int main(argc, argv) int argc; char **argv;
{
	int pid, first, every;

	if (argc != 4) return 1;
	pid = atoi(argv[1]); first = atoi(argv[2]); every = atoi(argv[3]);
	if (pid < 2) return 1;
	ql_sleep_ticks(first);
	while (kill(pid, SIGALRM) == 0 && every > 0) ql_sleep_ticks(every);
	return 0;
}
