# Explorando o MINIX 3: System Call `get_active_proc_list()`

Trabalho de Sistemas Operacionais, UERN.
**Dupla:** Jorge [sobrenome] e Ferdinando [sobrenome]

## Sobre o trabalho

Implementamos uma nova chamada de sistema no **MINIX 3.3.0** (arquitetura microkernel), sorteada para a nossa dupla:

> `int get_active_proc_list(pid_t *buf, int max)`: preenche `buf` com os PIDs de todos os processos ativos e retorna a quantidade de PIDs copiados (ou `-1` em caso de erro).

A chamada é tratada pelo **Process Manager (PM)**, que mantém a tabela de processos (`mproc`). Um programa em C (`teste.c`) invoca a função e imprime o resultado no terminal.

## Resultado

**1. Kernel original compilado na VM (validação do ambiente):**

![make build do kernel original](imagens/01-make-build-kernel-original.png)

**2. Sistema reiniciado com o kernel recompilado:**

![uname -a](imagens/02-uname.png)

**3. Programa de teste chamando a nova syscall, comparado com o `ps`:**

![teste e ps](imagens/03-teste-ps.png)

Trecho da saída do programa:

```
Processos ativos: [N]
  PID 107
  ...
  PID 213
  PID 214
  PID 215
  PID 216
  PID [último]
```

Os PIDs 213 a 216 (`sh` e os três `getty`) aparecem no `ps`. Os PIDs menores são servidores do sistema (PM, VFS, etc.), que o `ps` simples não mostra. O último PID da lista é o próprio `./teste`.

## Ambiente

| Item | Valor |
|---|---|
| Host | Windows + Oracle VirtualBox |
| VM | Other/Unknown, 2 GB de RAM, 1 CPU, disco VDI de 8 GB, rede NAT |
| Sistema | MINIX 3.3.0 (`minix_R3.3.0-588a35b.iso`), i386 |
| Código-fonte | branch `R3.3.0` do repositório Stichting-MINIX-Research-Foundation/minix |

## Como reproduzir

### 1. Instalar o MINIX 3 na VM
1. Crie a VM no VirtualBox (tipo *Other/Unknown*, 2 GB de RAM, disco de 8 GB, EFI desmarcado) e insira a ISO na unidade óptica.
2. Dê boot (opção `1`), faça login como `root` e rode `setup`, aceitando os padrões. Confirme a partição com `yes` e escolha a placa de rede com DHCP.
3. Rode `poweroff`, remova a ISO da unidade virtual e ligue a VM de novo.

### 2. Baixar o código-fonte (não vem na instalação)
```sh
cd /usr
curl -L -k -o minix.tar.gz https://codeload.github.com/Stichting-MINIX-Research-Foundation/minix/tar.gz/refs/heads/R3.3.0
gzip -dc minix.tar.gz | tar xf -
mv minix-R3.3.0 src
```
Observação: o `tar` do MINIX pode corromper arquivos na extração (veja `RELATORIO.md`).

### 3. Compilar o kernel original (validação)
```sh
cd /usr/src
make build
reboot
```

### 4. Aplicar as modificações da syscall
Todas as alterações estão detalhadas na seção "Arquivos alterados" abaixo e como patches em `src/patches/`. Os arquivos novos estão em `src/`.

### 5. Recompilar e reiniciar
```sh
cd /usr/src
make build MKUPDATE=yes
reboot
```
O reboot é necessário porque o PM e o kernel só são carregados na memória durante o boot.

### 6. Executar o programa de teste
```sh
cd /root
cc -o teste teste.c
./teste
ps
```

## Como a syscall funciona

```
teste.c
  └─ get_active_proc_list(buf, max)          [libc]
       └─ preenche a mensagem (mess_lc_pm_getprocs) e chama _syscall()
            └─ mensagem IPC para o Process Manager (PM_PROC_NR)
                 └─ tabela de chamadas do PM (table.c) → do_getactiveprocs()  [misc.c]
                      └─ percorre mproc[], coleta mp_pid dos processos em uso
                           └─ sys_datacopy() copia a lista para o buffer do programa
                                └─ resposta ao usuário: quantidade de PIDs
```

## Arquivos alterados

| Arquivo (em `/usr/src/minix/`) | Alteração |
|---|---|
| `include/minix/callnr.h` | `#define PM_GETACTIVEPROCS (PM_BASE + 48)` e `NR_PM_CALLS` de 48 para 49 |
| `include/minix/ipc.h` | struct `mess_lc_pm_getprocs` e o campo `m_lc_pm_getprocs` na union `message` |
| `servers/pm/table.c` | `CALL(PM_GETACTIVEPROCS) = do_getactiveprocs,` |
| `servers/pm/proto.h` | `int do_getactiveprocs(void);` |
| `servers/pm/misc.c` | implementação de `do_getactiveprocs()` |
| `lib/libc/sys/get_active_proc_list.c` | **novo**: wrapper da libc |
| `lib/libc/sys/Makefile.inc` | `get_active_proc_list.c` adicionado ao `SRCS` |

### `ipc.h`
```c
typedef struct {
	vir_bytes buf;
	int max;
	uint8_t padding[48];
} mess_lc_pm_getprocs;
_ASSERT_MSG_SIZE(mess_lc_pm_getprocs);
```
E, dentro da union `message`: `mess_lc_pm_getprocs m_lc_pm_getprocs;`

### `servers/pm/misc.c`
```c
int do_getactiveprocs(void)
{
  pid_t list[NR_PROCS];
  int i, n, r;

  n = 0;
  for (i = 0; i < NR_PROCS; i++) {
    if ((mproc[i].mp_flags & IN_USE) &&
        !(mproc[i].mp_flags & ZOMBIE)) {
      list[n] = mproc[i].mp_pid;
      n++;
    }
  }

  if (n > m_in.m_lc_pm_getprocs.max)
    n = m_in.m_lc_pm_getprocs.max;
  if (n < 0)
    return EINVAL;

  r = sys_datacopy(SELF, (vir_bytes) list, who_e,
    (vir_bytes) m_in.m_lc_pm_getprocs.buf,
    (vir_bytes) (n * sizeof(pid_t)));
  if (r != OK)
    return r;

  return n;
}
```

### `lib/libc/sys/get_active_proc_list.c`
```c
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
```
A compilação gera o aviso `-Wmissing-prototypes` porque não declaramos o protótipo em `unistd.h`. É inofensivo, e o protótipo é declarado no próprio `teste.c`.

### Programa de teste (`teste.c`)
```c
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
```

## Relatório técnico

Fluxo detalhado, desafios encontrados e como foram resolvidos: veja [`RELATORIO.md`](RELATORIO.md).

## Estrutura do repositório

```
.
├── README.md
├── RELATORIO.md
├── src/
│   ├── get_active_proc_list.c
│   ├── teste.c
│   └── patches/        (diffs dos arquivos alterados)
└── imagens/
    ├── 01-make-build-kernel-original.png
    ├── 02-uname.png
    └── 03-teste-ps.png
```
