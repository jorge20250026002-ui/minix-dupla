#include <sys/cdefs.h>
#include "namespace.h"
#include <lib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>

int get_active_proc_list(pid_t *buf, int max)
{
	message m;

	memset(&m, 0, sizeof(m));
	m.m_lc_pm_getprocs.buf = (vir_bytes) buf;
	m.m_lc_pm_getprocs.max = max;

	return _syscall(PM_PROC_NR, PM_GETACTIVEPROCS, &m);
}
