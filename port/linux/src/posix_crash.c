/*
POSIX_CRASH.C

Crash signal reporting for the native Linux build.

Reports SIGSEGV, SIGBUS, SIGILL, SIGFPE, and SIGABRT (signal, registers, top
of the stack, and backtrace) to stderr and debug.txt, then chains to the
handler installed before it or the default action. Installed before main so
early crashes and debug.null_renderer runs are reported, and re-installed after
GL device creation in case a graphics driver installed its own handler.
*/

#include <execinfo.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <ucontext.h>
#include <unistd.h>

static const int crash_signals[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT };
#define CRASH_SIGNAL_COUNT (int)(sizeof(crash_signals) / sizeof(crash_signals[0]))
static struct sigaction previous_actions[CRASH_SIGNAL_COUNT];
/* a crash being reported: a handler chained to that hands the signal back
here (one installed after this file's, which took this file's as its
previous) gets the default action instead of a loop */
static volatile sig_atomic_t crash_chaining = 0;

/* errors.c's: debug.txt (a player sends it; the terminal's lines may be
gone) */
void write_to_error_file(char *string, unsigned char date);

/* a line of a crash report (ending in a newline) to debug.txt too, best
effort: the crash may be in the middle of writing it */
static void crash_debug_line(const char *line)
{
	char text[200];
	size_t length = strcspn(line, "\n");

	if (length > sizeof(text) - 3)
		length = sizeof(text) - 3;
	memcpy(text, line, length);
	memcpy(text + length, "\r\n", 3);
	write_to_error_file(text, 1);
}

static const char *crash_signal_name(int signal_number)
{
	switch (signal_number)
	{
	case SIGSEGV:
		return "segmentation fault";
	case SIGBUS:
		return "bus error";
	case SIGILL:
		return "illegal instruction";
	case SIGFPE:
		return "arithmetic exception";
	case SIGABRT:
		return "abort";
	}
	return "signal";
}

static int crash_signal_index(int signal_number)
{
	int index;

	for (index = 0; index < CRASH_SIGNAL_COUNT; index++)
	{
		if (crash_signals[index] == signal_number)
			return index;
	}
	return -1;
}

/* the report: the signal, the registers, the top of the stack and the
calls, to the terminal and debug.txt */
static void crash_report(int signal_number, siginfo_t *information, void *context)
{
	ucontext_t *ucontext = context;
	char line[200];
	void *frames[48];
	unsigned long pc, frame, stack;
	int count, length;

#if defined(__i386__)
	pc = (unsigned long)ucontext->uc_mcontext.gregs[REG_EIP];
	frame = (unsigned long)ucontext->uc_mcontext.gregs[REG_EBP];
	stack = (unsigned long)ucontext->uc_mcontext.gregs[REG_ESP];
#elif defined(__x86_64__)
	pc = (unsigned long)ucontext->uc_mcontext.gregs[REG_RIP];
	frame = (unsigned long)ucontext->uc_mcontext.gregs[REG_RBP];
	stack = (unsigned long)ucontext->uc_mcontext.gregs[REG_RSP];
#else
	pc = frame = stack = 0;
	(void)ucontext;
#endif
	length = snprintf(line, sizeof(line), "halo-linux: %s (signal %d, code %d) at %p, eip %08lx ebp %08lx esp %08lx\n",
		crash_signal_name(signal_number), signal_number, information ? information->si_code : 0,
		information ? information->si_addr : NULL, pc, frame, stack);
	if (length > 0)
	{
		size_t n = (size_t)length < sizeof(line) ? (size_t)length : sizeof(line) - 1;
		(void)write(STDERR_FILENO, line, n);
	}
	crash_debug_line(line);
	if (stack)
	{
		/* the return address a call through a bad pointer left behind */
		const unsigned *words = (const unsigned *)stack;

		length = snprintf(line, sizeof(line), "halo-linux: stack %08x %08x %08x %08x %08x %08x\n",
			words[0], words[1], words[2], words[3], words[4], words[5]);
		if (length > 0)
		{
			size_t n = (size_t)length < sizeof(line) ? (size_t)length : sizeof(line) - 1;
			(void)write(STDERR_FILENO, line, n);
		}
		crash_debug_line(line);
	}
	count = backtrace(frames, 48);
	backtrace_symbols_fd(frames, count, STDERR_FILENO);
	{
		int index;

		for (index = 0; index < count; index++)
		{
			snprintf(line, sizeof(line), "halo-linux: called from %p\n", frames[index]);
			crash_debug_line(line);
		}
	}
}

/* hands the signal to what handled it before this file's handler, which
is put back: a fault returned from runs its instruction again under it, and
a signal sent (kill, abort's raise) is raised again for it, once this
handler returns */
static void crash_chain(int index, int signal_number, siginfo_t *information, void *context)
{
	struct sigaction previous = previous_actions[index];

	if (crash_chaining)
	{
		/* (back here from the handler chained to: its default ends it) */
		signal(signal_number, SIG_DFL);
		if (!information || information->si_code <= 0)
			raise(signal_number);
		return;
	}
	crash_chaining = 1;
	sigaction(signal_number, &previous, NULL);
	if (previous.sa_flags & SA_SIGINFO)
	{
		if (previous.sa_sigaction)
			previous.sa_sigaction(signal_number, information, context);
	}
	else if (previous.sa_handler == SIG_DFL)
	{
		if (!information || information->si_code <= 0)
			raise(signal_number);
	}
	else if (previous.sa_handler != SIG_IGN)
	{
		previous.sa_handler(signal_number);
	}
	crash_chaining = 0;
}

static void crash_handler(int signal_number, siginfo_t *information, void *context)
{
	int index = crash_signal_index(signal_number);

	if (index < 0)
		return;
	/* (a signal sent, not a fault, that was ignored before: still ignored) */
	if (!crash_chaining && previous_actions[index].sa_handler == SIG_IGN &&
		!(previous_actions[index].sa_flags & SA_SIGINFO) && information && information->si_code <= 0)
	{
		return;
	}
	/* a genuine crash: report it (once), then hand it on */
	if (!crash_chaining)
		crash_report(signal_number, information, context);
	crash_chain(index, signal_number, information, context);
}

static int crash_handler_installed(int signal_number, struct sigaction *current)
{
	return sigaction(signal_number, NULL, current) == 0 && (current->sa_flags & SA_SIGINFO) &&
		current->sa_sigaction == crash_handler;
}

/* install the crash handler for each signal where it is not already installed,
chained to whatever was installed before it */
void posix_crash_install(void)
{
	struct sigaction action, current;
	int index;

	memset(&action, 0, sizeof(action));
	action.sa_sigaction = crash_handler;
	action.sa_flags = SA_SIGINFO | SA_NODEFER;
	sigemptyset(&action.sa_mask);
	for (index = 0; index < CRASH_SIGNAL_COUNT; index++)
	{
		if (crash_handler_installed(crash_signals[index], &current))
			continue;
		previous_actions[index] = current;
		sigaction(crash_signals[index], &action, NULL);
		/* (a handler chained to that jumped out of the signal, instead of
		returning, left the chaining unfinished) */
		crash_chaining = 0;
	}
}

/* install before main so early crashes and debug.null_renderer runs are reported */
__attribute__((constructor))
static void posix_crash_constructor(void)
{
	posix_crash_install();
}
