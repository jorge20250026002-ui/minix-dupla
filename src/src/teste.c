#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>

int get_active_proc_list(pid_t *buf, int max);

int main(void)
{
	pid_t lista[256];
	int i, n;

	n = get_active_proc_list(lista, 256);
	if (n < 0) {
		printf("Erro na syscall (retorno = %d)\n", n);
		return 1;
	}

	printf("Processos ativos: %d\n", n);
	for (i = 0; i < n; i++)
		printf("  PID %d\n", (int) lista[i]);

	return 0;
}
