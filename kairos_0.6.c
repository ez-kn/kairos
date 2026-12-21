/* ==================================================================
   KAIROS 0.7 - linguagem de script em portugues, escrita em C
   UM arquivo, UM programa. Funciona em Android (Termux), Linux e Windows.
   Termux/Linux:  cc -O2 kairos.c -o kairos -lm -pthread -ldl
   Opcoes extras: --baixar (internet), --bloquear, --instalar NOME, --bibliotecas
   Windows (MinGW/w64devkit):
      gcc -O2 kairos.c -o kairos.exe -lws2_32 -liphlpapi -lpsapi -lshell32 -ladvapi32 -lgdi32 -lcomdlg32
   Rodar:     ./kairos programa.kai          (Windows: kairos programa.kai)
   Opcoes (desligadas por padrao, por seguranca):
              --nativo   libera biblioteca/chamar_nativa/iniciar_processo (ou: permitir nativo no programa)
              --apagar   libera o comando apagar
              --tudo     libera os dois
   ================================================================== */
#define _GNU_SOURCE
#ifdef _WIN32
#define __USE_MINGW_ANSI_STDIO 1
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <ctype.h>
#include <math.h>
#include <time.h>
#include <errno.h>
#include <limits.h>
#include <setjmp.h>
#include <signal.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <commdlg.h>
#else
#include <pthread.h>
#include <ifaddrs.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sched.h>
#include <dlfcn.h>
#endif
/* ---------- compatibilidade com Windows (MinGW): funcoes no estilo POSIX ---------- */
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <process.h>
#undef R_OK
#undef W_OK
#undef X_OK
#undef F_OK
#define F_OK 0
#define R_OK 4
#define W_OK 2
#define X_OK 0
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
#undef usleep
#undef useconds_t
#define useconds_t unsigned long long
#define usleep(us) Sleep((DWORD)(((unsigned long long)(us)) / 1000))
#define popen _popen
#define pclose _pclose
#define stat _stat64
#define mkdir(p, m) _mkdir(p)
#define KAI_HOME() (getenv("HOME") ? getenv("HOME") : getenv("USERPROFILE"))
#define KAI_SEP2 '\\'
#define KAI_ROOT_DRIVE(t) ((t)[1] == ':' && !(t)[2])
static long kai_random(void) { return ((long)rand() << 15) ^ (long)rand(); }
#define random() kai_random()
#define srandom(s) srand(s)
#undef RAND_MAX
#define RAND_MAX 1073741823
static int kai_lstat(const char *p, struct _stat64 *st) {
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(p, &fd);
    if (h == INVALID_HANDLE_VALUE) return _stat64(p, st);
    FindClose(h);
    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
        (fd.dwReserved0 == IO_REPARSE_TAG_SYMLINK || fd.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT)) return -1;
    return _stat64(p, st);
}
#define lstat(p, s) kai_lstat(p, s)
static char *kai_realpath(const char *p, char *out) {
    if (access(p, 0) != 0 || !_fullpath(out, p, PATH_MAX)) return NULL;
    for (char *q = out; *q; q++) if (*q == '\\') *q = '/';
    return out;
}
#define realpath(p, o) kai_realpath(p, o)
static int kai_getppid(void) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32 e;
    e.dwSize = sizeof e;
    int r = 0;
    DWORD me = GetCurrentProcessId();
    if (Process32First(s, &e)) do { if (e.th32ProcessID == me) { r = (int)e.th32ParentProcessID; break; } } while (Process32Next(s, &e));
    CloseHandle(s);
    return r;
}
#define getppid() kai_getppid()
static int kai_euid(void) { return IsUserAnAdmin() ? 0 : 1000; }
#define getuid() kai_euid()
#define geteuid() kai_euid()
#define PRIO_PROCESS 0
static int kai_getpriority(int w, int id) {
    (void)w; (void)id;
    switch (GetPriorityClass(GetCurrentProcess())) {
        case IDLE_PRIORITY_CLASS: return 19;
        case BELOW_NORMAL_PRIORITY_CLASS: return 10;
        case ABOVE_NORMAL_PRIORITY_CLASS: return -5;
        case HIGH_PRIORITY_CLASS: return -10;
        case REALTIME_PRIORITY_CLASS: return -20;
        default: return 0;
    }
}
static int kai_setpriority(int w, int id, int nice) {
    (void)w; (void)id;
    DWORD c = nice >= 15 ? IDLE_PRIORITY_CLASS : nice >= 5 ? BELOW_NORMAL_PRIORITY_CLASS : nice > -3 ? NORMAL_PRIORITY_CLASS :
              nice > -8 ? ABOVE_NORMAL_PRIORITY_CLASS : HIGH_PRIORITY_CLASS;
    return SetPriorityClass(GetCurrentProcess(), c) ? 0 : -1;
}
#define getpriority(w, i) kai_getpriority(w, i)
#define setpriority(w, i, n) kai_setpriority(w, i, n)
typedef unsigned long long cpu_set_t;
#define CPU_SETSIZE 64
#define CPU_ZERO(s) (*(s) = 0ULL)
#define CPU_SET(i, s) (*(s) |= (1ULL << (i)))
#define CPU_ISSET(i, s) (((*(s)) >> (i)) & 1ULL)
static int sched_getaffinity(int pid, size_t sz, cpu_set_t *m) {
    (void)pid; (void)sz;
    DWORD_PTR pm, sm;
    if (!GetProcessAffinityMask(GetCurrentProcess(), &pm, &sm)) return -1;
    *m = (unsigned long long)pm;
    return 0;
}
static int sched_setaffinity(int pid, size_t sz, const cpu_set_t *m) {
    (void)pid; (void)sz;
    return SetProcessAffinityMask(GetCurrentProcess(), (DWORD_PTR)*m) ? 0 : -1;
}
#define _SC_NPROCESSORS_ONLN 1
#define _SC_NPROCESSORS_CONF 2
static long kai_sysconf(int n) { (void)n; SYSTEM_INFO si; GetSystemInfo(&si); return (long)si.dwNumberOfProcessors; }
#define sysconf(n) kai_sysconf(n)
struct kai_rlimit { unsigned long long rlim_cur, rlim_max; };
#define rlimit kai_rlimit
#define RLIM_INFINITY (~0ULL)
#define RLIMIT_AS 1
#define RLIMIT_NOFILE 2
#define RLIMIT_NPROC 3
#define RLIMIT_STACK 4
static int kai_getrlimit(int r, struct kai_rlimit *rl) {
    if (r == RLIMIT_AS) { MEMORYSTATUSEX m; m.dwLength = sizeof m; if (!GlobalMemoryStatusEx(&m)) return -1; rl->rlim_cur = m.ullTotalVirtual; return 0; }
    if (r == RLIMIT_NOFILE) { rl->rlim_cur = (unsigned long long)_getmaxstdio(); return 0; }
    return -1;
}
#define getrlimit(r, p) kai_getrlimit(r, p)
struct kai_utsname { char sysname[65], release[65], machine[65]; };
#define utsname kai_utsname
static int kai_uname(struct kai_utsname *u) {
    typedef LONG (WINAPI *RtlGV)(OSVERSIONINFOW *);
    memset(u, 0, sizeof *u);
    strcpy(u->sysname, "Windows");
    OSVERSIONINFOW vi;
    memset(&vi, 0, sizeof vi);
    vi.dwOSVersionInfoSize = sizeof vi;
    HMODULE h = GetModuleHandleA("ntdll.dll");
    RtlGV f = h ? (RtlGV)(void *)GetProcAddress(h, "RtlGetVersion") : NULL;
    if (f && f(&vi) == 0) snprintf(u->release, sizeof u->release, "%lu.%lu.%lu", (unsigned long)vi.dwMajorVersion, (unsigned long)vi.dwMinorVersion, (unsigned long)vi.dwBuildNumber);
    else strcpy(u->release, "?");
    SYSTEM_INFO si;
    GetNativeSystemInfo(&si);
    strcpy(u->machine, si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64 ? "x86_64" :
                       si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64 ? "arm64" :
                       si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL ? "x86" : "desconhecida");
    return 0;
}
#define uname(u) kai_uname(u)
struct ifaddrs { struct ifaddrs *ifa_next; char *ifa_name; unsigned ifa_flags; struct sockaddr *ifa_addr; };
static int getifaddrs(struct ifaddrs **out) {
    ULONG sz = 15000, fl = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    IP_ADAPTER_ADDRESSES *aa = malloc(sz);
    if (!aa) return -1;
    ULONG r = GetAdaptersAddresses(AF_INET, fl, NULL, aa, &sz);
    if (r == ERROR_BUFFER_OVERFLOW) { free(aa); aa = malloc(sz); if (!aa) return -1; r = GetAdaptersAddresses(AF_INET, fl, NULL, aa, &sz); }
    if (r != NO_ERROR) { free(aa); return -1; }
    struct ifaddrs *head = NULL, **tail = &head;
    for (IP_ADAPTER_ADDRESSES *a = aa; a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp) continue;
        for (IP_ADAPTER_UNICAST_ADDRESS *u = a->FirstUnicastAddress; u; u = u->Next) {
            if (u->Address.lpSockaddr->sa_family != AF_INET) continue;
            struct ifaddrs *e = calloc(1, sizeof *e);
            struct sockaddr_in *s = malloc(sizeof *s);
            if (!e || !s) continue;
            memcpy(s, u->Address.lpSockaddr, sizeof *s);
            e->ifa_addr = (struct sockaddr *)s;
            e->ifa_flags = a->IfType == IF_TYPE_SOFTWARE_LOOPBACK ? 8 : 0;
            *tail = e; tail = &e->ifa_next;
        }
    }
    free(aa);
    *out = head;
    return 0;
}
static void freeifaddrs(struct ifaddrs *p) { while (p) { struct ifaddrs *n = p->ifa_next; free(p->ifa_addr); free(p); p = n; } }
#define RTLD_NOW 0
#define RTLD_LOCAL 0
#define dlopen(p, f) ((void *)LoadLibraryA(p))
#define dlsym(h, n) ((void *)GetProcAddress((HMODULE)(h), (n)))
#define dlclose(h) FreeLibrary((HMODULE)(h))
static const char *kai_dlerror(void) { static char b[96]; snprintf(b, sizeof b, "erro do Windows %lu", (unsigned long)GetLastError()); return b; }
#define dlerror() kai_dlerror()
/* inicia um programa sem shell, sem janela, com entrada/saida em NUL */
static int kai_spawn(char *const av[], long long *pid, void **h) {
    char cmd[8192];
    size_t n = 0;
    cmd[0] = 0;
    for (int i = 0; av[i]; i++) {
        const char *a = av[i];
        int precisa = !*a || strpbrk(a, " \t\"") != NULL;
        if (n + strlen(a) * 2 + 4 >= sizeof cmd) return 0;
        if (i) cmd[n++] = ' ';
        if (!precisa) { size_t L = strlen(a); memcpy(cmd + n, a, L); n += L; }
        else {
            int bs = 0;
            cmd[n++] = '"';
            for (const char *p = a; *p; p++) {
                if (*p == '\\') { bs++; cmd[n++] = '\\'; }
                else if (*p == '"') { for (int k = 0; k <= bs; k++) cmd[n++] = '\\'; cmd[n++] = '"'; bs = 0; }
                else { bs = 0; cmd[n++] = *p; }
            }
            for (int k = 0; k < bs; k++) cmd[n++] = '\\';
            cmd[n++] = '"';
        }
        cmd[n] = 0;
    }
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE nul = CreateFileA("NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    STARTUPINFOA si;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = si.hStdOutput = si.hStdError = nul;
    PROCESS_INFORMATION pi;
    fflush(NULL);
    BOOL ok = CreateProcessA(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    if (!ok) return 0;
    CloseHandle(pi.hThread);
    *pid = (long long)pi.dwProcessId;
    *h = pi.hProcess;
    return 1;
}
static int kai_pid_vivo(long long pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, (DWORD)pid);
    if (!h) return 0;
    DWORD w = WaitForSingleObject(h, 0);
    CloseHandle(h);
    return w == WAIT_TIMEOUT;
}
#else
#define KAI_HOME() getenv("HOME")
#define KAI_SEP2 '/'
#define KAI_ROOT_DRIVE(t) 0
#endif


#define VERSAO "0.7"
static int g_modo_teste = 0, g_verificar = 0, g_repl = 0, g_codigo_saida = 0, g_testes_ok = 0, g_testes_falhas = 0;
static int g_permitir_nativo = 0, g_permitir_apagar = 0, g_permitir_baixar = 0, g_bloquear = 0, g_pedidos = 0;
static const char *g_prog = NULL;
static int g_argc = 0, g_prog_i = 0;
static char **g_argv = NULL;
#define TXT 512
#define NOMEMAX 96
#define MAXTOK 160
#define LINHAMAX 4096
#define ARENA (LINHAMAX + MAXTOK + 16)
#define MAXLIN 2000000
#define MAXGLOB 200000
#define MAXLOCAL 8192
#define MAXPROF 1000
#define MAXLACOS 8000
#define MAXLISTAS 8000000
#define MAXITENS 200000000
#define MAXBUSCA 50000

/* ---------- valores ---------- */
typedef struct { int linha, ativo, modo, anterior; double intervalo, proximo; } Quando;   /* modo: 0 = na subida, 1 = sempre, 2 = uma_vez */
static Quando quandos[64];
static int nquandos = 0, g_parar_vigia = 0, g_vigiou = 0;
enum { T_NADA, T_INT, T_DEC, T_TXT, T_BOOL, T_LISTA, T_MEM, T_BIB, T_MAPA };
/* Texto de qualquer tamanho: 's' aponta para o conteudo de um Str com contagem de referencias.
   Quem GUARDA o valor (variavel, lista, mapa) segura uma referencia; os textos temporarios de uma
   conta pertencem a uma pilha que e esvaziada no fim de cada comando (veja tmp_soltar). */
typedef struct { int t; long long i; double d; int lista; char *s; int un; } Val;   /* un: unidade de medida (0 = nenhuma) */
typedef struct { Val *it; int n, cap; } Lista;
static Lista **listas = NULL;
static int nlistas = 0, caplistas = 0;
/* mapa: chaves (texto ou inteiro) -> valores; guarda a ordem de insercao e usa tabela hash */
typedef struct { Val *k, *v; int n, cap; int *idx; int icap; } Mapa;
static Mapa **mapas = NULL;
static int nmapas = 0, capmapas = 0;

/* ---------- linhas do programa ---------- */
enum { L_VAZIO, L_OUTRO, L_SE, L_SENAOSE, L_SENAO, L_ENQ, L_PARA, L_TAREFA, L_BLOCO, L_FIM, L_PARAR, L_CONT, L_ESTR, L_TENTAR, L_SEFALHOU, L_TESTAR, L_TRANSACAO, L_QUANDO };
typedef struct { char *txt; int arq, num, tipo, alvo, fim, abre; } Linha;
static Linha *lin = NULL;
static int nlin = 0;
static char *g_nomes[128];
static int g_narq = 0;
static int g_arq = -1, g_num = 0;
static jmp_buf *g_handler = NULL;
static int g_silencio = 0;
static char g_ultimo_erro[512] = "";

static void liberar_tudo(void);

/* texto da linha (arquivo, numero) do programa, para mostrar junto do erro */
static const char *linha_de(int arq, int num) {
    for (int i = 0; i < nlin; i++) if (lin[i].arq == arq && lin[i].num == num) return lin[i].txt;
    return NULL;
}

static void erro(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
static void erro(const char *fmt, ...) {
    va_list ap;
    char msg[512];
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    snprintf(g_ultimo_erro, sizeof g_ultimo_erro, "%s", msg);
    if (!(g_silencio && g_handler)) {
        fflush(stdout);
        if (g_arq >= 0 && g_num > 0) fprintf(stderr, "Erro na linha %d (%s): ", g_num, g_nomes[g_arq]);
        else fprintf(stderr, "Erro: ");
        fprintf(stderr, "%s\n", msg);
        if (g_arq >= 0 && g_num > 0) {
            const char *lt = linha_de(g_arq, g_num);
            if (lt) {
                while (*lt == ' ' || *lt == '\t') lt++;
                fprintf(stderr, "    %d | %s\n", g_num, lt);
            }
        }
        fflush(stderr);
    }
    if (g_handler) longjmp(*g_handler, 1);
    liberar_tudo();
    exit(1);
}

static void copiar(char *dst, const char *src, size_t n) {
    size_t len = strlen(src);
    if (len >= n) len = n - 1;
    memcpy(dst, src, len);
    dst[len] = 0;
}

/* ---------- textos: Str com contagem de referencias + pilha de temporarios ---------- */
typedef struct { int ref; size_t len; char s[1]; } Str;
#define STR_DE(p) ((Str *)((char *)(p) - offsetof(Str, s)))

static char *str_nova(size_t len) {          /* ref = 1 (de quem pediu); sempre termina com 0 */
    Str *x = malloc(sizeof(Str) + len);
    if (!x) erro("sem memoria (texto de %zu caracteres)", len);
    x->ref = 1; x->len = len; x->s[len] = 0;
    return x->s;
}
static void str_ref(const char *p) { STR_DE(p)->ref++; }
static void str_unref(const char *p) { Str *x = STR_DE(p); if (--x->ref <= 0) free(x); }

static char **tmp_pilha = NULL;
static size_t tmp_n = 0, tmp_cap = 0;
static void tmp_empurrar(char *p) {           /* a pilha passa a ser dona de UMA referencia de p */
    if (tmp_n == tmp_cap) {
        size_t nc = tmp_cap ? tmp_cap * 2 : 256;
        char **q = realloc(tmp_pilha, nc * sizeof *q);
        if (!q) erro("sem memoria");
        tmp_pilha = q; tmp_cap = nc;
    }
    tmp_pilha[tmp_n++] = p;
}
static void tmp_soltar(size_t marca) { while (tmp_n > marca) str_unref(tmp_pilha[--tmp_n]); }

static Val v_nada(void) { Val v; memset(&v, 0, sizeof v); return v; }
static Val v_int(long long i) { Val v = v_nada(); v.t = T_INT; v.i = i; return v; }
static Val v_dec(double d) { Val v = v_nada(); v.t = T_DEC; v.d = d; return v; }
static Val v_bool(int b) { Val v = v_nada(); v.t = T_BOOL; v.i = b ? 1 : 0; return v; }
static Val v_lista(int h) { Val v = v_nada(); v.t = T_LISTA; v.lista = h; return v; }
/* texto novo e temporario: vale ate o fim do comando que o criou */
static Val v_txt_n(const char *s, size_t n) {
    Val v = v_nada();
    char *p = str_nova(n);
    memcpy(p, s, n);
    tmp_empurrar(p);
    v.t = T_TXT; v.s = p;
    return v;
}
static Val v_txt(const char *s) { return v_txt_n(s, strlen(s)); }
/* texto ja montado em um Str novo (ref 1): a pilha de temporarios assume essa referencia */
static Val v_txt_pronto(char *p) { Val v = v_nada(); tmp_empurrar(p); v.t = T_TXT; v.s = p; return v; }
/* quem guarda um valor segura o texto; quem larga, solta */
static void val_ref(const Val *v) { if (v->t == T_TXT) str_ref(v->s); }
static void val_unref(const Val *v) { if (v->t == T_TXT && v->s) str_unref(v->s); }
/* le um valor guardado para usar numa conta: o texto fica vivo ate o fim do comando mesmo que a
   variavel seja trocada no meio da conta */
static Val val_leitura(const Val *v) {
    if (v->t == T_TXT) { str_ref(v->s); tmp_empurrar(v->s); }
    return *v;
}

/* construtor de texto de tamanho livre */
typedef struct { char *p; size_t n, cap; } SB;
static void sb_init(SB *b) { b->p = NULL; b->n = b->cap = 0; }
static void sb_reservar(SB *b, size_t mais) {
    if (b->n + mais + 1 <= b->cap) return;
    size_t nc = b->cap ? b->cap : 64;
    while (nc < b->n + mais + 1) nc *= 2;
    char *q = realloc(b->p, nc);
    if (!q) erro("sem memoria");
    b->p = q; b->cap = nc;
}
static void sb_cat_n(SB *b, const char *s, size_t n) { sb_reservar(b, n); memcpy(b->p + b->n, s, n); b->n += n; b->p[b->n] = 0; }
static void sb_cat(SB *b, const char *s) { sb_cat_n(b, s, strlen(s)); }
static void sb_putc(SB *b, char c) { sb_cat_n(b, &c, 1); }
static void sb_liberar(SB *b) { free(b->p); b->p = NULL; b->n = b->cap = 0; }
/* entrega o texto como valor temporario e esvazia o construtor */
static Val sb_val(SB *b) {
    Val v = v_txt_n(b->p ? b->p : "", b->n);
    sb_liberar(b);
    return v;
}

static const char *nome_tipo(int t) {
    switch (t) {
        case T_INT: return "inteiro";
        case T_DEC: return "decimal";
        case T_TXT: return "texto";
        case T_BOOL: return "booleano";
        case T_LISTA: return "lista";
        case T_MEM: return "memoria";
        case T_BIB: return "biblioteca";
        case T_MAPA: return "mapa";
        default: return "indisponivel";
    }
}


/* ================= REGIOES DE MEMORIA =================
   Uma regiao e um bloco de bytes que o PROPRIO Kairos reserva (calloc) e
   administra. Toda leitura/escrita passa por checagem de limites, e cada
   regiao tem uma "geracao": uma variavel que ficou apontando para uma regiao
   ja liberada nunca enxerga outra regiao que tenha ocupado o mesmo lugar. */
#define MAXREGIOES 4096
#define MAXREGBYTES (64LL << 20)
#define MAXMEMTOTAL (256LL << 20)
typedef struct { unsigned char *d; size_t cap, usado; int viva, so_leitura, est, mapa, fixo_ro; long long gen; void *hf, *hm; } Regiao;
static Regiao *regs = NULL;
static int nregs = 0, capregs = 0;
static size_t g_mem_reservada = 0;
static long long g_gen = 0;

#define MAXBIBS 32
static void *bibs[MAXBIBS];
static int nbibs = 0;
static __attribute__((unused)) Val v_bib(int h) { Val v = v_nada(); v.t = T_BIB; v.lista = h; return v; }
static void *bib_de(const Val *v, const char *quem) {
    if (v->t != T_BIB) erro("%s precisa de uma biblioteca (carregue com: biblioteca \"libm.so\" em m)", quem);
    if (!bibs[v->lista]) erro("essa biblioteca ja foi descarregada");
    return bibs[v->lista];
}
static void bib_fechar_todas(void) {
    for (int i = 0; i < nbibs; i++) if (bibs[i]) { dlclose(bibs[i]); bibs[i] = NULL; }
    nbibs = 0;
}

static Val v_mem(int h, long long gen) { Val v = v_nada(); v.t = T_MEM; v.lista = h; v.i = gen; return v; }

static int reg_viva(const Val *v) {
    return v->t == T_MEM && v->lista >= 0 && v->lista < nregs && regs[v->lista].viva && regs[v->lista].gen == v->i;
}

static Regiao *reg_de(const Val *v, const char *quem) {
    if (v->t != T_MEM) erro("%s precisa de uma regiao de memoria (crie com: reservar 64 bytes em dados)", quem);
    if (!reg_viva(v)) erro("essa regiao de memoria ja foi liberada");
    return &regs[v->lista];
}

static int reg_slot(void) {
    for (int i = 0; i < nregs; i++) if (!regs[i].viva) { memset(&regs[i], 0, sizeof regs[i]); return i; }
    if (nregs >= MAXREGIOES) erro("limite de %d regioes atingido", MAXREGIOES);
    if (nregs == capregs) {
        int nc = capregs ? capregs * 2 : 8;
        Regiao *p = realloc(regs, (size_t)nc * sizeof *p);
        if (!p) erro("sem memoria");
        regs = p; capregs = nc;
    }
    memset(&regs[nregs], 0, sizeof regs[nregs]);
    return nregs++;
}

static Val reg_criar(long long n) {
    if (n > MAXREGBYTES) erro("regiao grande demais (maximo %lld MB por regiao)", MAXREGBYTES >> 20);
    if ((long long)g_mem_reservada + n > MAXMEMTOTAL) erro("memoria reservada demais (maximo %lld MB no total); use 'liberar'", MAXMEMTOTAL >> 20);
    int h = reg_slot();
    unsigned char *d = calloc((size_t)n, 1);
    if (!d) erro("o aparelho nao tem memoria para reservar %lld bytes", n);
    Regiao *r = &regs[h];
    r->d = d; r->cap = (size_t)n; r->viva = 1; r->gen = ++g_gen;
    g_mem_reservada += (size_t)n;
    return v_mem(h, r->gen);
}

/* regiao ligada a um arquivo (mmap). Por seguranca, so leitura, a menos que se peca escrita. */
#ifdef _WIN32
static Val reg_mapear(const char *caminho, size_t n, int escrita) {
    int h = reg_slot();
    HANDLE hf = CreateFileA(caminho, GENERIC_READ | (escrita ? GENERIC_WRITE : 0), FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) erro("nao consegui abrir '%s' (erro %lu)", caminho, (unsigned long)GetLastError());
    HANDLE hm = CreateFileMappingA(hf, NULL, escrita ? PAGE_READWRITE : PAGE_READONLY, 0, 0, NULL);
    if (!hm) { CloseHandle(hf); erro("nao consegui mapear '%s' (erro %lu)", caminho, (unsigned long)GetLastError()); }
    void *m = MapViewOfFile(hm, escrita ? FILE_MAP_WRITE : FILE_MAP_READ, 0, 0, n);
    if (!m) { CloseHandle(hm); CloseHandle(hf); erro("nao consegui mapear '%s' (erro %lu)", caminho, (unsigned long)GetLastError()); }
    Regiao *r = &regs[h];
    r->d = m; r->cap = r->usado = n; r->viva = 1; r->mapa = 1;
    r->so_leitura = r->fixo_ro = !escrita;
    r->gen = ++g_gen; r->hf = hf; r->hm = hm;
    return v_mem(h, r->gen);
}
#else
static Val reg_mapear(const char *caminho, size_t n, int escrita) {
    int h = reg_slot();
    int fd = open(caminho, escrita ? O_RDWR : O_RDONLY);
    if (fd < 0) erro("nao consegui abrir '%s' (%s)", caminho, strerror(errno));
    void *m = mmap(NULL, n, PROT_READ | (escrita ? PROT_WRITE : 0), MAP_SHARED, fd, 0);
    int e = errno;
    close(fd);
    if (m == MAP_FAILED) erro("nao consegui mapear '%s' (%s)", caminho, strerror(e));
    Regiao *r = &regs[h];
    r->d = m; r->cap = r->usado = n; r->viva = 1; r->mapa = 1;
    r->so_leitura = r->fixo_ro = !escrita;
    r->gen = ++g_gen;
    return v_mem(h, r->gen);
}
#endif

static void reg_liberar(Regiao *r) {
#ifdef _WIN32
    if (r->mapa) { FlushViewOfFile(r->d, r->cap); UnmapViewOfFile(r->d); CloseHandle((HANDLE)r->hm); CloseHandle((HANDLE)r->hf); }
#else
    if (r->mapa) { msync(r->d, r->cap, MS_SYNC); munmap(r->d, r->cap); }
#endif
    else { free(r->d); g_mem_reservada -= r->cap; }
    r->d = NULL;
    r->viva = 0;
}

static void reg_liberar_todas(void) {
    for (int i = 0; i < nregs; i++) if (regs[i].viva) reg_liberar(&regs[i]);
    free(regs); regs = NULL; nregs = capregs = 0;
}

/* ================= CAMADA DO SISTEMA (sis_*) =================
   Tudo que depende do aparelho/sistema operacional fica aqui.
   Para suportar outro sistema (ex.: Windows) basta adaptar esta parte. */

static double g_achados = 0, g_tamanho_total = 0;

#ifdef _WIN32
static double sis_meminfo(const char *chave) {
    MEMORYSTATUSEX m;
    m.dwLength = sizeof m;
    if (!GlobalMemoryStatusEx(&m)) return -1;
    if (!strcmp(chave, "MemTotal:")) return (double)m.ullTotalPhys / 1048576.0;
    if (!strcmp(chave, "MemAvailable:")) return (double)m.ullAvailPhys / 1048576.0;
    return -1;
}
#else
static double sis_meminfo(const char *chave) {
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return -1;
    char l[256];
    double r = -1;
    size_t k = strlen(chave);
    while (fgets(l, sizeof l, f))
        if (strncmp(l, chave, k) == 0) { r = atof(l + k) / 1024.0; break; }
    fclose(f);
    return r;
}
#endif

/* memoria do proprio processo Kairos (MB), lida de /proc/self/status */
#ifdef _WIN32
static double sis_status_proprio(const char *chave) {
    PROCESS_MEMORY_COUNTERS pmc;
    if (strcmp(chave, "VmRSS:") != 0 || !GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc)) return -1;
    return (double)pmc.WorkingSetSize / 1048576.0;
}
#else
static double sis_status_proprio(const char *chave) {
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return -1;
    char l[256];
    double r = -1;
    size_t k = strlen(chave);
    while (fgets(l, sizeof l, f))
        if (strncmp(l, chave, k) == 0) { r = atof(l + k) / 1024.0; break; }
    fclose(f);
    return r;
}
#endif

#ifdef _WIN32
static int sis_disco(int modo, double *out) {
    ULARGE_INTEGER livre, total, tlivre;
    if (!GetDiskFreeSpaceExA(KAI_HOME(), &livre, &total, &tlivre) && !GetDiskFreeSpaceExA(NULL, &livre, &total, &tlivre)) return 0;
    double t = (double)total.QuadPart / 1073741824.0, l = (double)livre.QuadPart / 1073741824.0;
    *out = modo == 0 ? t : modo == 1 ? l : t - l;
    return 1;
}
#else
static int sis_disco(int modo, double *out) {
    struct statvfs s;
    const char *p = getenv("HOME");
    if (!p || statvfs(p, &s) != 0) { if (statvfs(".", &s) != 0) return 0; }
    double bloco = (double)s.f_frsize;
    double total = (double)s.f_blocks * bloco / 1073741824.0;
    double livre = (double)s.f_bavail * bloco / 1073741824.0;
    *out = modo == 0 ? total : modo == 1 ? livre : total - livre;
    return 1;
}
#endif

static int sis_ler_comando(const char *cmd, char *buf, size_t n) {
    FILE *f = popen(cmd, "r");
    if (!f) return 0;
    size_t k = fread(buf, 1, n - 1, f);
    buf[k] = 0;
    pclose(f);
    return k > 0;
}

static int sis_ler_arquivo_curto(const char *caminho, char *buf, size_t n) {
    FILE *f = fopen(caminho, "r");
    if (!f) return 0;
    if (!fgets(buf, (int)n, f)) { fclose(f); return 0; }
    fclose(f);
    buf[strcspn(buf, "\r\n")] = 0;
    return 1;
}

static int json_num(const char *j, const char *chave, double *out) {
    char k[64];
    snprintf(k, sizeof k, "\"%s\"", chave);
    const char *p = strstr(j, k);
    if (!p) return 0;
    p = strchr(p + strlen(k), ':');
    if (!p) return 0;
    p++;
    while (*p == ' ') p++;
    char *e;
    double v = strtod(p, &e);
    if (e == p) return 0;
    *out = v;
    return 1;
}

static int json_str(const char *j, const char *chave, char *out, size_t n) {
    char k[64];
    snprintf(k, sizeof k, "\"%s\"", chave);
    const char *p = strstr(j, k);
    if (!p) return 0;
    p = strchr(p + strlen(k), ':');
    if (!p) return 0;
    p++;
    while (*p == ' ') p++;
    if (*p != '"') return 0;
    p++;
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < n) out[i++] = *p++;
    out[i] = 0;
    return 1;
}

/* roda um programa sem passar por shell (seguro contra injecao) */
#ifdef _WIN32
static __attribute__((unused)) int sis_rodar(char *const argv[]) {
    long long pid;
    void *h;
    if (!kai_spawn(argv, &pid, &h)) return 127;
    WaitForSingleObject((HANDLE)h, INFINITE);
    DWORD ec = 1;
    GetExitCodeProcess((HANDLE)h, &ec);
    CloseHandle((HANDLE)h);
    return (int)ec;
}
#else
static int sis_rodar(char *const argv[]) {
    fflush(NULL);
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) {
        FILE *x = freopen("/dev/null", "w", stdout); (void)x;
        x = freopen("/dev/null", "w", stderr); (void)x;
        execvp(argv[0], argv);
        _exit(127);
    }
    int st;
    if (waitpid(p, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
#endif

#ifdef _WIN32
static int sis_cpu_tempos(double *tot, double *ocioso) {
    FILETIME i, k, u;
    if (!GetSystemTimes(&i, &k, &u)) return 0;
#define KFT(x) ((double)((((unsigned long long)(x).dwHighDateTime) << 32) | (x).dwLowDateTime))
    *tot = KFT(k) + KFT(u);
    *ocioso = KFT(i);
    return 1;
}
#else
static int sis_cpu_tempos(double *tot, double *ocioso) {
    FILE *f = fopen("/proc/stat", "r");
    if (!f) return 0;
    char l[256];
    if (!fgets(l, sizeof l, f)) { fclose(f); return 0; }
    fclose(f);
    double v[8] = {0};
    int n = sscanf(l, "cpu %lf %lf %lf %lf %lf %lf %lf %lf", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]);
    if (n < 4) return 0;
    double t = 0;
    for (int i = 0; i < n; i++) t += v[i];
    *tot = t;
    *ocioso = v[3] + (n > 4 ? v[4] : 0);
    return 1;
}
#endif

static const char *sis_dir_dispositivo(const char *t) {
    if (!strcmp(t, "rede")) return "/sys/class/net";
    if (!strcmp(t, "energia")) return "/sys/class/power_supply";
    if (!strcmp(t, "termica")) return "/sys/class/thermal";
    if (!strcmp(t, "armazenamento")) return "/sys/block";
    if (!strcmp(t, "tela")) return "/sys/class/backlight";
    return NULL;
}

static int sis_nome_seguro(const char *s) {
    return s[0] && s[0] != '.' && strlen(s) < 64 && !strchr(s, '/');
}

#ifdef _WIN32
static int sis_eh_android(void) { return 0; }
#else
static int sis_eh_android(void) {
    return getenv("ANDROID_ROOT") != NULL || access("/system/build.prop", F_OK) == 0;
}
#endif

enum { Q_RAMT, Q_RAML, Q_RAMU, Q_RAMP, Q_DT, Q_DL, Q_DU, Q_DP, Q_BN, Q_BC, Q_BT, Q_CN, Q_CM, Q_CU, Q_CT,
       Q_LIG, Q_HORA, Q_MIN, Q_SEG, Q_DIA, Q_MES, Q_ANO, Q_SN, Q_SV, Q_ARQ, Q_MOD, Q_REDE, Q_WN, Q_WF, Q_IP,
       Q_ACH, Q_TT, Q_PMEM, Q_MRES, Q_PID, Q_PPID, Q_CFREQ, Q_CPRIO, Q_UID, Q_ROOT, Q_TAPI, Q_ERRO, Q_TOTAL };
static const char *QN[Q_TOTAL] = {
    [Q_RAMT] = "ram_total", [Q_RAML] = "ram_livre", [Q_RAMU] = "ram_usada", [Q_RAMP] = "ram_percentual",
    [Q_DT] = "disco_total", [Q_DL] = "disco_livre", [Q_DU] = "disco_usado", [Q_DP] = "disco_percentual",
    [Q_BN] = "bateria_nivel", [Q_BC] = "bateria_carregando", [Q_BT] = "bateria_temperatura",
    [Q_CN] = "cpu_nucleos", [Q_CM] = "cpu_modelo", [Q_CU] = "cpu_uso", [Q_CT] = "cpu_temperatura",
    [Q_LIG] = "ligado_ha", [Q_HORA] = "hora", [Q_MIN] = "minuto", [Q_SEG] = "segundo", [Q_DIA] = "dia",
    [Q_MES] = "mes", [Q_ANO] = "ano", [Q_SN] = "sistema_nome", [Q_SV] = "sistema_versao",
    [Q_ARQ] = "arquitetura", [Q_MOD] = "modelo", [Q_REDE] = "rede_conectada", [Q_WN] = "wifi_nome",
    [Q_WF] = "wifi_forca", [Q_IP] = "ip_local", [Q_ACH] = "achados", [Q_TT] = "tamanho_total",
    [Q_PMEM] = "processo_memoria", [Q_MRES] = "memoria_reservada",
    [Q_PID] = "processo_id", [Q_PPID] = "processo_pai", [Q_CFREQ] = "cpu_frequencia", [Q_CPRIO] = "cpu_prioridade",
    [Q_UID] = "usuario_id", [Q_ROOT] = "e_root", [Q_TAPI] = "termux_api", [Q_ERRO] = "ultimo_erro"
};

static Val dec2(double x) { return v_dec(round(x * 100.0) / 100.0); }

static int achar_consulta(const char *nome) {
    for (int i = 0; i < Q_TOTAL; i++) if (!strcmp(QN[i], nome)) return i;
    return -1;
}

#ifdef _WIN32
static int win_reg_txt(const char *sub, const char *nome, char *o, DWORD n) {
    DWORD sz = n;
    return RegGetValueA(HKEY_LOCAL_MACHINE, sub, nome, RRF_RT_REG_SZ, NULL, o, &sz) == ERROR_SUCCESS;
}
static int win_reg_dword(const char *sub, const char *nome, DWORD *v) {
    DWORD sz = sizeof *v;
    return RegGetValueA(HKEY_LOCAL_MACHINE, sub, nome, RRF_RT_REG_DWORD, NULL, v, &sz) == ERROR_SUCCESS;
}
static Val win_processo_info(long long pid, const char *campo) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, (DWORD)pid);
    if (!h) h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid);
    if (!h) return v_nada();
    Val r = v_nada();
    if (!strcmp(campo, "nome")) {
        char b[MAX_PATH];
        DWORD n = sizeof b;
        if (QueryFullProcessImageNameA(h, 0, b, &n)) { const char *s = strrchr(b, '\\'); r = v_txt(s ? s + 1 : b); }
    } else if (!strcmp(campo, "estado")) {
        DWORD ec;
        if (GetExitCodeProcess(h, &ec)) r = v_txt(ec == STILL_ACTIVE ? "rodando" : "encerrado");
    } else if (!strcmp(campo, "memoria")) {
        PROCESS_MEMORY_COUNTERS pmc;
        if (GetProcessMemoryInfo(h, &pmc, sizeof pmc)) r = dec2((double)pmc.WorkingSetSize / 1048576.0);
    } else {
        HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (s != INVALID_HANDLE_VALUE) {
            THREADENTRY32 te;
            te.dwSize = sizeof te;
            int cont = 0;
            if (Thread32First(s, &te)) do { if (te.th32OwnerProcessID == (DWORD)pid) cont++; } while (Thread32Next(s, &te));
            CloseHandle(s);
            r = v_int(cont);
        }
    }
    CloseHandle(h);
    return r;
}
/* devolve 1 se a consulta foi tratada aqui (so Windows); 0 = usa o codigo comum */
static int consulta_win(int q, Val *out) {
    char tmp[512];
    DWORD d;
    switch (q) {
        case Q_BN: case Q_BC: {
            SYSTEM_POWER_STATUS s;
            if (!GetSystemPowerStatus(&s) || (s.BatteryFlag & 128)) { *out = v_nada(); return 1; }
            if (q == Q_BN) *out = s.BatteryLifePercent == 255 ? v_nada() : v_int(s.BatteryLifePercent);
            else *out = v_bool((s.BatteryFlag & 8) || (s.ACLineStatus == 1 && s.BatteryLifePercent >= 100));
            return 1;
        }
        case Q_BT: case Q_CT: case Q_UID: *out = v_nada(); return 1;
        case Q_TAPI: *out = v_bool(0); return 1;
        case Q_CM:
            if (win_reg_txt("HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString", tmp, sizeof tmp)) {
                const char *p = tmp;
                while (*p == ' ') p++;
                *out = v_txt(p);
            } else *out = v_nada();
            return 1;
        case Q_CFREQ:
            *out = win_reg_dword("HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "~MHz", &d) ? dec2((double)d) : v_nada();
            return 1;
        case Q_LIG: *out = v_int((long long)(GetTickCount64() / 1000)); return 1;
        case Q_MOD:
            *out = win_reg_txt("HARDWARE\\DESCRIPTION\\System\\BIOS", "SystemProductName", tmp, sizeof tmp) && tmp[0] ? v_txt(tmp) : v_nada();
            return 1;
        case Q_REDE: {
            struct ifaddrs *ifa, *p;
            if (getifaddrs(&ifa) != 0) { *out = v_nada(); return 1; }
            int up = 0;
            for (p = ifa; p; p = p->ifa_next) if (!(p->ifa_flags & 8)) up = 1;
            freeifaddrs(ifa);
            *out = v_bool(up);
            return 1;
        }
        case Q_WN: case Q_WF: {
            char b[8192];
            *out = v_nada();
            if (!sis_ler_comando("netsh wlan show interfaces 2>nul", b, sizeof b)) return 1;
            for (char *l = strtok(b, "\r\n"); l; l = strtok(NULL, "\r\n")) {
                while (*l == ' ' || *l == '\t') l++;
                char *dp = strchr(l, ':');
                if (!dp) continue;
                char *v = dp + 1;
                while (*v == ' ') v++;
                if (q == Q_WN && !strncmp(l, "SSID", 4) && (l[4] == ' ' || l[4] == ':') && *v) { *out = v_txt(v); break; }
                if (q == Q_WF && (!strncmp(l, "Signal", 6) || !strncmp(l, "Sinal", 5)) && isdigit((unsigned char)*v)) { *out = v_int(atoi(v) / 2 - 100); break; }
            }
            return 1;
        }
    }
    return 0;
}
#endif

static Val consulta(int q) {
    if (q == Q_ERRO) return v_txt(g_ultimo_erro);
#ifdef _WIN32
    { Val w_; if (consulta_win(q, &w_)) return w_; }
#endif
    char buf[2048], tmp[256];
    double x, y;
    switch (q) {
        case Q_RAMT: x = sis_meminfo("MemTotal:"); return x < 0 ? v_nada() : dec2(x);
        case Q_RAML: x = sis_meminfo("MemAvailable:"); return x < 0 ? v_nada() : dec2(x);
        case Q_RAMU: x = sis_meminfo("MemTotal:"); y = sis_meminfo("MemAvailable:");
            return (x < 0 || y < 0) ? v_nada() : dec2(x - y);
        case Q_RAMP: x = sis_meminfo("MemTotal:"); y = sis_meminfo("MemAvailable:");
            return (x <= 0 || y < 0) ? v_nada() : dec2((x - y) * 100.0 / x);
        case Q_DT: return sis_disco(0, &x) ? dec2(x) : v_nada();
        case Q_DL: return sis_disco(1, &x) ? dec2(x) : v_nada();
        case Q_DU: return sis_disco(2, &x) ? dec2(x) : v_nada();
        case Q_DP: if (!sis_disco(0, &x) || !sis_disco(2, &y) || x <= 0) return v_nada();
            return dec2(y * 100.0 / x);
        case Q_BN:
            if (sis_ler_arquivo_curto("/sys/class/power_supply/battery/capacity", tmp, sizeof tmp) && isdigit((unsigned char)tmp[0]))
                return v_int(atoi(tmp));
            if (sis_ler_comando("termux-battery-status 2>/dev/null", buf, sizeof buf) && json_num(buf, "percentage", &x))
                return v_int((long long)x);
            return v_nada();
        case Q_BC:
            if (sis_ler_arquivo_curto("/sys/class/power_supply/battery/status", tmp, sizeof tmp))
                return v_bool(strstr(tmp, "Charging") != NULL || strstr(tmp, "Full") != NULL);
            if (sis_ler_comando("termux-battery-status 2>/dev/null", buf, sizeof buf) && json_str(buf, "status", tmp, sizeof tmp))
                return v_bool(!strcmp(tmp, "CHARGING") || !strcmp(tmp, "FULL"));
            return v_nada();
        case Q_BT:
            if (sis_ler_arquivo_curto("/sys/class/power_supply/battery/temp", tmp, sizeof tmp) && (isdigit((unsigned char)tmp[0]) || tmp[0] == '-'))
                return dec2(atof(tmp) / 10.0);
            if (sis_ler_comando("termux-battery-status 2>/dev/null", buf, sizeof buf) && json_num(buf, "temperature", &x))
                return dec2(x);
            return v_nada();
        case Q_CN: { long n = sysconf(_SC_NPROCESSORS_ONLN); return n > 0 ? v_int(n) : v_nada(); }
        case Q_CM: {
            FILE *f = fopen("/proc/cpuinfo", "r");
            if (!f) return v_nada();
            char l[512], nome[256] = "";
            while (fgets(l, sizeof l, f)) {
                if (strncmp(l, "model name", 10) == 0 || strncmp(l, "Hardware", 8) == 0 || strncmp(l, "Processor", 9) == 0) {
                    char *p = strchr(l, ':');
                    if (p) { p++; while (*p == ' ') p++; p[strcspn(p, "\r\n")] = 0; copiar(nome, p, sizeof nome); break; }
                }
            }
            fclose(f);
            return nome[0] ? v_txt(nome) : v_nada();
        }
        case Q_CU: {
            double t1, o1, t2, o2;
            if (!sis_cpu_tempos(&t1, &o1)) return v_nada();
            usleep(200000);
            if (!sis_cpu_tempos(&t2, &o2) || t2 - t1 <= 0) return v_nada();
            return dec2(100.0 * (1.0 - (o2 - o1) / (t2 - t1)));
        }
        case Q_CT:
            if (sis_ler_arquivo_curto("/sys/class/thermal/thermal_zone0/temp", tmp, sizeof tmp) && isdigit((unsigned char)tmp[0])) {
                x = atof(tmp);
                return dec2(x > 1000 ? x / 1000.0 : x);
            }
            return v_nada();
        case Q_LIG: {
            FILE *f = fopen("/proc/uptime", "r");
            if (!f) return v_nada();
            if (fscanf(f, "%lf", &x) != 1) { fclose(f); return v_nada(); }
            fclose(f);
            return v_int((long long)x);
        }
        case Q_HORA: case Q_MIN: case Q_SEG: case Q_DIA: case Q_MES: case Q_ANO: {
            time_t ag = time(NULL);
            struct tm *t = localtime(&ag);
            return v_int(q == Q_HORA ? t->tm_hour : q == Q_MIN ? t->tm_min : q == Q_SEG ? t->tm_sec :
                         q == Q_DIA ? t->tm_mday : q == Q_MES ? t->tm_mon + 1 : t->tm_year + 1900);
        }
        case Q_SN: {
            struct utsname u;
            if (sis_eh_android()) return v_txt("Android");
            if (uname(&u) != 0) return v_nada();
            return v_txt(strcmp(u.sysname, "Darwin") == 0 ? "macOS" : u.sysname);
        }
        case Q_SV: { struct utsname u; return uname(&u) == 0 ? v_txt(u.release) : v_nada(); }
        case Q_ARQ: { struct utsname u; return uname(&u) == 0 ? v_txt(u.machine) : v_nada(); }
        case Q_MOD:
            if (sis_ler_comando("getprop ro.product.model 2>/dev/null", buf, sizeof buf)) {
                buf[strcspn(buf, "\r\n")] = 0;
                if (buf[0]) return v_txt(buf);
            }
            if (sis_ler_arquivo_curto("/sys/devices/virtual/dmi/id/product_name", tmp, sizeof tmp) && tmp[0]) return v_txt(tmp);
            return v_nada();
        case Q_REDE: {
            DIR *d = opendir("/sys/class/net");
            if (!d) return v_nada();
            struct dirent *e;
            int up = 0;
            while ((e = readdir(d)) != NULL) {
                if (e->d_name[0] == '.' || !strcmp(e->d_name, "lo")) continue;
                char c[300];
                snprintf(c, sizeof c, "/sys/class/net/%s/operstate", e->d_name);
                if (sis_ler_arquivo_curto(c, tmp, sizeof tmp) && !strcmp(tmp, "up")) up = 1;
            }
            closedir(d);
            return v_bool(up);
        }
        case Q_WN:
            if (sis_ler_comando("termux-wifi-connectioninfo 2>/dev/null", buf, sizeof buf) && json_str(buf, "ssid", tmp, sizeof tmp)
                && strncmp(tmp, "<unknown", 8) != 0) return v_txt(tmp);
            return v_nada();
        case Q_WF:
            if (sis_ler_comando("termux-wifi-connectioninfo 2>/dev/null", buf, sizeof buf) && json_num(buf, "rssi", &x))
                return v_int((long long)x);
            return v_nada();
        case Q_IP: {
            struct ifaddrs *ifa, *p;
            if (getifaddrs(&ifa) != 0) return v_nada();
            Val r = v_nada();
            for (p = ifa; p; p = p->ifa_next) {
                if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET) continue;
                if (p->ifa_flags & 8) continue; /* IFF_LOOPBACK */
                struct sockaddr_in *sa = (struct sockaddr_in *)p->ifa_addr;
                if (inet_ntop(AF_INET, &sa->sin_addr, tmp, sizeof tmp)) { r = v_txt(tmp); break; }
            }
            freeifaddrs(ifa);
            return r;
        }
        case Q_ACH: return v_int((long long)g_achados);
        case Q_TT: return dec2(g_tamanho_total);
        case Q_PMEM: x = sis_status_proprio("VmRSS:"); return x < 0 ? v_nada() : dec2(x);
        case Q_MRES: return v_int((long long)g_mem_reservada);
        case Q_PID: return v_int((long long)getpid());
        case Q_PPID: return v_int((long long)getppid());
        case Q_CFREQ:
            if (sis_ler_arquivo_curto("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", tmp, sizeof tmp) && isdigit((unsigned char)tmp[0]))
                return dec2(atof(tmp) / 1000.0);
            if (sis_ler_comando("grep -m1 'cpu MHz' /proc/cpuinfo 2>/dev/null", buf, sizeof buf) && strchr(buf, ':'))
                return dec2(atof(strchr(buf, ':') + 1));
            return v_nada();
        case Q_CPRIO: { errno = 0; int p = getpriority(PRIO_PROCESS, 0); return (p == -1 && errno) ? v_nada() : v_int(p); }
        case Q_UID: return v_int((long long)getuid());
        case Q_ROOT: return v_bool(geteuid() == 0);
        case Q_TAPI: return v_bool(sis_ler_comando("command -v termux-battery-status 2>/dev/null", buf, sizeof buf));
    }
    return v_nada();
}

/* acoes no aparelho (precisam do app Termux:API) */
#ifdef _WIN32
static void sis_acao_aparelho(const char *acao, const char *a1, const char *a2) {
    if (strcmp(acao, "notificar") != 0) erro("'%s' so existe em celulares (Android com Termux:API); no Windows nao ha equivalente", acao);
    _putenv_s("KAIROS_T", a1);
    _putenv_s("KAIROS_C", a2 ? a2 : "");
    char *av[] = {"powershell", "-NoProfile", "-WindowStyle", "Hidden", "-Command",
        "Add-Type -AssemblyName System.Windows.Forms,System.Drawing; $n=New-Object System.Windows.Forms.NotifyIcon; "
        "$n.Icon=[System.Drawing.SystemIcons]::Information; $n.Visible=$true; "
        "$n.ShowBalloonTip(6000,$env:KAIROS_T,$env:KAIROS_C,[System.Windows.Forms.ToolTipIcon]::Info); Start-Sleep -Seconds 7; $n.Dispose()", NULL};
    long long pid;
    void *h;
    if (!kai_spawn(av, &pid, &h)) erro("nao consegui iniciar o PowerShell para mostrar a notificacao");
    CloseHandle((HANDLE)h);
}
#else
static void sis_acao_aparelho(const char *acao, const char *a1, const char *a2) {
    int r;
    if (!strcmp(acao, "notificar")) {
        char *av[] = {"termux-notification", "--title", (char *)a1, "--content", (char *)a2, NULL};
        r = sis_rodar(av);
    } else if (!strcmp(acao, "vibrar")) {
        char *av[] = {"termux-vibrate", "-f", "-d", (char *)a1, NULL};
        r = sis_rodar(av);
    } else {
        char *av[] = {"termux-torch", (char *)a1, NULL};
        r = sis_rodar(av);
    }
    if (r == 127) erro("'%s' precisa do app Termux:API. Instale o app (mesma fonte do Termux) e rode: pkg install termux-api", acao);
    if (r != 0) erro("'%s' nao funcionou neste aparelho (codigo %d)", acao, r);
}
#endif

/* ================= valores, listas, variaveis ================= */

static int es_num(const Val *v) { return v->t == T_INT || v->t == T_DEC; }
static double como_dec(const Val *v) { return v->t == T_INT ? (double)v->i : v->d; }

/* ---------- unidades de medida: 512 MB, 5 min, 20 % ---------- */
enum { UN_NENHUMA, UN_B, UN_KB, UN_MB, UN_GB, UN_TB, UN_MS, UN_S, UN_MIN, UN_H, UN_D, UN_MM, UN_CM, UN_M, UN_KM, UN_G, UN_KG, UN_PCT, UN_TOTAL };
typedef struct { const char *nome; int dim; double f; } Unid;
static const Unid UNID[UN_TOTAL] = {
    {"", 0, 1}, {"B", 1, 1}, {"KB", 1, 1024.0}, {"MB", 1, 1048576.0}, {"GB", 1, 1073741824.0}, {"TB", 1, 1099511627776.0},
    {"ms", 2, 0.001}, {"s", 2, 1}, {"min", 2, 60}, {"h", 2, 3600}, {"d", 2, 86400},
    {"mm", 3, 0.001}, {"cm", 3, 0.01}, {"m", 3, 1}, {"km", 3, 1000},
    {"g", 4, 0.001}, {"kg", 4, 1}, {"%", 5, 1}};
static const char *DIMNOME[] = {"", "dados", "tempo", "distancia", "massa", "porcentagem"};
/* unidades de medida: so as abreviaturas (MB, s, min, kg...); as de 1 letra valem so como estao escritas */
static const struct { const char *n; int u; } UNALIAS[] = {
    {"B", UN_B}, {"KB", UN_KB}, {"MB", UN_MB}, {"GB", UN_GB}, {"TB", UN_TB}, {"ms", UN_MS}, {"s", UN_S}, {"min", UN_MIN}, {"h", UN_H}, {"d", UN_D},
    {"mm", UN_MM}, {"cm", UN_CM}, {"m", UN_M}, {"km", UN_KM}, {"g", UN_G}, {"kg", UN_KG}, {"%", UN_PCT}, {NULL, 0}};
static int un_ci(const char *a, const char *b) {
    for (; *a && *b; a++, b++) if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}
static int un_achar(const char *s) {
    for (int i = 0; UNALIAS[i].n; i++) if (strlen(UNALIAS[i].n) == 1 ? !strcmp(UNALIAS[i].n, s) : un_ci(UNALIAS[i].n, s)) return UNALIAS[i].u;
    return 0;
}
static void un_sufixo(SB *b, const Val *v) {
    if (v->un <= 0 || v->un >= UN_TOTAL) return;
    if (UNID[v->un].dim != 5) sb_putc(b, ' ');
    sb_cat(b, UNID[v->un].nome);
}
/* valor de v expresso na unidade u (um numero sem unidade vale como se ja estivesse em u) */
static int un_conv(const Val *v, int u, double *out) {
    if (!v->un) { *out = como_dec(v); return 1; }
    if (UNID[v->un].dim != UNID[u].dim) return 0;
    *out = como_dec(v) * UNID[v->un].f / UNID[u].f;
    return 1;
}
/* os dois valores na unidade-base da dimensao (para comparar); 0 se as dimensoes forem diferentes */
static int un_pares(const Val *a, const Val *b, double *x, double *y) {
    if (UNID[a->un].dim != UNID[b->un].dim) return 0;
    *x = como_dec(a) * UNID[a->un].f;
    *y = como_dec(b) * UNID[b->un].f;
    return 1;
}
static double un_segundos(const Val *v, const char *quem) {
    if (!es_num(v)) erro("%s precisa de um tempo (numero de segundos, ou medida como 5 s, 2 min)", quem);
    if (v->un) {
        if (UNID[v->un].dim != 2) erro("%s precisa de uma medida de tempo (ms, s, min, h, d), mas recebeu %s", quem, UNID[v->un].nome);
        return como_dec(v) * UNID[v->un].f;
    }
    return como_dec(v);
}
static Val num_un(double d, int un) {
    Val r = (fabs(d) < 9e15 && d == floor(d)) ? v_int((long long)d) : v_dec(d);
    r.un = un;
    return r;
}

static int truthy(const Val *v) {
    switch (v->t) {
        case T_INT: case T_BOOL: return v->i != 0;
        case T_DEC: return v->d != 0;
        case T_TXT: return v->s[0] != 0;
        case T_LISTA: return listas[v->lista]->n > 0;
        case T_MAPA: return mapas[v->lista]->n > 0;
        case T_MEM: return reg_viva(v);
        case T_BIB: return bibs[v->lista] != NULL;
        default: return 0;
    }
}

static void fmt_dec(double d, char *o, size_t n) {
    if (isnan(d)) snprintf(o, n, "nan");
    else if (isinf(d)) snprintf(o, n, d > 0 ? "infinito" : "-infinito");
    else snprintf(o, n, "%.10g", d);
}

static void fmt_em(SB *b, const Val *v, int prof);

/* texto de qualquer valor (para mostrar, juntar, concatenar...). Textos voltam como estao; o resto
   vira um texto temporario, valido ate o fim do comando. */
static const char *fmt_val(const Val *v) {
    if (v->t == T_TXT) return v->s;
    SB b;
    sb_init(&b);
    fmt_em(&b, v, 0);
    Val r = sb_val(&b);
    return r.s;
}

/* ---------- mapas ---------- */
static unsigned long long chave_hash(const Val *k) {
    unsigned long long h = 1469598103934665603ULL;
    if (k->t == T_TXT) { for (const unsigned char *p = (const unsigned char *)k->s; *p; p++) { h ^= *p; h *= 1099511628211ULL; } }
    else { h ^= (unsigned long long)k->i; h *= 1099511628211ULL; h ^= h >> 29; }
    return h;
}
static int chave_igual(const Val *a, const Val *b) {
    if (a->t != b->t) return 0;
    return a->t == T_TXT ? strcmp(a->s, b->s) == 0 : a->i == b->i;
}
static void mapa_reindexar(Mapa *m) {
    free(m->idx);
    int ic = 16;
    while (ic < m->cap * 2) ic *= 2;
    m->idx = calloc((size_t)ic, sizeof(int));
    if (!m->idx) erro("sem memoria");
    m->icap = ic;
    for (int i = 0; i < m->n; i++) {
        size_t j = (size_t)(chave_hash(&m->k[i]) & (unsigned long long)(ic - 1));
        while (m->idx[j]) j = (j + 1) & (size_t)(ic - 1);
        m->idx[j] = i + 1;
    }
}
static int mapa_novo(void) {
    if (nmapas == capmapas) {
        int nc = capmapas ? capmapas * 2 : 64;
        Mapa **q = realloc(mapas, (size_t)nc * sizeof *q);
        if (!q) erro("sem memoria");
        mapas = q; capmapas = nc;
    }
    Mapa *m = calloc(1, sizeof *m);
    if (!m) erro("sem memoria");
    mapas[nmapas] = m;
    return nmapas++;
}
static int mapa_achar(const Mapa *m, const Val *k) {
    if (!m->icap) return -1;
    size_t j = (size_t)(chave_hash(k) & (unsigned long long)(m->icap - 1));
    while (m->idx[j]) {
        int i = m->idx[j] - 1;
        if (chave_igual(&m->k[i], k)) return i;
        j = (j + 1) & (size_t)(m->icap - 1);
    }
    return -1;
}
static void mapa_checar_chave(const char *quem, const Val *k) {
    if (k->t != T_TXT && k->t != T_INT) erro("%s: a chave de um mapa precisa ser texto ou numero inteiro (recebeu %s)", quem, nome_tipo(k->t));
}
static void mapa_guardar(int h, const Val *k, const Val *v) {
    Mapa *m = mapas[h];
    mapa_checar_chave("mapa", k);
    int i = mapa_achar(m, k);
    if (i >= 0) { val_ref(v); val_unref(&m->v[i]); m->v[i] = *v; return; }
    if (m->n == m->cap) {
        int nc = m->cap ? m->cap * 2 : 8;
        Val *nk = realloc(m->k, (size_t)nc * sizeof(Val));
        if (!nk) erro("sem memoria");
        m->k = nk;
        Val *nv = realloc(m->v, (size_t)nc * sizeof(Val));
        if (!nv) erro("sem memoria");
        m->v = nv;
        m->cap = nc;
    }
    val_ref(k); val_ref(v);
    m->k[m->n] = *k; m->v[m->n] = *v; m->n++;
    if (m->n * 2 > m->icap) mapa_reindexar(m);
    else {
        size_t j = (size_t)(chave_hash(k) & (unsigned long long)(m->icap - 1));
        while (m->idx[j]) j = (j + 1) & (size_t)(m->icap - 1);
        m->idx[j] = m->n;
    }
}
static int mapa_remover(int h, const Val *k) {
    Mapa *m = mapas[h];
    int i = mapa_achar(m, k);
    if (i < 0) return 0;
    val_unref(&m->k[i]); val_unref(&m->v[i]);
    memmove(&m->k[i], &m->k[i + 1], (size_t)(m->n - i - 1) * sizeof(Val));
    memmove(&m->v[i], &m->v[i + 1], (size_t)(m->n - i - 1) * sizeof(Val));
    m->n--;
    mapa_reindexar(m);
    return 1;
}
static Val v_mapa(int h) { Val v = v_nada(); v.t = T_MAPA; v.lista = h; return v; }

static int lista_nova(void) {
    if (nlistas >= MAXLISTAS) erro("limite de %d listas atingido", MAXLISTAS);
    if (nlistas == caplistas) {
        int nc = caplistas ? caplistas * 2 : 256;
        Lista **q = realloc(listas, (size_t)nc * sizeof *q);
        if (!q) erro("sem memoria");
        listas = q; caplistas = nc;
    }
    Lista *l = calloc(1, sizeof *l);
    if (!l) erro("sem memoria");
    listas[nlistas] = l;
    return nlistas++;
}

static void lista_add(int h, const Val *v) {
    Lista *l = listas[h];
    if (l->n >= MAXITENS) erro("a lista encheu (maximo %d itens)", MAXITENS);
    if (l->n == l->cap) {
        int nc = l->cap ? l->cap * 2 : 8;
        if (nc > MAXITENS) nc = MAXITENS;
        Val *p = realloc(l->it, (size_t)nc * sizeof(Val));
        if (!p) erro("sem memoria");
        l->it = p;
        l->cap = nc;
    }
    val_ref(v);
    l->it[l->n++] = *v;
}

static void fmt_em(SB *b, const Val *v, int prof) {
    char tmp[64];
    switch (v->t) {
        case T_INT: snprintf(tmp, sizeof tmp, "%lld", v->i); sb_cat(b, tmp); un_sufixo(b, v); break;
        case T_DEC: fmt_dec(v->d, tmp, sizeof tmp); sb_cat(b, tmp); un_sufixo(b, v); break;
        case T_TXT: sb_cat(b, v->s); break;
        case T_BOOL: sb_cat(b, v->i ? "verdadeiro" : "falso"); break;
        case T_LISTA: {
            Lista *l = listas[v->lista];
            if (prof > 3) { sb_cat(b, "[...]"); break; }
            sb_putc(b, '[');
            for (int i = 0; i < l->n; i++) {
                if (i) sb_cat(b, ", ");
                if (l->it[i].t == T_TXT) { sb_putc(b, '"'); sb_cat(b, l->it[i].s); sb_putc(b, '"'); }
                else fmt_em(b, &l->it[i], prof + 1);
            }
            sb_putc(b, ']');
            break;
        }
        case T_MAPA: {
            Mapa *m = mapas[v->lista];
            if (prof > 3) { sb_cat(b, "{...}"); break; }
            sb_putc(b, '{');
            for (int i = 0; i < m->n; i++) {
                if (i) sb_cat(b, ", ");
                if (m->k[i].t == T_TXT) { sb_putc(b, '"'); sb_cat(b, m->k[i].s); sb_putc(b, '"'); }
                else fmt_em(b, &m->k[i], prof + 1);
                sb_cat(b, ": ");
                if (m->v[i].t == T_TXT) { sb_putc(b, '"'); sb_cat(b, m->v[i].s); sb_putc(b, '"'); }
                else fmt_em(b, &m->v[i], prof + 1);
            }
            sb_putc(b, '}');
            break;
        }
        case T_MEM:
            if (reg_viva(v)) { snprintf(tmp, sizeof tmp, "<memoria %zu bytes>", regs[v->lista].cap); sb_cat(b, tmp); }
            else sb_cat(b, "<memoria liberada>");
            break;
        case T_BIB: sb_cat(b, bibs[v->lista] ? "<biblioteca>" : "<biblioteca descarregada>"); break;
        default: sb_cat(b, "indisponivel");
    }
}

/* ---------- variaveis e escopos ---------- */
/* historico opcional de uma variavel: guarda os valores ANTERIORES (do mais antigo ao mais recente) */
typedef struct { Val *it; int n, lim; long long mud; } Hist;
static void hist_push(Hist *h, const Val *v) {
    if (h->n >= h->lim) {
        val_unref(&h->it[0]);
        memmove(&h->it[0], &h->it[1], (size_t)(h->n - 1) * sizeof(Val));
        h->n--;
    }
    val_ref(v);
    h->it[h->n++] = *v;
    h->mud++;
}
static void hist_liberar(Hist *h) {
    if (!h) return;
    for (int i = 0; i < h->n; i++) val_unref(&h->it[i]);
    free(h->it);
    free(h);
}
typedef struct { char nome[NOMEMAX]; Val v; int fixo; Hist *h; } Var;
typedef struct { Var *v; int n, cap; } Escopo;
static Escopo glob;
static Escopo *pilha[MAXPROF + 2];
static int sp_esc = 0;

static const char *RESERV[] = {"e", "ou", "nao", "n\xc3\xa3o", "verdadeiro", "falso", "em", "de", "ate", "at\xc3\xa9",
    "passo", "cada", "como", "sobrescrever", "depende", NULL};

static int reservado(const char *nome) {
    for (int i = 0; RESERV[i]; i++) if (!strcmp(RESERV[i], nome)) return 1;
    return achar_consulta(nome) >= 0;
}

static Var *achar_em(Escopo *e, const char *nome) {
    for (int i = 0; i < e->n; i++) if (strcmp(e->v[i].nome, nome) == 0) return &e->v[i];
    return NULL;
}

static Var *achar_var(const char *nome) {
    Var *r = NULL;
    if (sp_esc > 0) r = achar_em(pilha[sp_esc - 1], nome);
    if (!r) r = achar_em(&glob, nome);
    return r;
}

static Var *criar_em(Escopo *e, const char *nome, int max) {
    if (e->n >= max) erro("limite de %d variaveis atingido", max);
    if (e->n == e->cap) {
        int nc = e->cap ? e->cap * 2 : 16;
        if (nc > max) nc = max;
        Var *p = realloc(e->v, (size_t)nc * sizeof(Var));
        if (!p) erro("sem memoria");
        e->v = p;
        e->cap = nc;
    }
    Var *r = &e->v[e->n++];
    copiar(r->nome, nome, sizeof r->nome);
    r->v = v_nada();
    r->fixo = 0;
    r->h = NULL;
    return r;
}

static void definir(const char *nome, const Val *val) {
    if (reservado(nome)) erro("'%s' e um nome reservado da linguagem; escolha outro nome", nome);
    Var *r = achar_var(nome);
    if (r && r->fixo) erro("'%s' e uma constante: o valor dela nao pode mudar", nome);
    if (!r) r = sp_esc > 0 ? criar_em(pilha[sp_esc - 1], nome, MAXLOCAL) : criar_em(&glob, nome, MAXGLOB);
    if (r->h) hist_push(r->h, &r->v);
    val_ref(val);          /* primeiro segura o novo (pode ser o proprio texto antigo) */
    val_unref(&r->v);
    r->v = *val;
}

static void escopo_soltar_valores(Escopo *e) {
    for (int i = 0; i < e->n; i++) { val_unref(&e->v[i].v); e->v[i].v = v_nada(); if (e->v[i].h) { hist_liberar(e->v[i].h); e->v[i].h = NULL; } }
}

static void desempilhar_ate(int sp0) {
    while (sp_esc > sp0) {
        sp_esc--;
        escopo_soltar_valores(pilha[sp_esc]);
        free(pilha[sp_esc]->v);
        free(pilha[sp_esc]);
    }
}

/* ================= lexer de expressoes ================= */
enum { K_END, K_NUM, K_STR, K_ID, K_OP };
typedef struct { int k, ehint, colado, interp; long long i; double d; char *s; } Tok;

static int lex(const char *src, Tok *t, char *ar) {
    int n = 0;
    const char *s = src;
    char *a = ar;
    for (;;) {
        int esp = 0;
        while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') { s++; esp = 1; }
        if (!*s || *s == '#') break;
        if (n >= MAXTOK - 1) erro("linha complicada demais (mais de %d pedacos)", MAXTOK - 1);
        Tok *k = &t[n];
        memset(k, 0, sizeof *k);
        k->colado = (!esp && n > 0);
        unsigned char c = (unsigned char)*s;
        if (isdigit(c) || (c == '.' && isdigit((unsigned char)s[1]))) {
            const char *p = s;
            int ponto = 0;
            while (isdigit((unsigned char)*p) || (*p == '.' && !ponto && isdigit((unsigned char)p[1]))) {
                if (*p == '.') ponto = 1;
                p++;
            }
            size_t len = (size_t)(p - s);
            if (len > 40) erro("numero grande demais");
            char tmp[48];
            memcpy(tmp, s, len);
            tmp[len] = 0;
            if (isalpha((unsigned char)*p) || *p == '_' || (unsigned char)*p >= 128)
                erro("'%s%c...' mistura numero com letras; separe com espaco (ex.: 30 MB)", tmp, *p);
            k->k = K_NUM;
            if (ponto) k->d = atof(tmp);
            else {
                errno = 0;
                k->i = strtoll(tmp, NULL, 10);
                if (errno) erro("numero grande demais: %s", tmp);
                k->d = (double)k->i;
                k->ehint = 1;
            }
            s = p;
        } else if (c == '"' || (c == '$' && s[1] == '"')) {
            int interp = (c == '$'), prof_ch = 0;
            if (interp) s++;
            s++;
            k->s = a;
            k->interp = interp;
            while (*s && (*s != '"' || prof_ch > 0)) {
                if (interp && prof_ch > 0) {          /* dentro de { } vale tudo, ate as aspas */
                    if (*s == '{') prof_ch++;
                    else if (*s == '}') prof_ch--;
                    *a++ = *s++;
                    continue;
                }
                if (interp && *s == '{') {
                    if (s[1] == '{') { *a++ = *s++; *a++ = *s++; continue; }
                    prof_ch = 1; *a++ = *s++; continue;
                }
                if (*s == '\\' && s[1]) {
                    s++;
                    switch (*s) {
                        case 'n': *a++ = '\n'; break;
                        case 't': *a++ = '\t'; break;
                        case '"': *a++ = '"'; break;
                        case '\\': *a++ = '\\'; break;
                        default: *a++ = '\\'; *a++ = *s;
                    }
                    s++;
                } else *a++ = *s++;
            }
            if (!*s) erro(prof_ch > 0 ? "faltou fechar a chave '}' dentro do texto" : "aspas abertas: faltou fechar o texto com \"");
            *a++ = 0;
            s++;
            k->k = K_STR;
        } else if (isalpha(c) || c == '_' || c >= 128) {
            const char *p = s;
            while (isalnum((unsigned char)*p) || *p == '_' || (unsigned char)*p >= 128 ||
                   (*p == '.' && (isalpha((unsigned char)p[1]) || p[1] == '_' || (unsigned char)p[1] >= 128))) p++;
            size_t len = (size_t)(p - s);
            if (len >= NOMEMAX) erro("nome grande demais (maximo %d letras)", NOMEMAX - 1);
            memcpy(a, s, len);
            a[len] = 0;
            k->k = K_ID;
            k->s = a;
            a += len + 1;
            s = p;
        } else {
            char c2 = s[1];
            k->k = K_OP;
            k->s = a;
            if ((c == '<' || c == '>' || c == '=' || c == '!') && c2 == '=') {
                a[0] = (char)c; a[1] = '='; a[2] = 0; a += 3; s += 2;
            } else if (strchr("+-*/%^()[],<>=", c)) {
                a[0] = (char)c; a[1] = 0; a += 2; s++;
            } else erro("caractere inesperado '%c'", c);
        }
        n++;
    }
    memset(&t[n], 0, sizeof t[n]);
    t[n].k = K_END;
    t[n].s = (char *)"";
    return n;
}

/* ================= ajudantes de arquivo/pasta ================= */

static int fs_existe(const char *c) { struct stat st; return stat(c, &st) == 0; }
static int fs_eh_pasta(const char *c) { struct stat st; return stat(c, &st) == 0 && S_ISDIR(st.st_mode); }

static int fs_mkdir_p(const char *c) {
    char tmp[1024];
    copiar(tmp, c, sizeof tmp);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/' || *p == KAI_SEP2) {
            *p = 0;
            if (!KAI_ROOT_DRIVE(tmp) && !fs_eh_pasta(tmp) && mkdir(tmp, 0755) != 0 && errno != EEXIST) return 0;
            *p = '/';
        }
    }
    if (fs_eh_pasta(tmp)) return 1;
    return mkdir(tmp, 0755) == 0;
}

static int fs_copiar(const char *de, const char *para) {
    FILE *a = fopen(de, "rb");
    if (!a) return 0;
    FILE *b = fopen(para, "wb");
    if (!b) { fclose(a); return 0; }
    char buf[8192];
    size_t k;
    int ok = 1;
    while ((k = fread(buf, 1, sizeof buf, a)) > 0)
        if (fwrite(buf, 1, k, b) != k) { ok = 0; break; }
    fclose(a);
    if (fclose(b) != 0) ok = 0;
    return ok;
}

__attribute__((unused)) static int fs_ler_tudo(const char *c, char *buf, size_t n) {
    FILE *f = fopen(c, "rb");
    if (!f) return -1;
    size_t k = fread(buf, 1, n, f);
    int mais = fgetc(f) != EOF;
    fclose(f);
    buf[k < n ? k : n - 1] = 0;
    return mais ? -2 : (int)k;
}

/* ================= tarefas e blocos (tabelas) ================= */
typedef struct { char nome[NOMEMAX]; int linha, np; char p[8][NOMEMAX]; } Tarefa;
typedef struct { char nome[NOMEMAX]; int linha, nd, ativo, estado; char d[8][NOMEMAX]; int nent, nsai; char ent[6][256]; char sai[6][256]; } Bloco;
static Tarefa tarefas[256];
static Bloco blocos[256];
static int ntarefas = 0, nblocos = 0;
static Val g_ret;
static int g_seco = 0;     /* >0: avaliando sem executar (curto-circuito) */

static Tarefa *achar_tarefa(const char *n) {
    for (int i = 0; i < ntarefas; i++) if (!strcmp(tarefas[i].nome, n)) return &tarefas[i];
    return NULL;
}
/* apelido de cada arquivo carregado com: usar "modulo" como apelido */
static char *g_pref[128];
static void nome_no_modulo(char *out, size_t n, const char *nome) {
    if (g_arq >= 0 && g_arq < 128 && g_pref[g_arq]) snprintf(out, n, "%s.%s", g_pref[g_arq], nome);
    else copiar(out, nome, n);
}
/* dentro de um modulo com apelido, 'nome' vale 'apelido.nome'; fora dele (ou se nao achar) vale o nome puro */
static Tarefa *achar_tarefa_c(const char *n) {
    if (g_arq >= 0 && g_arq < 128 && g_pref[g_arq]) {
        char nm[NOMEMAX * 2];
        nome_no_modulo(nm, sizeof nm, n);
        Tarefa *t = achar_tarefa(nm);
        if (t) return t;
    }
    return achar_tarefa(n);
}
static Bloco *achar_bloco(const char *n) {
    for (int i = 0; i < nblocos; i++) if (!strcmp(blocos[i].nome, n)) return &blocos[i];
    return NULL;
}
static Val chamar_tarefa(Tarefa *t, Val *args, int n);

/* ================= aritmetica e comparacao ================= */

static Val aritmetica(char op, const Val *a, const Val *b);
static Val aritmetica_un(char op, const Val *a, const Val *b) {
    int ua = a->un, ub = b->un;
    Val x = *a, y = *b, r;
    x.un = y.un = 0;
    int pa = ua && UNID[ua].dim == 5, pb = ub && UNID[ub].dim == 5;
    switch (op) {
        case '+': case '-': {
            if (pb && !pa) {                        /* 200 + 10%  ->  200 mais 10% dele mesmo */
                double bx = como_dec(&x), p = como_dec(&y);
                return num_un(op == '+' ? bx + bx * p / 100.0 : bx - bx * p / 100.0, ua);
            }
            if (ua && ub && UNID[ua].dim != UNID[ub].dim)
                erro("nao da para %s %s com %s: sao medidas de tipos diferentes (%s e %s)", op == '+' ? "somar" : "subtrair",
                     UNID[ua].nome, UNID[ub].nome, DIMNOME[UNID[ua].dim], DIMNOME[UNID[ub].dim]);
            if (ua && ub && ua != ub && !pa) {
                Val y2 = v_dec(como_dec(&y) * UNID[ub].f / UNID[ua].f);
                r = aritmetica(op, &x, &y2);
            } else r = aritmetica(op, &x, &y);   /* mesma unidade, ou so um lado tem unidade (o outro vale na mesma) */
            r.un = ua ? ua : ub;
            return r;
        }
        case '*':
            if (pa && pb) return num_un(como_dec(&x) * como_dec(&y) / 100.0, UN_PCT);
            if (pa || pb) {
                const Val *o = pa ? &y : &x;
                double p = pa ? como_dec(&x) : como_dec(&y);
                return num_un(como_dec(o) * p / 100.0, pa ? ub : ua);
            }
            if (ua && ub) erro("nao da para multiplicar duas medidas (%s e %s)", UNID[ua].nome, UNID[ub].nome);
            r = aritmetica('*', &x, &y);
            r.un = ua ? ua : ub;
            return r;
        case '/':
            if (ua && ub) {
                if (UNID[ua].dim != UNID[ub].dim) erro("nao da para dividir %s por %s: sao medidas de tipos diferentes", UNID[ua].nome, UNID[ub].nome);
                double den = como_dec(&y) * UNID[ub].f;
                if (den == 0) erro("divisao por zero");
                return num_un(como_dec(&x) * UNID[ua].f / den, 0);
            }
            if (ub) erro("nao da para dividir %s por uma medida (%s); divida a medida pelo numero", "um numero", UNID[ub].nome);
            r = aritmetica('/', &x, &y);
            r.un = ua;
            return r;
        case '%':
            if (ub) erro("o divisor do resto nao pode ter unidade (%s)", UNID[ub].nome);
            r = aritmetica('%', &x, &y);
            r.un = ua;
            return r;
        default:
            erro("a potencia nao funciona com medidas; tire a unidade antes com sem_unidade()");
    }
}

static Val aritmetica(char op, const Val *a, const Val *b) {
    if (g_seco) return v_nada();
    if (a->t == T_NADA || b->t == T_NADA) return v_nada();
    if (op == '+' && (a->t == T_TXT || b->t == T_TXT)) {
        const char *x = fmt_val(a), *y = fmt_val(b);
        size_t lx = strlen(x), ly = strlen(y);
        char *r = str_nova(lx + ly);
        memcpy(r, x, lx);
        memcpy(r + lx, y, ly);
        return v_txt_pronto(r);
    }
    if ((a->un || b->un) && es_num(a) && es_num(b)) return aritmetica_un(op, a, b);
    if (!es_num(a) || !es_num(b))
        erro("nao da para usar '%c' entre %s e %s", op, nome_tipo(a->t), nome_tipo(b->t));
    if (a->t == T_INT && b->t == T_INT) {
        long long x = a->i, y = b->i, r;
        switch (op) {
            case '+': if (!__builtin_add_overflow(x, y, &r)) return v_int(r); break;
            case '-': if (!__builtin_sub_overflow(x, y, &r)) return v_int(r); break;
            case '*': if (!__builtin_mul_overflow(x, y, &r)) return v_int(r); break;
            case '/':
                if (y == 0) erro("divisao por zero");
                if (!(x == LLONG_MIN && y == -1) && x % y == 0) return v_int(x / y);
                break;
            case '%':
                if (y == 0) erro("resto da divisao por zero");
                if (y == -1) return v_int(0);
                return v_int(x % y);
            case '^':
                if (y >= 0 && y <= 64) {
                    double p = pow((double)x, (double)y);
                    if (fabs(p) < 9e15) { long long r2 = 1; for (long long k = 0; k < y; k++) r2 *= x; return v_int(r2); }
                }
                break;
        }
    }
    double x = como_dec(a), y = como_dec(b);
    switch (op) {
        case '+': return v_dec(x + y);
        case '-': return v_dec(x - y);
        case '*': return v_dec(x * y);
        case '/': if (y == 0) erro("divisao por zero"); return v_dec(x / y);
        case '%': if (y == 0) erro("resto da divisao por zero"); return v_dec(fmod(x, y));
        default: return v_dec(pow(x, y));
    }
}

static int val_igual(const Val *a, const Val *b) {
    if (es_num(a) && es_num(b)) {
        if (a->un && b->un && a->un != b->un) { double x, y; return un_pares(a, b, &x, &y) && x == y; }
        if (a->t == T_INT && b->t == T_INT) return a->i == b->i;
        return como_dec(a) == como_dec(b);
    }
    if (a->t != b->t) return 0;
    switch (a->t) {
        case T_TXT: return strcmp(a->s, b->s) == 0;
        case T_BOOL: return a->i == b->i;
        case T_LISTA: case T_MAPA: return a->lista == b->lista;
        case T_MEM: return a->lista == b->lista && a->i == b->i;
        case T_BIB: return a->lista == b->lista;
        default: return 0;
    }
}

static Val comparar(const char *op, const Val *a, const Val *b) {
    int eq = !strcmp(op, "==") || !strcmp(op, "=");
    int ne = !strcmp(op, "!=");
    if (a->t == T_NADA || b->t == T_NADA) return v_bool(ne);
    if (eq) return v_bool(val_igual(a, b));
    if (ne) return v_bool(!val_igual(a, b));
    int c;
    if (es_num(a) && es_num(b)) {
        if (a->un && b->un && a->un != b->un) {
            double x, y;
            if (!un_pares(a, b, &x, &y)) erro("nao da para comparar %s com %s: sao medidas de tipos diferentes", UNID[a->un].nome, UNID[b->un].nome);
            c = (x > y) - (x < y);
        } else if (a->t == T_INT && b->t == T_INT) c = (a->i > b->i) - (a->i < b->i);
        else { double x = como_dec(a), y = como_dec(b); c = (x > y) - (x < y); }
    } else if (a->t == T_TXT && b->t == T_TXT) c = strcmp(a->s, b->s);
    else erro("nao da para comparar %s com %s usando '%s'", nome_tipo(a->t), nome_tipo(b->t), op);
    if (!strcmp(op, "<")) return v_bool(c < 0);
    if (!strcmp(op, ">")) return v_bool(c > 0);
    if (!strcmp(op, "<=")) return v_bool(c <= 0);
    return v_bool(c >= 0);
}

/* ================= funcoes embutidas ================= */

static void nargs(const char *f, int n, int min, int max) {
    if (n >= min && n <= max) return;
    if (min == max) erro("%s() espera %d argumento(s), recebeu %d", f, min, n);
    erro("%s() espera de %d a %d argumentos, recebeu %d", f, min, max, n);
}
static double arg_num(const char *f, const Val *v) {
    if (!es_num(v)) erro("%s() precisa de numero, mas recebeu %s", f, nome_tipo(v->t));
    return como_dec(v);
}
static const char *arg_txt(const char *f, const Val *v) {
    if (v->t != T_TXT) erro("%s() precisa de texto, mas recebeu %s", f, nome_tipo(v->t));
    return v->s;
}
static long long arg_int(const char *f, const Val *v) {
    if (v->t == T_INT) return v->i;
    if (v->t == T_DEC && v->d == floor(v->d) && fabs(v->d) < 9e18) return (long long)v->d;
    erro("%s() precisa de numero inteiro, mas recebeu %s", f, nome_tipo(v->t));
}
static int utf8_len(const char *s) { int n = 0; for (; *s; s++) if (((unsigned char)*s & 0xC0) != 0x80) n++; return n; }
static Val int_ou_dec(double r) { return fabs(r) < 9e15 ? v_int((long long)r) : v_dec(r); }

/* ---------- leitura/escrita tipada em regioes ---------- */
enum { M_BYTE, M_I16, M_I32, M_I64, M_F32, M_F64, M_TXT };

static int mem_tipo(const char *f, const char *s) {
    if (!strcmp(s, "byte")) return M_BYTE;
    if (!strcmp(s, "inteiro16")) return M_I16;
    if (!strcmp(s, "inteiro32")) return M_I32;
    if (!strcmp(s, "inteiro64") || !strcmp(s, "inteiro")) return M_I64;
    if (!strcmp(s, "decimal32")) return M_F32;
    if (!strcmp(s, "decimal64") || !strcmp(s, "decimal")) return M_F64;
    if (!strcmp(s, "texto")) return M_TXT;
    erro("%s: tipo '%s' desconhecido (use: byte, inteiro16, inteiro32, inteiro64, decimal32, decimal64, texto)", f, s);
}

static size_t mem_tam(int tp) {
    switch (tp) { case M_BYTE: return 1; case M_I16: return 2; case M_I32: case M_F32: return 4; default: return 8; }
}

static void mem_checar(const char *f, const Regiao *r, long long pos, size_t tam) {
    if (pos < 1) erro("%s: a primeira posicao da regiao e 1 (recebeu %lld)", f, pos);
    if ((unsigned long long)(pos - 1) + tam > r->cap)
        erro("%s: posicao %lld com %zu byte(s) passa do fim da regiao (ela tem %zu bytes)", f, pos, tam, r->cap);
}

static Val mem_ler(const char *f, Regiao *r, long long pos, int tp) {
    if (tp == M_TXT) {
        mem_checar(f, r, pos, 1);
        size_t p = (size_t)(pos - 1), q = p;
        while (q < r->cap && r->d[q]) q++;
        return v_txt_n((const char *)(r->d + p), q - p);
    }
    size_t tam = mem_tam(tp);
    mem_checar(f, r, pos, tam);
    const unsigned char *p = r->d + (pos - 1);
    switch (tp) {
        case M_BYTE: return v_int(p[0]);
        case M_I16: { int16_t x; memcpy(&x, p, 2); return v_int(x); }
        case M_I32: { int32_t x; memcpy(&x, p, 4); return v_int(x); }
        case M_I64: { int64_t x; memcpy(&x, p, 8); return v_int(x); }
        case M_F32: { float x; memcpy(&x, p, 4); return v_dec((double)x); }
        default: { double x; memcpy(&x, p, 8); return v_dec(x); }
    }
}

static void mem_marcar(Regiao *r, long long pos, size_t tam) {
    size_t fim = (size_t)(pos - 1) + tam;
    if (fim > r->usado) r->usado = fim;
}

static void mem_escrever(const char *f, Regiao *r, long long pos, int tp, const Val *v) {
    if (r->so_leitura) erro("%s: essa regiao esta protegida contra escrita (use: proteger nome leitura_escrita)", f);
    if (tp == M_TXT) {
        if (v->t != T_TXT) erro("%s: para gravar como texto o valor precisa ser texto, mas e %s", f, nome_tipo(v->t));
        size_t n = strlen(v->s) + 1;
        mem_checar(f, r, pos, n);
        memcpy(r->d + (pos - 1), v->s, n);
        mem_marcar(r, pos, n);
        return;
    }
    size_t tam = mem_tam(tp);
    mem_checar(f, r, pos, tam);
    unsigned char *p = r->d + (pos - 1);
    if (tp == M_F32 || tp == M_F64) {
        if (!es_num(v)) erro("%s: so da para gravar numero em decimal, mas e %s", f, nome_tipo(v->t));
        if (tp == M_F32) { float x = (float)como_dec(v); memcpy(p, &x, 4); }
        else { double x = como_dec(v); memcpy(p, &x, 8); }
    } else {
        if (v->t != T_INT) erro("%s: para gravar inteiro o valor precisa ser inteiro, mas e %s", f, nome_tipo(v->t));
        long long x = v->i;
        if (tp == M_BYTE && (x < 0 || x > 255)) erro("%s: um byte vai de 0 a 255 (recebeu %lld)", f, x);
        if (tp == M_I16 && (x < -32768 || x > 32767)) erro("%s: inteiro16 vai de -32768 a 32767 (recebeu %lld)", f, x);
        if (tp == M_I32 && (x < -2147483648LL || x > 2147483647LL)) erro("%s: inteiro32 nao comporta %lld", f, x);
        if (tp == M_BYTE) p[0] = (unsigned char)x;
        else if (tp == M_I16) { int16_t y = (int16_t)x; memcpy(p, &y, 2); }
        else if (tp == M_I32) { int32_t y = (int32_t)x; memcpy(p, &y, 4); }
        else { int64_t y = (int64_t)x; memcpy(p, &y, 8); }
    }
    mem_marcar(r, pos, tam);
}



/* ---------- estruturas (layout de campos dentro de uma regiao; sem preenchimento) ---------- */
#define MAXESTR 64
#define MAXCAMPOS 32
typedef struct { char nome[NOMEMAX]; int tp; size_t off, tam; } Campo;
typedef struct { char nome[NOMEMAX]; int nc; size_t tam; Campo c[MAXCAMPOS]; } Estrutura;
static Estrutura estruturas[MAXESTR];
static int nestruturas = 0;

static Estrutura *achar_estrutura(const char *n) {
    for (int i = 0; i < nestruturas; i++) if (!strcmp(estruturas[i].nome, n)) return &estruturas[i];
    return NULL;
}

static void definir_estrutura(int ini, int fim, Estrutura *E) {
    size_t off = 0;
    for (int j = ini + 1; j < fim; j++) {
        Linha *L = &lin[j];
        g_arq = L->arq; g_num = L->num;
        if (L->tipo == L_VAZIO) continue;
        Tok tk[MAXTOK];
        char ar[ARENA];
        lex(L->txt, tk, ar);
        if (tk[0].k != K_ID || tk[1].k != K_ID) erro("em uma estrutura cada linha e: nome tipo   (ex.: x inteiro32   ou   nome texto 16)");
        if (E->nc >= MAXCAMPOS) erro("estrutura com campos demais (maximo %d)", MAXCAMPOS);
        for (int k = 0; k < E->nc; k++) if (!strcmp(E->c[k].nome, tk[0].s)) erro("o campo '%s' aparece duas vezes", tk[0].s);
        Campo *C = &E->c[E->nc];
        copiar(C->nome, tk[0].s, sizeof C->nome);
        C->tp = mem_tipo("estrutura", tk[1].s);
        size_t tam = mem_tam(C->tp);
        int p = 2;
        if (C->tp == M_TXT) {
            tam = 32;
            if (tk[2].k == K_NUM) {
                if (!tk[2].ehint || tk[2].i < 2 || tk[2].i > 4096) erro("o tamanho do texto precisa ser um inteiro de 2 a 4096");
                tam = (size_t)tk[2].i;
                p = 3;
            }
        }
        if (tk[p].k != K_END) erro("sobrou algo no fim do campo '%s'", C->nome);
        C->off = off; C->tam = tam; off += tam;
        E->nc++;
    }
    if (E->nc == 0) erro("a estrutura '%s' esta vazia", E->nome);
    if ((long long)off > MAXREGBYTES) erro("a estrutura '%s' e grande demais", E->nome);
    E->tam = off;
}

static void campo_resolver(const char *f, const Regiao *r, const char *nome, long long *pos, int *tp, size_t *tam) {
    if (!r->est) erro("%s: essa regiao nao tem estrutura (crie com: reservar estrutura nome em x)", f);
    const Estrutura *E = &estruturas[r->est - 1];
    for (int i = 0; i < E->nc; i++)
        if (!strcmp(E->c[i].nome, nome)) { *pos = (long long)E->c[i].off + 1; *tp = E->c[i].tp; *tam = E->c[i].tam; return; }
    erro("%s: a estrutura '%s' nao tem o campo '%s'", f, E->nome, nome);
}

static Val campo_ler(const char *f, Regiao *r, const char *nome) {
    long long pos; int tp; size_t tam;
    campo_resolver(f, r, nome, &pos, &tp, &tam);
    return mem_ler(f, r, pos, tp);
}

static void campo_escrever(const char *f, Regiao *r, const char *nome, const Val *v) {
    long long pos; int tp; size_t tam;
    campo_resolver(f, r, nome, &pos, &tp, &tam);
    if (tp == M_TXT && v->t == T_TXT && strlen(v->s) + 1 > tam)
        erro("%s: o texto nao cabe no campo '%s' (%zu bytes, contando o fim do texto)", f, nome, tam);
    mem_escrever(f, r, pos, tp, v);
}

static int try_numero(const char *s, Val *out);

static Val parse_numero(const char *s, const char *f) {
    char *e;
    while (*s == ' ') s++;
    errno = 0;
    long long i = strtoll(s, &e, 10);
    if (e != s && !errno) { while (*e == ' ') e++; if (!*e) return v_int(i); }
    double d = strtod(s, &e);
    if (e != s) { while (*e == ' ') e++; if (!*e) return v_dec(d); }
    erro("%s: '%s' nao e um numero", f, s);
}

static int cmp_val(const void *a, const void *b) {
    const Val *x = a, *y = b;
    if (x->t == T_TXT) return strcmp(x->s, y->s);
    double p = como_dec(x), q = como_dec(y);
    return (p > q) - (p < q);
}

/* processos iniciados por iniciar_processo (so esses podem ser esperados e encerrados) */
#define MAXFILHOS 64
typedef struct { pid_t pid; int ativo, codigo; void *h; } Filho;
static Filho filhos[MAXFILHOS];
static int nfilhos = 0;
static Filho *achar_filho(long long pid) {
    for (int i = 0; i < nfilhos; i++) if (filhos[i].pid == pid && (filhos[i].ativo || filhos[i].codigo >= 0)) return &filhos[i];
    return NULL;
}
/* devolve 1 se ainda esta rodando */
#ifdef _WIN32
static int filho_atualizar(Filho *fh) {
    if (!fh->ativo) return 0;
    DWORD ec = 0;
    if (fh->h && GetExitCodeProcess((HANDLE)fh->h, &ec) && ec == STILL_ACTIVE) return 1;
    fh->codigo = fh->h ? (int)ec : 1;
    if (fh->h) { CloseHandle((HANDLE)fh->h); fh->h = NULL; }
    fh->ativo = 0;
    return 0;
}
#else
static int filho_atualizar(Filho *fh) {
    if (!fh->ativo) return 0;
    int st;
    pid_t r = waitpid(fh->pid, &st, WNOHANG);
    if (r == fh->pid) { fh->ativo = 0; fh->codigo = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + (WIFSIGNALED(st) ? WTERMSIG(st) : 0); return 0; }
    return 1;
}
#endif

/* construtor de texto que mora na pilha de temporarios: se um erro interromper a conta, o proprio
   fim do comando (ou o 'tentar') solta o buffer. O slot guarda o ponteiro atual do texto. */
static size_t tb_novo(void) {
    char *p = str_nova(0);
    tmp_empurrar(p);
    return tmp_n - 1;
}
static void tb_cat(size_t slot, const char *t, size_t n) {
    Str *x = STR_DE(tmp_pilha[slot]);
    Str *nx = realloc(x, sizeof(Str) + x->len + n);
    if (!nx) erro("sem memoria");
    memcpy(nx->s + nx->len, t, n);
    nx->len += n;
    nx->s[nx->len] = 0;
    tmp_pilha[slot] = nx->s;
}

/* ================= JSON e datas ================= */
typedef struct { const char *s; size_t p, n; } JP;

static void json_ws(JP *j) { while (j->p < j->n && (j->s[j->p] == ' ' || j->s[j->p] == '\t' || j->s[j->p] == '\n' || j->s[j->p] == '\r')) j->p++; }
static void json_erro(JP *j, const char *o) { erro("json_ler: %s (na posicao %zu)", o, j->p + 1); }
static void utf8_cat(size_t slot, unsigned cp) {
    char b[4]; size_t k;
    if (cp < 0x80) { b[0] = (char)cp; k = 1; }
    else if (cp < 0x800) { b[0] = (char)(0xC0 | (cp >> 6)); b[1] = (char)(0x80 | (cp & 0x3F)); k = 2; }
    else if (cp < 0x10000) { b[0] = (char)(0xE0 | (cp >> 12)); b[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); b[2] = (char)(0x80 | (cp & 0x3F)); k = 3; }
    else { b[0] = (char)(0xF0 | (cp >> 18)); b[1] = (char)(0x80 | ((cp >> 12) & 0x3F)); b[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); b[3] = (char)(0x80 | (cp & 0x3F)); k = 4; }
    tb_cat(slot, b, k);
}
static unsigned json_hex4(JP *j) {
    if (j->p + 4 > j->n) json_erro(j, "escape \\u incompleto");
    unsigned v = 0;
    for (int i = 0; i < 4; i++) {
        char c = j->s[j->p++];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
        else json_erro(j, "escape \\u invalido");
    }
    return v;
}
static Val json_texto_lit(JP *j) {
    j->p++;                                    /* aspas de abertura */
    size_t slot = tb_novo();
    for (;;) {
        if (j->p >= j->n) json_erro(j, "texto sem aspas de fechamento");
        char c = j->s[j->p++];
        if (c == '"') break;
        if ((unsigned char)c < 0x20) json_erro(j, "caractere de controle dentro do texto");
        if (c != '\\') { tb_cat(slot, &c, 1); continue; }
        if (j->p >= j->n) json_erro(j, "escape incompleto");
        char e = j->s[j->p++];
        switch (e) {
            case 'n': tb_cat(slot, "\n", 1); break;
            case 't': tb_cat(slot, "\t", 1); break;
            case 'r': tb_cat(slot, "\r", 1); break;
            case 'b': tb_cat(slot, "\b", 1); break;
            case 'f': tb_cat(slot, "\f", 1); break;
            case '/': case '"': case '\\': tb_cat(slot, &e, 1); break;
            case 'u': {
                unsigned cp = json_hex4(j);
                if (cp >= 0xD800 && cp < 0xDC00) {
                    if (j->p + 1 < j->n && j->s[j->p] == '\\' && j->s[j->p + 1] == 'u') {
                        j->p += 2;
                        unsigned lo = json_hex4(j);
                        if (lo < 0xDC00 || lo > 0xDFFF) json_erro(j, "par de surrogates invalido");
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    } else json_erro(j, "surrogate sozinho");
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) json_erro(j, "surrogate sozinho");
                utf8_cat(slot, cp);
                break;
            }
            default: json_erro(j, "escape desconhecido");
        }
    }
    Val v = v_nada();
    v.t = T_TXT; v.s = tmp_pilha[slot];
    return v;
}
static Val json_valor(JP *j, int prof) {
    if (prof > 100) json_erro(j, "aninhado demais (maximo 100 niveis)");
    json_ws(j);
    if (j->p >= j->n) json_erro(j, "faltou um valor");
    char c = j->s[j->p];
    if (c == '{') {
        j->p++;
        int h = mapa_novo();
        json_ws(j);
        if (j->p < j->n && j->s[j->p] == '}') { j->p++; return v_mapa(h); }
        for (;;) {
            json_ws(j);
            if (j->p >= j->n || j->s[j->p] != '"') json_erro(j, "esperava o nome de um campo entre aspas");
            Val k = json_texto_lit(j);
            json_ws(j);
            if (j->p >= j->n || j->s[j->p] != ':') json_erro(j, "faltou ':' depois do nome do campo");
            j->p++;
            Val v = json_valor(j, prof + 1);
            mapa_guardar(h, &k, &v);
            json_ws(j);
            if (j->p < j->n && j->s[j->p] == ',') { j->p++; continue; }
            if (j->p < j->n && j->s[j->p] == '}') { j->p++; break; }
            json_erro(j, "esperava ',' ou '}'");
        }
        return v_mapa(h);
    }
    if (c == '[') {
        j->p++;
        int h = lista_nova();
        json_ws(j);
        if (j->p < j->n && j->s[j->p] == ']') { j->p++; return v_lista(h); }
        for (;;) {
            Val v = json_valor(j, prof + 1);
            lista_add(h, &v);
            json_ws(j);
            if (j->p < j->n && j->s[j->p] == ',') { j->p++; continue; }
            if (j->p < j->n && j->s[j->p] == ']') { j->p++; break; }
            json_erro(j, "esperava ',' ou ']'");
        }
        return v_lista(h);
    }
    if (c == '"') return json_texto_lit(j);
    if (j->n - j->p >= 4 && !strncmp(j->s + j->p, "true", 4)) { j->p += 4; return v_bool(1); }
    if (j->n - j->p >= 5 && !strncmp(j->s + j->p, "false", 5)) { j->p += 5; return v_bool(0); }
    if (j->n - j->p >= 4 && !strncmp(j->s + j->p, "null", 4)) { j->p += 4; return v_nada(); }
    if (c == '-' || (c >= '0' && c <= '9')) {
        size_t q = j->p;
        int real = 0;
        if (j->s[q] == '-') q++;
        size_t d0 = q;
        while (q < j->n && j->s[q] >= '0' && j->s[q] <= '9') q++;
        if (q == d0) json_erro(j, "numero invalido");
        if (q < j->n && j->s[q] == '.') { real = 1; q++; size_t f0 = q; while (q < j->n && j->s[q] >= '0' && j->s[q] <= '9') q++; if (q == f0) json_erro(j, "numero invalido"); }
        if (q < j->n && (j->s[q] == 'e' || j->s[q] == 'E')) {
            real = 1; q++;
            if (q < j->n && (j->s[q] == '+' || j->s[q] == '-')) q++;
            size_t e0 = q; while (q < j->n && j->s[q] >= '0' && j->s[q] <= '9') q++;
            if (q == e0) json_erro(j, "numero invalido");
        }
        char buf[64];
        size_t len = q - j->p;
        if (len >= sizeof buf) json_erro(j, "numero grande demais");
        memcpy(buf, j->s + j->p, len);
        buf[len] = 0;
        j->p = q;
        if (!real) { errno = 0; long long x = strtoll(buf, NULL, 10); if (!errno) return v_int(x); }
        return v_dec(atof(buf));
    }
    json_erro(j, "valor invalido");
    return v_nada();
}

static void jw_texto(size_t slot, const char *t) {
    tb_cat(slot, "\"", 1);
    for (const unsigned char *p = (const unsigned char *)t; *p; p++) {
        switch (*p) {
            case '"': tb_cat(slot, "\\\"", 2); break;
            case '\\': tb_cat(slot, "\\\\", 2); break;
            case '\n': tb_cat(slot, "\\n", 2); break;
            case '\r': tb_cat(slot, "\\r", 2); break;
            case '\t': tb_cat(slot, "\\t", 2); break;
            default:
                if (*p < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", *p); tb_cat(slot, b, 6); }
                else tb_cat(slot, (const char *)p, 1);
        }
    }
    tb_cat(slot, "\"", 1);
}
static void jw_quebra(size_t slot, int indent, int nivel) {
    if (indent <= 0) return;
    tb_cat(slot, "\n", 1);
    for (int i = 0; i < indent * nivel; i++) tb_cat(slot, " ", 1);
}
static void json_escrever(size_t slot, const Val *v, int indent, int nivel) {
    if (nivel > 100) erro("json_texto: valor aninhado demais (ou com ciclo)");
    char b[64];
    switch (v->t) {
        case T_NADA: tb_cat(slot, "null", 4); break;
        case T_BOOL: tb_cat(slot, v->i ? "true" : "false", v->i ? 4 : 5); break;
        case T_INT: snprintf(b, sizeof b, "%lld", v->i); tb_cat(slot, b, strlen(b)); break;
        case T_DEC:
            if (isnan(v->d) || isinf(v->d)) tb_cat(slot, "null", 4);
            else {
                snprintf(b, sizeof b, "%.15g", v->d);              /* o menor numero de casas que le de volta igual */
                if (strtod(b, NULL) != v->d) snprintf(b, sizeof b, "%.17g", v->d);
                tb_cat(slot, b, strlen(b));
            }
            break;
        case T_TXT: jw_texto(slot, v->s); break;
        case T_LISTA: {
            Lista *l = listas[v->lista];
            if (l->n == 0) { tb_cat(slot, "[]", 2); break; }
            tb_cat(slot, "[", 1);
            for (int i = 0; i < l->n; i++) {
                if (i) tb_cat(slot, indent > 0 ? "," : ",", 1);
                jw_quebra(slot, indent, nivel + 1);
                json_escrever(slot, &l->it[i], indent, nivel + 1);
            }
            jw_quebra(slot, indent, nivel);
            tb_cat(slot, "]", 1);
            break;
        }
        case T_MAPA: {
            Mapa *m = mapas[v->lista];
            if (m->n == 0) { tb_cat(slot, "{}", 2); break; }
            tb_cat(slot, "{", 1);
            for (int i = 0; i < m->n; i++) {
                if (i) tb_cat(slot, ",", 1);
                jw_quebra(slot, indent, nivel + 1);
                if (m->k[i].t == T_TXT) jw_texto(slot, m->k[i].s);
                else { snprintf(b, sizeof b, "\"%lld\"", m->k[i].i); tb_cat(slot, b, strlen(b)); }
                tb_cat(slot, indent > 0 ? ": " : ":", indent > 0 ? 2 : 1);
                json_escrever(slot, &m->v[i], indent, nivel + 1);
            }
            jw_quebra(slot, indent, nivel);
            tb_cat(slot, "}", 1);
            break;
        }
        default: erro("json_texto: nao da para converter %s para JSON", nome_tipo(v->t));
    }
}

/* ---------- datas (segundos desde 1970, no fuso do aparelho) ---------- */
static const char *NOMES_MES[] = {"janeiro", "fevereiro", "mar\xc3\xa7o", "abril", "maio", "junho", "julho", "agosto", "setembro", "outubro", "novembro", "dezembro"};
static const char *NOMES_SEMANA[] = {"domingo", "segunda", "ter\xc3\xa7" "a", "quarta", "quinta", "sexta", "s\xc3\xa1" "bado"};
static long long dias_civil(long long y, int m, int d) {   /* dias desde 1970-01-01 (calendario gregoriano) */
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400;
    long long yoe = y - era * 400;
    long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static struct tm *tm_de(const char *f, long long seg) {
    time_t t = (time_t)seg;
    struct tm *r = localtime(&t);
    if (!r) erro("%s(): data fora do que o sistema consegue representar", f);
    return r;
}
static Val data_construir(const char *f, long long a, long long mo, long long d, long long h, long long mi, long long se) {
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 23 || mi < 0 || mi > 59 || se < 0 || se > 59 || a < 1 || a > 9999)
        erro("%s(): data ou hora invalida (%lld-%lld-%lld %lld:%lld:%lld)", f, a, mo, d, h, mi, se);
    struct tm t;
    memset(&t, 0, sizeof t);
    t.tm_year = (int)a - 1900; t.tm_mon = (int)mo - 1; t.tm_mday = (int)d; t.tm_hour = (int)h; t.tm_min = (int)mi; t.tm_sec = (int)se;
    t.tm_isdst = -1;
    time_t r = mktime(&t);
    if (r == (time_t)-1 || t.tm_mday != (int)d || t.tm_mon != (int)mo - 1)
        erro("%s(): essa data nao existe (%lld-%lld-%lld)", f, a, mo, d);
    return v_int((long long)r);
}

static const char *FUNCOES[] = {"abs", "absoluto", "acessivel", "afinidade", "agora", "aleatorio", "anterior", "aparar", "arco_cosseno", "arco_seno", "arco_tangente", "argumento", "arredondar", "binario", "booleano", "bytes_de", "bytes_usados", "campos", "chamar_nativa", "chaves", "comeca_com", "contem", "converter", "cosseno", "data_arquivo", "data_criar", "data_formatar", "data_ler", "data_parte", "de_hexadecimal", "decimal", "dias_entre", "disponivel", "dispositivos", "e_pasta", "em_teste", "endereco", "esperar_processo", "euler", "existe", "existe_nativa", "exponencial", "formatar", "hexadecimal", "historico_de", "info_dispositivo", "iniciar_processo", "inteiro", "json_ler", "json_texto", "juntar", "ler_arquivo", "ler_memoria", "limite_sistema", "linhas_de", "lista", "listar_pasta", "logaritmo", "logaritmo_10", "logaritmo_natural", "maiusculas", "mapa", "maximo", "medida", "minimo", "minusculas", "mudancas", "numero", "pedaco", "pegar", "pi", "piso", "posicao_de", "potencia", "processo_info", "processo_vivo", "protecao", "raiz", "raiz_n", "reinterpretar", "resto", "sem_unidade", "seno", "separar", "somar_dias", "substituir", "tamanho", "tamanho_arquivo", "tangente", "tem", "termina_com", "teto", "texto", "tipo", "total_argumentos", "unidade_de", "valores", "zeros", NULL};
static int dist(const char *a, const char *b);
static const char *sugerir_funcao(const char *nome) {
    static char sug[NOMEMAX * 2 + 40];
    sug[0] = 0;
    const char *melhor = NULL;
    int md = 3;
    for (int i = 0; FUNCOES[i]; i++) { int d = dist(nome, FUNCOES[i]); if (d < md) { md = d; melhor = FUNCOES[i]; } }
    for (int i = 0; i < ntarefas; i++) { int d = dist(nome, tarefas[i].nome); if (d < md) { md = d; melhor = tarefas[i].nome; } }
    if (melhor) snprintf(sug, sizeof sug, ". Voce quis dizer '%s'?", melhor);
    return sug;
}

static Val chamar(const char *f, Val *a, int n) {
    Tarefa *tf = achar_tarefa_c(f);
    if (tf) return chamar_tarefa(tf, a, n);
    if (strcmp(f, "disponivel") && strcmp(f, "tipo") && strcmp(f, "texto") && strcmp(f, "lista") && strcmp(f, "booleano"))
        for (int i = 0; i < n; i++) if (a[i].t == T_NADA) return v_nada();
    char tmp[TXT * 2];
    if (n >= 1 && (!strcmp(f, "abs") || !strcmp(f, "absoluto") || !strcmp(f, "arredondar") || !strcmp(f, "piso") ||
                   !strcmp(f, "teto") || !strcmp(f, "minimo") || !strcmp(f, "maximo"))) {
        int u0 = 0;                    /* conta com medidas: faz a conta no numero e devolve com a unidade */
        for (int i = 0; i < n && !u0; i++) if (es_num(&a[i]) && a[i].un) u0 = a[i].un;
        if (u0) {
            Val b2[64];
            for (int i = 0; i < n; i++) {
                b2[i] = a[i];
                if (es_num(&b2[i]) && b2[i].un) {
                    if (b2[i].un == u0) b2[i].un = 0;
                    else {
                        double cx;
                        if (!un_conv(&b2[i], u0, &cx)) erro("%s(): nao da para misturar %s com %s", f, UNID[b2[i].un].nome, UNID[u0].nome);
                        b2[i] = v_dec(cx);
                    }
                }
            }
            Val rr = chamar(f, b2, n);
            if (es_num(&rr)) rr.un = u0;
            return rr;
        }
    }
    if (!strcmp(f, "disponivel")) { nargs(f, n, 1, 1); return v_bool(a[0].t != T_NADA); }
    if (!strcmp(f, "tipo")) { nargs(f, n, 1, 1); return v_txt((es_num(&a[0]) && a[0].un) ? "medida" : nome_tipo(a[0].t)); }
    if (!strcmp(f, "converter")) {
        nargs(f, n, 2, 2);
        int u = un_achar(arg_txt(f, &a[1]));
        if (!u) erro("converter(): unidade desconhecida '%s' (use B, KB, MB, GB, TB, ms, s, min, h, d, mm, cm, m, km, g, kg ou %%)", a[1].s);
        if (!es_num(&a[0]) || !a[0].un) erro("converter() precisa de uma medida (ex.: 512 MB); para dar unidade a um numero use medida(valor, \"MB\")");
        double cx;
        if (!un_conv(&a[0], u, &cx)) erro("converter(): nao da para converter %s para %s", UNID[a[0].un].nome, UNID[u].nome);
        Val cr = v_dec(cx);
        cr.un = u;
        return cr;
    }
    if (!strcmp(f, "medida")) {
        nargs(f, n, 2, 2);
        int u = un_achar(arg_txt(f, &a[1]));
        if (!u) erro("medida(): unidade desconhecida '%s'", a[1].s);
        if (!es_num(&a[0])) erro("medida() precisa de um numero, mas recebeu %s", nome_tipo(a[0].t));
        if (a[0].un) erro("medida(): o valor ja tem unidade (%s); use converter()", UNID[a[0].un].nome);
        Val mr = a[0];
        mr.un = u;
        return mr;
    }
    if (!strcmp(f, "sem_unidade")) {
        nargs(f, n, 1, 1);
        Val sr = a[0];
        sr.un = 0;
        return sr;
    }
    if (!strcmp(f, "unidade_de")) {
        nargs(f, n, 1, 1);
        return v_txt(es_num(&a[0]) ? UNID[a[0].un].nome : "");
    }
    if (!strcmp(f, "anterior") || !strcmp(f, "historico_de") || !strcmp(f, "mudancas")) {
        nargs(f, n, 1, f[0] == 'a' ? 2 : 1);
        if (a[0].t != T_TXT) erro("%s() precisa do nome de uma variavel", f);
        Var *hv = achar_var(a[0].s);
        if (!hv) erro("a variavel '%s' ainda nao existe", a[0].s);
        if (!hv->h) erro("a variavel '%s' nao tem historico (ligue com: historico %s)", a[0].s, a[0].s);
        if (f[0] == 'm') return v_int(hv->h->mud);
        if (f[0] == 'h') {
            int hl = lista_nova();
            for (int hi = 0; hi < hv->h->n; hi++) lista_add(hl, &hv->h->it[hi]);
            return v_lista(hl);
        }
        long long hk = n == 2 ? arg_int(f, &a[1]) : 1;
        if (hk < 1) erro("anterior(): a posicao precisa ser 1 ou mais (1 = o valor logo antes do atual)");
        if (hk > hv->h->n) return v_nada();
        return val_leitura(&hv->h->it[hv->h->n - hk]);
    }
    if (!strcmp(f, "texto")) { nargs(f, n, 1, 1); return v_txt(fmt_val(&a[0])); }
    if (!strcmp(f, "numero")) {
        nargs(f, n, 1, 1);
        if (es_num(&a[0])) return a[0];
        if (a[0].t == T_BOOL) return v_int(a[0].i);
        return parse_numero(arg_txt(f, &a[0]), f);
    }
    if (!strcmp(f, "inteiro")) {
        nargs(f, n, 1, 1);
        Val v = a[0];
        if (v.t == T_TXT) v = parse_numero(v.s, f);
        if (v.t == T_BOOL) return v_int(v.i);
        if (v.t == T_INT) return v;
        double d = arg_num(f, &v);
        if (fabs(d) >= 9e18) erro("inteiro(): numero grande demais");
        return v_int((long long)d);
    }
    if (!strcmp(f, "decimal")) {
        nargs(f, n, 1, 1);
        Val v = a[0];
        if (v.t == T_TXT) v = parse_numero(v.s, f);
        return v_dec(arg_num(f, &v));
    }
    if (!strcmp(f, "booleano")) {
        nargs(f, n, 1, 1);
        if (a[0].t == T_TXT && (!strcmp(a[0].s, "falso") || !strcmp(a[0].s, "nao") || !strcmp(a[0].s, "0"))) return v_bool(0);
        return v_bool(truthy(&a[0]));
    }
    if (!strcmp(f, "hexadecimal")) {
        nargs(f, n, 1, 1);
        long long x = arg_int(f, &a[0]);
        unsigned long long u = x < 0 ? 0ULL - (unsigned long long)x : (unsigned long long)x;
        snprintf(tmp, sizeof tmp, "%s0x%llx", x < 0 ? "-" : "", u);
        return v_txt(tmp);
    }
    if (!strcmp(f, "binario")) {
        nargs(f, n, 1, 1);
        long long x = arg_int(f, &a[0]);
        if (x < 0) erro("binario() so aceita 0 ou mais");
        char b[80]; int k = 0;
        unsigned long long u = (unsigned long long)x;
        if (u == 0) b[k++] = '0';
        while (u) { b[k++] = (char)('0' + (u & 1)); u >>= 1; }
        char o[90] = "0b";
        for (int i = 0; i < k; i++) o[2 + i] = b[k - 1 - i];
        o[2 + k] = 0;
        return v_txt(o);
    }
    if (!strcmp(f, "de_hexadecimal")) {
        nargs(f, n, 1, 1);
        const char *s = arg_txt(f, &a[0]);
        while (*s == ' ') s++;
        int neg = 0;
        if (*s == '-') { neg = 1; s++; }
        if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
        char *e;
        errno = 0;
        unsigned long long u = strtoull(s, &e, 16);
        while (*e == ' ') e++;
        if (e == s || *e || errno || u > 9223372036854775807ULL) erro("de_hexadecimal: '%s' nao e um hexadecimal valido", a[0].s);
        return v_int(neg ? -(long long)u : (long long)u);
    }
    if (!strcmp(f, "bytes_de")) {
        nargs(f, n, 2, 2);
        int tp = mem_tipo(f, arg_txt(f, &a[1]));
        size_t tam = tp == M_TXT ? (a[0].t == T_TXT ? strlen(a[0].s) + 1 : 1) : mem_tam(tp);
        Val r = reg_criar((long long)tam);
        mem_escrever(f, reg_de(&r, f), 1, tp, &a[0]);
        return r;
    }
    if (!strcmp(f, "reinterpretar")) {
        nargs(f, n, 3, 3);
        int de = mem_tipo(f, arg_txt(f, &a[1])), para = mem_tipo(f, arg_txt(f, &a[2]));
        if (de == M_TXT || para == M_TXT) erro("reinterpretar() so serve para numeros");
        if (mem_tam(de) != mem_tam(para)) erro("reinterpretar(): %s tem %zu byte(s) e %s tem %zu; precisam ter o mesmo tamanho", a[1].s, mem_tam(de), a[2].s, mem_tam(para));
        unsigned char buf[8] = {0};
        Regiao t;
        memset(&t, 0, sizeof t);
        t.d = buf; t.cap = sizeof buf;
        mem_escrever(f, &t, 1, de, &a[0]);
        return mem_ler(f, &t, 1, para);
    }
    if (!strcmp(f, "campos")) {
        nargs(f, n, 1, 1);
        Regiao *r = reg_de(&a[0], f);
        if (!r->est) erro("campos(): essa regiao nao tem estrutura");
        int h = lista_nova();
        for (int i = 0; i < estruturas[r->est - 1].nc; i++) { Val v = v_txt(estruturas[r->est - 1].c[i].nome); lista_add(h, &v); }
        return v_lista(h);
    }
    if (!strcmp(f, "processo_info")) {
        nargs(f, n, 2, 2);
        long long pid = arg_int(f, &a[0]);
        const char *campo = arg_txt(f, &a[1]);
        const char *chave = !strcmp(campo, "nome") ? "Name:" : !strcmp(campo, "estado") ? "State:" :
                            !strcmp(campo, "memoria") ? "VmRSS:" : !strcmp(campo, "threads") ? "Threads:" : NULL;
        if (!chave) erro("processo_info: campo '%s' desconhecido (use: nome, estado, memoria, threads)", campo);
        if (pid < 1) erro("processo_info: pid invalido");
#ifdef _WIN32
        return win_processo_info(pid, campo);
#endif
        char cam[64], l[256];
        snprintf(cam, sizeof cam, "/proc/%lld/status", pid);
        FILE *fp = fopen(cam, "r");
        if (!fp) return v_nada();
        Val r = v_nada();
        size_t k = strlen(chave);
        while (fgets(l, sizeof l, fp)) {
            if (strncmp(l, chave, k) != 0) continue;
            char *p = l + k;
            while (*p == ' ' || *p == '\t') p++;
            p[strcspn(p, "\r\n")] = 0;
            if (!strcmp(campo, "memoria")) r = dec2(atof(p) / 1024.0);
            else if (!strcmp(campo, "threads")) r = v_int(atoi(p));
            else r = v_txt(p);
            break;
        }
        fclose(fp);
        return r;
    }
    if (!strcmp(f, "iniciar_processo")) {
if (g_permitir_nativo) {
        nargs(f, n, 1, 8);
        char *av[9];
        for (int i = 0; i < n; i++) av[i] = (char *)fmt_val(&a[i]);
        av[n] = NULL;
        Filho *slot = NULL;
        for (int i = 0; i < nfilhos; i++) if (!filhos[i].ativo) { slot = &filhos[i]; break; }
        if (!slot) { if (nfilhos >= MAXFILHOS) erro("processos demais iniciados (maximo %d ao mesmo tempo)", MAXFILHOS); slot = &filhos[nfilhos++]; }
        fflush(NULL);
#ifdef _WIN32
        long long pidw = 0;
        void *hw = NULL;
        if (!kai_spawn(av, &pidw, &hw)) erro("nao consegui iniciar o processo (erro %lu)", (unsigned long)GetLastError());
        pid_t p = (pid_t)pidw;
        slot->pid = p; slot->h = hw; slot->ativo = 1; slot->codigo = 0;
#else
        pid_t p = fork();
        if (p < 0) erro("nao consegui iniciar o processo (%s)", strerror(errno));
        if (p == 0) {
            int dn = open("/dev/null", O_RDWR);
            if (dn >= 0) { dup2(dn, 0); dup2(dn, 1); dup2(dn, 2); }
            execvp(av[0], av);
            _exit(127);
        }
        slot->pid = p; slot->ativo = 1; slot->codigo = 0;
#endif
        return v_int((long long)p);
} else {
        erro("iniciar_processo esta desativado nesta versao (por seguranca): rode com: ./kairos --nativo programa.kai");
}
    }
    if (!strcmp(f, "processo_vivo")) {
        nargs(f, n, 1, 1);
        long long pid = arg_int(f, &a[0]);
        Filho *fh = achar_filho(pid);
        if (fh) return v_bool(filho_atualizar(fh));
#ifdef _WIN32
        return v_bool(pid > 0 && kai_pid_vivo(pid));
#else
        return v_bool(pid > 0 && (kill((pid_t)pid, 0) == 0 || errno == EPERM));
#endif
    }
    if (!strcmp(f, "esperar_processo")) {
        nargs(f, n, 1, 2);
        Filho *fh = achar_filho(arg_int(f, &a[0]));
        if (!fh) erro("esperar_processo so funciona com processos iniciados por iniciar_processo");
        double lim = n == 2 ? arg_num(f, &a[1]) : -1, dec = 0;
        while (filho_atualizar(fh)) {
            if (lim >= 0 && dec >= lim) return v_nada();
            usleep(10000);
            dec += 0.01;
        }
        return v_int(fh->codigo);
    }
    if (!strcmp(f, "afinidade")) {
        nargs(f, n, 0, 0);
        cpu_set_t cs;
        CPU_ZERO(&cs);
        if (sched_getaffinity(0, sizeof cs, &cs) != 0) return v_nada();
        int h = lista_nova();
        for (int i = 0; i < CPU_SETSIZE; i++) if (CPU_ISSET(i, &cs)) { Val v = v_int(i); lista_add(h, &v); }
        return v_lista(h);
    }
    if (!strcmp(f, "acessivel")) {
        nargs(f, n, 2, 2);
        const char *m = arg_txt(f, &a[1]);
        int modo = !strcmp(m, "existe") ? F_OK : !strcmp(m, "leitura") ? R_OK : !strcmp(m, "escrita") ? W_OK : !strcmp(m, "execucao") ? X_OK : -1;
        if (modo < 0) erro("acessivel: modo '%s' desconhecido (use: existe, leitura, escrita, execucao)", m);
        return v_bool(access(arg_txt(f, &a[0]), modo) == 0);
    }
    if (!strcmp(f, "limite_sistema")) {
        nargs(f, n, 1, 1);
        const char *m = arg_txt(f, &a[0]);
        int rec = !strcmp(m, "memoria") ? RLIMIT_AS : !strcmp(m, "arquivos") ? RLIMIT_NOFILE : !strcmp(m, "processos") ? RLIMIT_NPROC : !strcmp(m, "pilha") ? RLIMIT_STACK : -1;
        if (rec < 0) erro("limite_sistema: '%s' desconhecido (use: memoria, arquivos, processos, pilha)", m);
        struct rlimit rl;
        if (getrlimit(rec, &rl) != 0) return v_nada();
        return rl.rlim_cur == RLIM_INFINITY ? v_txt("ilimitado") : v_int((long long)rl.rlim_cur);
    }
    if (!strcmp(f, "dispositivos")) {
        nargs(f, n, 1, 1);
        const char *dir = sis_dir_dispositivo(arg_txt(f, &a[0]));
        if (!dir) erro("dispositivos: tipo '%s' desconhecido (use: rede, energia, termica, armazenamento, tela)", a[0].s);
        int h = lista_nova();
        DIR *d = opendir(dir);
        if (d) {
            struct dirent *e;
            while ((e = readdir(d))) {
                if (e->d_name[0] == '.') continue;
                Val v = v_txt(e->d_name);
                lista_add(h, &v);
            }
            closedir(d);
            if (listas[h]->n > 1) qsort(listas[h]->it, (size_t)listas[h]->n, sizeof(Val), cmp_val);
        }
        return v_lista(h);
    }
    if (!strcmp(f, "info_dispositivo")) {
        nargs(f, n, 3, 3);
        const char *dir = sis_dir_dispositivo(arg_txt(f, &a[0]));
        if (!dir) erro("info_dispositivo: tipo '%s' desconhecido (use: rede, energia, termica, armazenamento, tela)", a[0].s);
        const char *nm = arg_txt(f, &a[1]), *cp = arg_txt(f, &a[2]);
        if (!sis_nome_seguro(nm) || !sis_nome_seguro(cp)) erro("info_dispositivo: nome ou campo invalido");
        char cam[256], b2[256];
        snprintf(cam, sizeof cam, "%s/%s/%s", dir, nm, cp);
        if (!sis_ler_arquivo_curto(cam, b2, sizeof b2)) return v_nada();
        Val v;
        return try_numero(b2, &v) ? v : v_txt(b2);
    }
    if (!strcmp(f, "existe_nativa")) {
        nargs(f, n, 2, 2);
        return v_bool(dlsym(bib_de(&a[0], f), arg_txt(f, &a[1])) != NULL);
    }
    if (!strcmp(f, "chamar_nativa")) {
if (g_permitir_nativo) {
        nargs(f, n, 3, 8);
        void *lib = bib_de(&a[0], f);
        const char *nome = arg_txt(f, &a[1]), *modo = arg_txt(f, &a[2]);
        void *fn = dlsym(lib, nome);
        if (!fn) erro("a biblioteca nao tem a funcao '%s'", nome);
        int na = n - 3;
        if (na > 5) erro("chamar_nativa aceita no maximo 5 argumentos para a funcao");
        if (!strcmp(modo, "decimal")) {
            double x[5], r = 0;
            for (int i = 0; i < na; i++) x[i] = arg_num(f, &a[3 + i]);
            switch (na) {
                case 0: r = ((double (*)(void))fn)(); break;
                case 1: r = ((double (*)(double))fn)(x[0]); break;
                case 2: r = ((double (*)(double, double))fn)(x[0], x[1]); break;
                case 3: r = ((double (*)(double, double, double))fn)(x[0], x[1], x[2]); break;
                case 4: r = ((double (*)(double, double, double, double))fn)(x[0], x[1], x[2], x[3]); break;
                default: r = ((double (*)(double, double, double, double, double))fn)(x[0], x[1], x[2], x[3], x[4]);
            }
            return v_dec(r);
        }
        if (!strcmp(modo, "inteiro") || !strcmp(modo, "inteiro32")) {
            long long x[5], r = 0;
            int c32 = modo[7] != 0;
            for (int i = 0; i < na; i++) {
                Val *p = &a[3 + i];
                if (p->t == T_INT || p->t == T_BOOL) x[i] = p->i;
                else if (p->t == T_MEM) x[i] = (long long)(intptr_t)reg_de(p, f)->d;
                else if (p->t == T_TXT) x[i] = (long long)(intptr_t)p->s;
                else erro("chamar_nativa: argumento %d precisa ser inteiro, texto ou regiao (e %s)", i + 1, nome_tipo(p->t));
            }
#define CHAMA_NAT(RT) switch (na) { \
                case 0: r = (long long)((RT (*)(void))fn)(); break; \
                case 1: r = (long long)((RT (*)(long long))fn)(x[0]); break; \
                case 2: r = (long long)((RT (*)(long long, long long))fn)(x[0], x[1]); break; \
                case 3: r = (long long)((RT (*)(long long, long long, long long))fn)(x[0], x[1], x[2]); break; \
                case 4: r = (long long)((RT (*)(long long, long long, long long, long long))fn)(x[0], x[1], x[2], x[3]); break; \
                default: r = (long long)((RT (*)(long long, long long, long long, long long, long long))fn)(x[0], x[1], x[2], x[3], x[4]); }
            if (c32) { CHAMA_NAT(int) } else { CHAMA_NAT(long long) }
            return v_int(r);
        }
        erro("chamar_nativa: modo '%s' desconhecido (use: decimal, inteiro, inteiro32)", modo);
} else {
        erro("chamar_nativa esta desativado nesta versao (por seguranca): rode com: ./kairos --nativo programa.kai");
}
    }
    if (!strcmp(f, "ler_memoria")) {
        nargs(f, n, 2, 3);
        Regiao *r = reg_de(&a[0], f);
        if (a[1].t == T_TXT) { nargs(f, 2, 2, 2); return campo_ler(f, r, a[1].s); }
        int tp = n == 3 ? mem_tipo(f, arg_txt(f, &a[2])) : M_BYTE;
        return mem_ler(f, r, arg_int(f, &a[1]), tp);
    }
    if (!strcmp(f, "bytes_usados")) { nargs(f, n, 1, 1); return v_int((long long)reg_de(&a[0], f)->usado); }
    if (!strcmp(f, "protecao")) { nargs(f, n, 1, 1); return v_txt(reg_de(&a[0], f)->so_leitura ? "somente_leitura" : "leitura_escrita"); }
    if (!strcmp(f, "endereco")) {
        nargs(f, n, 1, 2);
        Regiao *r = reg_de(&a[0], f);
        long long pos = n == 2 ? arg_int(f, &a[1]) : 1;
        mem_checar(f, r, pos, 1);
        snprintf(tmp, sizeof tmp, "%p", (void *)(r->d + (pos - 1)));
        return v_txt(tmp);
    }
    if (!strcmp(f, "json_ler")) {
        nargs(f, n, 1, 1);
        const char *t = arg_txt(f, &a[0]);
        JP j = {t, 0, strlen(t)};
        Val v = json_valor(&j, 0);
        json_ws(&j);
        if (j.p < j.n) json_erro(&j, "sobrou texto depois do valor");
        return v;
    }
    if (!strcmp(f, "json_texto")) {
        nargs(f, n, 1, 2);
        int indent = 0;
        if (n == 2) {
            if (a[1].t == T_BOOL) indent = a[1].i ? 2 : 0;
            else { long long k = arg_int(f, &a[1]); if (k < 0 || k > 16) erro("json_texto(): a identacao vai de 0 a 16 espacos"); indent = (int)k; }
        }
        size_t slot = tb_novo();
        json_escrever(slot, &a[0], indent, 0);
        Val r = v_nada();
        r.t = T_TXT; r.s = tmp_pilha[slot];
        return r;
    }
    if (!strcmp(f, "agora")) { nargs(f, n, 0, 0); return v_int((long long)time(NULL)); }
    if (!strcmp(f, "data_criar")) {
        nargs(f, n, 3, 6);
        long long x[6] = {0, 0, 0, 0, 0, 0};
        for (int i = 0; i < n; i++) x[i] = arg_int(f, &a[i]);
        return data_construir(f, x[0], x[1], x[2], x[3], x[4], x[5]);
    }
    if (!strcmp(f, "data_ler")) {
        nargs(f, n, 1, 1);
        const char *t = arg_txt(f, &a[0]);
        int A, M, D, h = 0, mi = 0, se = 0, k = 0;
        int c1 = sscanf(t, "%d-%d-%d%n", &A, &M, &D, &k);
        if (c1 != 3) { c1 = sscanf(t, "%d/%d/%d%n", &D, &M, &A, &k); if (c1 != 3) k = 0; }
        if (k == 0) erro("data_ler(): '%s' nao parece uma data (use 2026-12-20, 2026-12-20 10:30:00 ou 20/12/2026)", t);
        const char *r = t + k;
        while (*r == ' ' || *r == 'T') r++;
        if (*r) {
            int got = sscanf(r, "%d:%d:%d", &h, &mi, &se);
            if (got < 2) erro("data_ler(): a hora de '%s' esta errada (use HH:MM ou HH:MM:SS)", t);
        }
        return data_construir(f, A, M, D, h, mi, se);
    }
    if (!strcmp(f, "data_parte")) {
        nargs(f, n, 2, 2);
        struct tm *t = tm_de(f, arg_int(f, &a[0]));
        const char *c = arg_txt(f, &a[1]);
        if (!strcmp(c, "ano")) return v_int(t->tm_year + 1900);
        if (!strcmp(c, "mes")) return v_int(t->tm_mon + 1);
        if (!strcmp(c, "dia")) return v_int(t->tm_mday);
        if (!strcmp(c, "hora")) return v_int(t->tm_hour);
        if (!strcmp(c, "minuto")) return v_int(t->tm_min);
        if (!strcmp(c, "segundo")) return v_int(t->tm_sec);
        if (!strcmp(c, "dia_semana")) return v_int(t->tm_wday + 1);
        if (!strcmp(c, "dia_ano")) return v_int(t->tm_yday + 1);
        erro("data_parte(): '%s' desconhecido (use: ano, mes, dia, hora, minuto, segundo, dia_semana, dia_ano)", c);
    }
    if (!strcmp(f, "data_formatar")) {
        nargs(f, n, 2, 2);
        struct tm tt = *tm_de(f, arg_int(f, &a[0]));
        const char *fm = arg_txt(f, &a[1]);
        size_t slot = tb_novo();
        char b[40];
        for (const char *p = fm; *p; ) {
            if (*p == '\'') {                                  /* 'texto literal' */
                const char *q = strchr(p + 1, '\'');
                if (!q) erro("data_formatar(): faltou fechar a aspa simples no formato");
                tb_cat(slot, p + 1, (size_t)(q - p - 1));
                p = q + 1;
                continue;
            }
            if (!strncmp(p, "aaaa", 4)) { snprintf(b, sizeof b, "%04d", tt.tm_year + 1900); tb_cat(slot, b, strlen(b)); p += 4; }
            else if (!strncmp(p, "mes_nome", 8)) { tb_cat(slot, NOMES_MES[tt.tm_mon], strlen(NOMES_MES[tt.tm_mon])); p += 8; }
            else if (!strncmp(p, "semana", 6)) { tb_cat(slot, NOMES_SEMANA[tt.tm_wday], strlen(NOMES_SEMANA[tt.tm_wday])); p += 6; }
            else if (!strncmp(p, "aa", 2)) { snprintf(b, sizeof b, "%02d", (tt.tm_year + 1900) % 100); tb_cat(slot, b, 2); p += 2; }
            else if (!strncmp(p, "mm", 2)) { snprintf(b, sizeof b, "%02d", tt.tm_mon + 1); tb_cat(slot, b, 2); p += 2; }
            else if (!strncmp(p, "dd", 2)) { snprintf(b, sizeof b, "%02d", tt.tm_mday); tb_cat(slot, b, 2); p += 2; }
            else if (!strncmp(p, "hh", 2)) { snprintf(b, sizeof b, "%02d", tt.tm_hour); tb_cat(slot, b, 2); p += 2; }
            else if (!strncmp(p, "mi", 2)) { snprintf(b, sizeof b, "%02d", tt.tm_min); tb_cat(slot, b, 2); p += 2; }
            else if (!strncmp(p, "ss", 2)) { snprintf(b, sizeof b, "%02d", tt.tm_sec); tb_cat(slot, b, 2); p += 2; }
            else { tb_cat(slot, p, 1); p++; }
        }
        Val r = v_nada();
        r.t = T_TXT; r.s = tmp_pilha[slot];
        return r;
    }
    if (!strcmp(f, "dias_entre")) {
        nargs(f, n, 2, 2);
        struct tm x = *tm_de(f, arg_int(f, &a[0]));
        struct tm y = *tm_de(f, arg_int(f, &a[1]));
        return v_int(dias_civil(y.tm_year + 1900, y.tm_mon + 1, y.tm_mday) - dias_civil(x.tm_year + 1900, x.tm_mon + 1, x.tm_mday));
    }
    if (!strcmp(f, "somar_dias")) {
        nargs(f, n, 2, 2);
        struct tm t = *tm_de(f, arg_int(f, &a[0]));
        long long d = arg_int(f, &a[1]);
        if (d < -3650000 || d > 3650000) erro("somar_dias(): quantidade de dias grande demais");
        t.tm_mday += (int)d;
        t.tm_isdst = -1;
        time_t r = mktime(&t);
        if (r == (time_t)-1) erro("somar_dias(): o resultado fica fora do que o sistema representa");
        return v_int((long long)r);
    }
    if (!strcmp(f, "em_teste")) { nargs(f, n, 0, 0); return v_bool(g_modo_teste); }
    if (!strcmp(f, "mapa")) {
        if (n % 2) erro("mapa() espera pares chave, valor (recebeu %d argumentos)", n);
        int h = mapa_novo();
        for (int i = 0; i < n; i += 2) mapa_guardar(h, &a[i], &a[i + 1]);
        return v_mapa(h);
    }
    if (!strcmp(f, "chaves") || !strcmp(f, "valores")) {
        nargs(f, n, 1, 1);
        if (a[0].t != T_MAPA) erro("%s() precisa de um mapa, mas recebeu %s", f, nome_tipo(a[0].t));
        Mapa *m = mapas[a[0].lista];
        int h = lista_nova();
        for (int i = 0; i < m->n; i++) lista_add(h, f[0] == 'c' ? &m->k[i] : &m->v[i]);
        return v_lista(h);
    }
    if (!strcmp(f, "tem")) {
        nargs(f, n, 2, 2);
        if (a[0].t != T_MAPA) erro("tem() precisa de um mapa, mas recebeu %s", nome_tipo(a[0].t));
        mapa_checar_chave("tem", &a[1]);
        return v_bool(mapa_achar(mapas[a[0].lista], &a[1]) >= 0);
    }
    if (!strcmp(f, "pegar")) {
        nargs(f, n, 3, 3);
        if (a[0].t != T_MAPA) erro("pegar() precisa de um mapa, mas recebeu %s", nome_tipo(a[0].t));
        mapa_checar_chave("pegar", &a[1]);
        Mapa *m = mapas[a[0].lista];
        int i = mapa_achar(m, &a[1]);
        return i >= 0 ? m->v[i] : a[2];
    }
    if (!strcmp(f, "tamanho")) {
        nargs(f, n, 1, 1);
        if (a[0].t == T_MAPA) return v_int(mapas[a[0].lista]->n);
        if (a[0].t == T_TXT) return v_int(utf8_len(a[0].s));
        if (a[0].t == T_LISTA) return v_int(listas[a[0].lista]->n);
        if (a[0].t == T_MEM) return v_int((long long)reg_de(&a[0], "tamanho()")->cap);
        erro("tamanho() so serve para texto, lista ou regiao de memoria");
    }
    if (!strcmp(f, "lista")) {
        int h = lista_nova();
        for (int i = 0; i < n; i++) lista_add(h, &a[i]);
        return v_lista(h);
    }
    if (!strcmp(f, "abs") || !strcmp(f, "absoluto")) {
        nargs(f, n, 1, 1);
        if (a[0].t == T_INT) return v_int(a[0].i < 0 ? -a[0].i : a[0].i);
        return v_dec(fabs(arg_num(f, &a[0])));
    }
    if (!strcmp(f, "raiz")) {
        nargs(f, n, 1, 1);
        double x = arg_num(f, &a[0]);
        if (x < 0) erro("raiz() de numero negativo (%g) nao existe", x);
        double r = sqrt(x);
        return (a[0].t == T_INT && r == floor(r)) ? v_int((long long)r) : v_dec(r);
    }
    if (!strcmp(f, "pi")) { nargs(f, n, 0, 0); return v_dec(3.14159265358979323846); }
    if (!strcmp(f, "euler")) { nargs(f, n, 0, 0); return v_dec(2.71828182845904523536); }
    if (!strcmp(f, "seno") || !strcmp(f, "cosseno") || !strcmp(f, "arco_seno") || !strcmp(f, "arco_cosseno") ||
        !strcmp(f, "arco_tangente") || !strcmp(f, "exponencial")) {
        nargs(f, n, 1, 1);
        double x = arg_num(f, &a[0]);
        if (!strcmp(f, "seno")) return v_dec(sin(x));
        if (!strcmp(f, "cosseno")) return v_dec(cos(x));
        if (!strcmp(f, "arco_tangente")) return v_dec(atan(x));
        if (!strcmp(f, "exponencial")) return v_dec(exp(x));
        if (x < -1 || x > 1) erro("%s(): o numero precisa ficar entre -1 e 1", f);
        return v_dec(!strcmp(f, "arco_seno") ? asin(x) : acos(x));
    }
    if (!strcmp(f, "tangente")) {
        nargs(f, n, 1, 1);
        double x = arg_num(f, &a[0]);
        if (fabs(cos(x)) < 1e-12) erro("tangente: nao existe para este angulo");
        return v_dec(tan(x));
    }
    if (!strcmp(f, "logaritmo_natural") || !strcmp(f, "logaritmo_10")) {
        nargs(f, n, 1, 1);
        double x = arg_num(f, &a[0]);
        if (x <= 0) erro("logaritmo: o numero precisa ser maior que zero");
        return v_dec(f[10] == 'n' ? log(x) : log10(x));
    }
    if (!strcmp(f, "logaritmo")) {
        nargs(f, n, 2, 2);
        double b = arg_num(f, &a[0]), x = arg_num(f, &a[1]);
        if (x <= 0 || b <= 0 || b == 1) erro("logaritmo: a base e o numero precisam ser maiores que zero (e a base diferente de 1)");
        return v_dec(log(x) / log(b));
    }
    if (!strcmp(f, "raiz_n")) {
        nargs(f, n, 2, 2);
        double x = arg_num(f, &a[0]), k = arg_num(f, &a[1]);
        if (x < 0) erro("raiz_n: o numero nao pode ser negativo");
        if (k == 0) erro("raiz_n: o indice nao pode ser zero");
        return v_dec(pow(x, 1.0 / k));
    }
    if (!strcmp(f, "potencia")) { nargs(f, n, 2, 2); return aritmetica('^', &a[0], &a[1]); }
    if (!strcmp(f, "resto")) { nargs(f, n, 2, 2); return aritmetica('%', &a[0], &a[1]); }
    if (!strcmp(f, "arredondar")) {
        nargs(f, n, 1, 2);
        double x = arg_num(f, &a[0]);
        if (n == 1) return int_ou_dec(round(x));
        long long c = arg_int(f, &a[1]);
        if (c < 0 || c > 10) erro("arredondar(): casas decimais devem ficar entre 0 e 10");
        double m = pow(10, (double)c);
        return v_dec(round(x * m) / m);
    }
    if (!strcmp(f, "piso")) { nargs(f, n, 1, 1); return int_ou_dec(floor(arg_num(f, &a[0]))); }
    if (!strcmp(f, "teto")) { nargs(f, n, 1, 1); return int_ou_dec(ceil(arg_num(f, &a[0]))); }
    if (!strcmp(f, "minimo") || !strcmp(f, "maximo")) {
        nargs(f, n, 1, 64);
        int mx = !strcmp(f, "maximo"), melhor = 0;
        for (int i = 1; i < n; i++) {
            double x = arg_num(f, &a[i]), y = arg_num(f, &a[melhor]);
            if (mx ? x > y : x < y) melhor = i;
        }
        arg_num(f, &a[melhor]);
        return a[melhor];
    }
    if (!strcmp(f, "aleatorio")) {
        nargs(f, n, 0, 2);
        if (n == 0) return v_dec((double)random() / ((double)RAND_MAX + 1.0));
        if (n == 1) erro("aleatorio() usa 0 argumentos (decimal de 0 a 1) ou 2 (minimo e maximo)");
        long long lo = arg_int(f, &a[0]), hi = arg_int(f, &a[1]);
        if (hi < lo) erro("aleatorio(): o maximo (%lld) e menor que o minimo (%lld)", hi, lo);
        return v_int(lo + (long long)(random() % (hi - lo + 1)));
    }
    if (!strcmp(f, "formatar")) {
        nargs(f, n, 2, 2);
        double x = arg_num(f, &a[0]);
        long long c = arg_int(f, &a[1]);
        if (c < 0 || c > 10) erro("formatar(): casas decimais devem ficar entre 0 e 10");
        snprintf(tmp, sizeof tmp, "%.*f", (int)c, x);
        return v_txt(tmp);
    }
    if (!strcmp(f, "zeros")) {
        nargs(f, n, 2, 2);
        long long v = arg_int(f, &a[0]), w = arg_int(f, &a[1]);
        if (w < 1 || w > 30) erro("zeros(): a largura deve ficar entre 1 e 30");
        snprintf(tmp, sizeof tmp, "%0*lld", (int)w, v);
        return v_txt(tmp);
    }
    if (!strcmp(f, "maiusculas") || !strcmp(f, "minusculas")) {
        nargs(f, n, 1, 1);
        Val r = v_txt(arg_txt(f, &a[0]));
        for (char *p = r.s; *p; p++) *p = (char)(f[1] == 'a' ? toupper((unsigned char)*p) : tolower((unsigned char)*p));
        return r;
    }
    if (!strcmp(f, "contem")) {
        nargs(f, n, 2, 2);
        if (a[0].t == T_LISTA) {
            Lista *l = listas[a[0].lista];
            for (int i = 0; i < l->n; i++) if (val_igual(&l->it[i], &a[1])) return v_bool(1);
            return v_bool(0);
        }
        return v_bool(strstr(arg_txt(f, &a[0]), arg_txt(f, &a[1])) != NULL);
    }
    if (!strcmp(f, "pedaco")) {
        nargs(f, n, 3, 3);
        const char *s = arg_txt(f, &a[0]);
        long long ini = arg_int(f, &a[1]), q = arg_int(f, &a[2]);
        long long len = (long long)strlen(s);
        if (ini < 1) erro("pedaco(): a primeira posicao e 1");
        if (q < 0) erro("pedaco(): a quantidade nao pode ser negativa");
        if (ini > len) return v_txt("");
        if (q > len - ini + 1) q = len - ini + 1;
        return v_txt_n(s + ini - 1, (size_t)q);
    }
    if (!strcmp(f, "separar")) {
        nargs(f, n, 2, 2);
        const char *s = arg_txt(f, &a[0]), *sep = arg_txt(f, &a[1]);
        size_t ls = strlen(sep);
        int h = lista_nova();
        if (ls == 0) {
            for (const char *p = s; *p;) {
                size_t k = 1;
                if ((unsigned char)*p >= 0xC0) while ((((unsigned char)p[k]) & 0xC0) == 0x80) k++;
                Val v = v_txt_n(p, k);
                lista_add(h, &v);
                p += k;
            }
        } else {
            const char *p = s, *q;
            while ((q = strstr(p, sep)) != NULL) {
                size_t k = (size_t)(q - p);
                Val v = v_txt_n(p, k);
                lista_add(h, &v);
                p = q + ls;
            }
            Val v = v_txt(p);
            lista_add(h, &v);
        }
        return v_lista(h);
    }
    if (!strcmp(f, "substituir")) {
        nargs(f, n, 3, 3);
        const char *s = arg_txt(f, &a[0]), *de = arg_txt(f, &a[1]), *pa = arg_txt(f, &a[2]);
        size_t ld = strlen(de), lp2 = strlen(pa);
        if (ld == 0) return v_txt(s);
        SB sb;
        sb_init(&sb);
        const char *p = s, *q;
        while ((q = strstr(p, de)) != NULL) {
            sb_cat_n(&sb, p, (size_t)(q - p));
            sb_cat_n(&sb, pa, lp2);
            p = q + ld;
        }
        sb_cat(&sb, p);
        return sb_val(&sb);
    }
    if (!strcmp(f, "aparar")) {
        nargs(f, n, 1, 1);
        const char *s = arg_txt(f, &a[0]);
        while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
        size_t k = strlen(s);
        while (k > 0 && (s[k - 1] == ' ' || s[k - 1] == '\t' || s[k - 1] == '\r' || s[k - 1] == '\n')) k--;
        return v_txt_n(s, k);
    }
    if (!strcmp(f, "posicao_de")) {
        nargs(f, n, 2, 2);
        const char *s = arg_txt(f, &a[0]), *q = strstr(s, arg_txt(f, &a[1]));
        return v_int(q ? (long long)(q - s) + 1 : 0);
    }
    if (!strcmp(f, "comeca_com")) {
        nargs(f, n, 2, 2);
        const char *s = arg_txt(f, &a[0]), *p = arg_txt(f, &a[1]);
        return v_bool(strncmp(s, p, strlen(p)) == 0);
    }
    if (!strcmp(f, "termina_com")) {
        nargs(f, n, 2, 2);
        const char *s = arg_txt(f, &a[0]), *p = arg_txt(f, &a[1]);
        size_t ls = strlen(s), lp2 = strlen(p);
        return v_bool(lp2 <= ls && strcmp(s + ls - lp2, p) == 0);
    }
    if (!strcmp(f, "argumento")) {
        nargs(f, n, 1, 1);
        long long k = arg_int(f, &a[0]);
        if (k < 1 || g_prog_i + k >= g_argc) return v_nada();
        return v_txt(g_argv[g_prog_i + k]);
    }
    if (!strcmp(f, "total_argumentos")) {
        nargs(f, n, 0, 0);
        return v_int(g_argc - g_prog_i - 1 > 0 ? g_argc - g_prog_i - 1 : 0);
    }
    if (!strcmp(f, "juntar")) {
        nargs(f, n, 2, 2);
        if (a[0].t != T_LISTA) erro("juntar() precisa de uma lista");
        const char *sep = arg_txt(f, &a[1]);
        Lista *l = listas[a[0].lista];
        SB sb;
        sb_init(&sb);
        for (int i = 0; i < l->n; i++) {
            if (i) sb_cat(&sb, sep);
            sb_cat(&sb, fmt_val(&l->it[i]));
        }
        return sb_val(&sb);
    }
    if (!strcmp(f, "existe")) { nargs(f, n, 1, 1); return v_bool(fs_existe(arg_txt(f, &a[0]))); }
    if (!strcmp(f, "e_pasta")) { nargs(f, n, 1, 1); return v_bool(fs_eh_pasta(arg_txt(f, &a[0]))); }
    if (!strcmp(f, "tamanho_arquivo") || !strcmp(f, "data_arquivo")) {
        nargs(f, n, 1, 1);
        struct stat st;
        const char *c = arg_txt(f, &a[0]);
        if (stat(c, &st) != 0) erro("%s(): nao encontrei '%s'", f, c);
        if (f[0] == 't') return dec2((double)st.st_size / 1048576.0);
        strftime(tmp, sizeof tmp, "%d/%m/%Y %H:%M", localtime(&st.st_mtime));
        return v_txt(tmp);
    }
    if (!strcmp(f, "ler_arquivo")) {
        nargs(f, n, 1, 1);
        const char *c = arg_txt(f, &a[0]);
        FILE *fp = fopen(c, "rb");
        if (!fp) erro("ler_arquivo(): nao consegui abrir '%s'", c);
        SB sb;
        sb_init(&sb);
        char chunk[65536];
        size_t k;
        while ((k = fread(chunk, 1, sizeof chunk, fp)) > 0) {
            sb_cat_n(&sb, chunk, k);
            if (sb.n > (256UL << 20)) { fclose(fp); sb_liberar(&sb); erro("ler_arquivo(): '%s' e grande demais (maximo 256 MB); use linhas_de()", c); }
        }
        fclose(fp);
        while (sb.n > 0 && (sb.p[sb.n - 1] == '\n' || sb.p[sb.n - 1] == '\r')) sb.p[--sb.n] = 0;
        return sb_val(&sb);
    }
    if (!strcmp(f, "linhas_de")) {
        nargs(f, n, 1, 1);
        const char *c = arg_txt(f, &a[0]);
        FILE *fp = fopen(c, "r");
        if (!fp) erro("linhas_de(): nao consegui abrir '%s'", c);
        int h = lista_nova();
        SB sb;
        sb_init(&sb);
        char chunk[4096];
        while (fgets(chunk, sizeof chunk, fp)) {
            size_t cl = strlen(chunk);
            int fim_ln = cl > 0 && chunk[cl - 1] == '\n';
            sb_cat_n(&sb, chunk, cl);
            if (fim_ln) {
                while (sb.n > 0 && (sb.p[sb.n - 1] == '\n' || sb.p[sb.n - 1] == '\r')) sb.n--;
                Val v = v_txt_n(sb.p, sb.n);
                lista_add(h, &v);
                sb.n = 0;
            }
        }
        if (sb.n > 0) {
            while (sb.n > 0 && (sb.p[sb.n - 1] == '\n' || sb.p[sb.n - 1] == '\r')) sb.n--;
            Val v = v_txt_n(sb.p, sb.n);
            lista_add(h, &v);
        }
        sb_liberar(&sb);
        fclose(fp);
        return v_lista(h);
    }
    if (!strcmp(f, "listar_pasta")) {
        nargs(f, n, 1, 1);
        const char *c = arg_txt(f, &a[0]);
        DIR *d = opendir(c);
        if (!d) erro("listar_pasta(): nao consegui abrir a pasta '%s'", c);
        int h = lista_nova();
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            Val v = v_txt(e->d_name);
            lista_add(h, &v);
        }
        closedir(d);
        if (listas[h]->n > 1) qsort(listas[h]->it, (size_t)listas[h]->n, sizeof(Val), cmp_val);
        return v_lista(h);
    }
    erro("nao conheco a funcao ou tarefa '%s'%s", f, sugerir_funcao(f));
}

/* ================= analisador de expressoes ================= */
static const char *sugerir_var(const char *nome);
static const char *sugerir_funcao(const char *nome);
static int dist(const char *a, const char *b);
typedef struct { Tok *t; int p; } Pz;

static int eh_op(Pz *z, const char *op) { Tok *k = &z->t[z->p]; return k->k == K_OP && !strcmp(k->s, op); }
static int eh_id(Pz *z, const char *id) { Tok *k = &z->t[z->p]; return k->k == K_ID && !strcmp(k->s, id); }
static int eh_nao(Pz *z) { return eh_id(z, "nao") || eh_id(z, "n\xc3\xa3o"); }

static Val ev_ou(Pz *z);
static void fim_linha(Pz *z);

/* $"texto {expressao} texto"   ({{ e }} escrevem chaves) */
static Val interpolar(const char *src) {
    size_t slot = tb_novo();
    for (const char *p = src; *p; ) {
        if (p[0] == '{' && p[1] == '{') { tb_cat(slot, "{", 1); p += 2; continue; }
        if (p[0] == '}' && p[1] == '}') { tb_cat(slot, "}", 1); p += 2; continue; }
        if (*p != '{') {
            const char *q = p;
            while (*q && *q != '{' && !(q[0] == '}' && q[1] == '}')) q++;
            if (q == p) q++;
            tb_cat(slot, p, (size_t)(q - p));
            p = q;
            continue;
        }
        const char *q = p + 1;
        int d = 1;
        while (*q) {
            if (*q == '"') { q++; while (*q && *q != '"') q++; if (*q) q++; continue; }
            if (*q == '{') d++;
            else if (*q == '}' && --d == 0) break;
            q++;
        }
        if (d) erro("faltou fechar a chave '}' dentro do texto");
        Val ex = v_txt_n(p + 1, (size_t)(q - p - 1));
        Tok tk[MAXTOK];
        char ar[ARENA];
        lex(ex.s, tk, ar);
        if (tk[0].k == K_END) erro("tem um { } vazio dentro do texto (escreva uma conta ou variavel, ou use {{ }} para chaves de verdade)");
        Pz z2 = {tk, 0};
        Val v = ev_ou(&z2);
        fim_linha(&z2);
        const char *ft = fmt_val(&v);
        tb_cat(slot, ft, strlen(ft));
        p = q + 1;
    }
    char *res = tmp_pilha[slot];
    Val v = v_nada();
    v.t = T_TXT; v.s = res;      /* o slot da pilha continua dono do texto */
    return v;
}

/* as consultas de memoria, disco e porcentagens voltam como medidas (MB, GB, %) */
static Val consulta_un(int q) {
    Val v = consulta(q);
    if (!es_num(&v)) return v;
    switch (q) {
        case Q_RAMT: case Q_RAML: case Q_RAMU: case Q_PMEM: v.un = UN_MB; break;
        case Q_DT: case Q_DL: case Q_DU: v.un = UN_GB; break;
        case Q_RAMP: case Q_DP: case Q_BN: case Q_CU: v.un = UN_PCT; break;
        default: break;
    }
    return v;
}

static Val ev_prim(Pz *z) {
    Tok *k = &z->t[z->p];
    switch (k->k) {
        case K_NUM: {
            z->p++;
            Val nv = k->ehint ? v_int(k->i) : v_dec(k->d);
            Tok *nx = &z->t[z->p];
            if (nx->k == K_ID) {
                int u = un_achar(nx->s);
                int chama = z->t[z->p + 1].k == K_OP && z->t[z->p + 1].colado && !strcmp(z->t[z->p + 1].s, "(");
                if (u > 0 && u != UN_PCT && u != UN_B && !chama) { nv.un = u; z->p++; }   /* 'bytes' fica de fora: 'reservar 16 bytes' */
            } else if (nx->k == K_OP && !strcmp(nx->s, "%")) {
                Tok *n2 = &z->t[z->p + 1];       /* 20% (fim, operador, ')'...) e porcentagem; 10 % 3 continua sendo resto */
                if (n2->k == K_END || (n2->k == K_OP && strcmp(n2->s, "("))) { nv.un = UN_PCT; z->p++; }
            }
            return nv;
        }
        case K_STR: z->p++; return k->interp ? interpolar(k->s) : v_txt(k->s);
        case K_OP:
            if (!strcmp(k->s, "(")) {
                z->p++;
                Val v = ev_ou(z);
                if (!eh_op(z, ")")) erro("faltou fechar o parentese ')'");
                z->p++;
                return v;
            }
            erro("nao entendi '%s' aqui (esperava um valor)", k->s);
        case K_ID: {
            if (!strcmp(k->s, "verdadeiro")) { z->p++; return v_bool(1); }
            if (!strcmp(k->s, "falso")) { z->p++; return v_bool(0); }
            if (z->t[z->p + 1].k == K_OP && !strcmp(z->t[z->p + 1].s, "(") && z->t[z->p + 1].colado) {
                char nome[NOMEMAX];
                copiar(nome, k->s, sizeof nome);
                z->p += 2;
                Val args[64];
                int n = 0;
                if (!eh_op(z, ")")) {
                    for (;;) {
                        if (n >= 64) erro("funcao '%s' com argumentos demais (maximo 64)", nome);
                        if (n == 0 && (!strcmp(nome, "anterior") || !strcmp(nome, "historico_de") || !strcmp(nome, "mudancas")) &&
                            z->t[z->p].k == K_ID && z->t[z->p + 1].k == K_OP &&
                            (!strcmp(z->t[z->p + 1].s, ",") || !strcmp(z->t[z->p + 1].s, ")"))) {
                            args[n++] = v_txt(z->t[z->p].s);     /* o nome da variavel, nao o valor dela */
                            z->p++;
                        } else args[n++] = ev_ou(z);
                        if (eh_op(z, ",")) { z->p++; continue; }
                        break;
                    }
                }
                if (!eh_op(z, ")")) erro("faltou fechar o parentese ')' na chamada de '%s'", nome);
                z->p++;
                if (g_seco) return v_nada();
                int ag = g_arq, nm = g_num;
                Val r = chamar(nome, args, n);
                g_arq = ag; g_num = nm;
                return r;
            }
            int q = achar_consulta(k->s);
            z->p++;
            if (q >= 0) return g_seco ? v_nada() : consulta_un(q);
            Var *v = achar_var(k->s);
            if (v) return val_leitura(&v->v);
            if (g_seco) return v_nada();
            erro("a variavel '%s' ainda nao existe (crie com: guardar valor em %s)%s", k->s, k->s, sugerir_var(k->s));
        }
        default:
            erro("faltou um valor no fim da linha");
    }
}

static Val ev_pos(Pz *z) {
    Val v = ev_prim(z);
    while (eh_op(z, "[") && z->t[z->p].colado) {
        z->p++;
        Val idx = ev_ou(z);
        if (!eh_op(z, "]")) erro("faltou fechar o colchete ']'");
        z->p++;
        if (g_seco) { v = v_nada(); continue; }
        if (v.t == T_NADA) continue;
        if (v.t == T_MEM && idx.t == T_TXT) { v = campo_ler("regiao[ ]", reg_de(&v, "regiao[ ]"), idx.s); continue; }
        if (v.t == T_MAPA) {
            mapa_checar_chave("mapa[ ]", &idx);
            Mapa *m = mapas[v.lista];
            int i = mapa_achar(m, &idx);
            if (i < 0) {
                if (idx.t == T_TXT) erro("o mapa nao tem a chave \"%s\" (veja com tem(mapa, chave) ou use pegar(mapa, chave, padrao))", idx.s);
                erro("o mapa nao tem a chave %lld (veja com tem(mapa, chave) ou use pegar(mapa, chave, padrao))", idx.i);
            }
            v = val_leitura(&m->v[i]);
            continue;
        }
        if (idx.t != T_INT) erro("o indice precisa ser um numero inteiro");
        if (v.t == T_LISTA) {
            Lista *l = listas[v.lista];
            if (idx.i < 1 || idx.i > l->n)
                erro("indice %lld fora da lista (ela tem %d itens; a primeira posicao e 1)", idx.i, l->n);
            v = val_leitura(&l->it[idx.i - 1]);
        } else if (v.t == T_TXT) {
            long long len = (long long)strlen(v.s);
            if (idx.i < 1 || idx.i > len) erro("posicao %lld fora do texto (ele tem %lld letras)", idx.i, len);
            char c[2] = {v.s[idx.i - 1], 0};
            v = v_txt(c);
        } else if (v.t == T_MEM) {
            v = mem_ler("regiao[ ]", reg_de(&v, "regiao[ ]"), idx.i, M_BYTE);
        } else erro("[ ] so funciona com listas, textos e regioes de memoria, mas isto e %s", nome_tipo(v.t));
    }
    return v;
}

static Val ev_unario(Pz *z);
static Val ev_pot(Pz *z) {
    Val b = ev_pos(z);
    if (eh_op(z, "^")) {
        z->p++;
        Val e = ev_unario(z);
        return aritmetica('^', &b, &e);
    }
    return b;
}
static Val ev_unario(Pz *z) {
    if (eh_op(z, "-") || eh_op(z, "+")) {
        int neg = eh_op(z, "-");
        z->p++;
        Val v = ev_unario(z);
        if (v.t == T_NADA) return v;
        if (!es_num(&v)) erro("nao da para usar sinal antes de %s", nome_tipo(v.t));
        if (neg) { if (v.t == T_INT) v.i = -v.i; else v.d = -v.d; }
        return v;
    }
    return ev_pot(z);
}
static Val ev_termo(Pz *z) {
    Val l = ev_unario(z);
    while (eh_op(z, "*") || eh_op(z, "/") || eh_op(z, "%")) {
        char op = z->t[z->p].s[0];
        z->p++;
        Val r = ev_unario(z);
        l = aritmetica(op, &l, &r);
    }
    return l;
}
static Val ev_soma(Pz *z) {
    Val l = ev_termo(z);
    while (eh_op(z, "+") || eh_op(z, "-")) {
        char op = z->t[z->p].s[0];
        z->p++;
        Val r = ev_termo(z);
        l = aritmetica(op, &l, &r);
    }
    return l;
}
static int eh_cmp(Pz *z) {
    Tok *k = &z->t[z->p];
    if (k->k != K_OP) return 0;
    return !strcmp(k->s, "<") || !strcmp(k->s, ">") || !strcmp(k->s, "<=") || !strcmp(k->s, ">=") ||
           !strcmp(k->s, "==") || !strcmp(k->s, "!=") || !strcmp(k->s, "=");
}
static Val ev_cmp(Pz *z) {
    Val l = ev_soma(z);
    if (eh_cmp(z)) {
        char op[4];
        copiar(op, z->t[z->p].s, sizeof op);
        z->p++;
        Val r = ev_soma(z);
        l = comparar(op, &l, &r);
        if (eh_cmp(z)) erro("nao da para encadear comparacoes; use 'e' (ex.: x > 1 e x < 10)");
    }
    return l;
}
static Val ev_nao(Pz *z) {
    if (eh_nao(z)) {
        z->p++;
        Val v = ev_nao(z);
        return v_bool(!truthy(&v));
    }
    return ev_cmp(z);
}
static Val ev_e(Pz *z) {
    Val l = ev_nao(z);
    while (eh_id(z, "e")) {
        z->p++;
        int ok = truthy(&l);
        if (!ok) g_seco++;
        Val r = ev_nao(z);
        if (!ok) g_seco--;
        l = v_bool(ok && truthy(&r));
    }
    return l;
}
static Val ev_ou(Pz *z) {
    Val l = ev_e(z);
    while (eh_id(z, "ou")) {
        z->p++;
        int ok = truthy(&l);
        if (ok) g_seco++;
        Val r = ev_e(z);
        if (ok) g_seco--;
        l = v_bool(ok || truthy(&r));
    }
    return l;
}
static void fim_linha(Pz *z) {
    Tok *k = &z->t[z->p];
    if (k->k != K_END) erro("sobrou '%s' no fim da linha; nao entendi essa parte", k->k == K_NUM ? "um numero" : k->s);
}

/* ================= busca de arquivos (listar) ================= */
static const char *EXT_VIDEO[] = {"mp4", "mkv", "avi", "mov", "3gp", "webm", "flv", "wmv", "m4v", NULL};
static const char *EXT_IMAGEM[] = {"jpg", "jpeg", "png", "gif", "webp", "heic", "bmp", NULL};
static const char *EXT_AUDIO[] = {"mp3", "wav", "ogg", "m4a", "flac", "aac", "opus", NULL};
static const char *EXT_DOC[] = {"pdf", "doc", "docx", "txt", "xls", "xlsx", "ppt", "pptx", "odt", NULL};
static const char *EXT_WORD[] = {"doc", "docx", NULL};

static int ext_em(const char *ext, const char **lista) {
    for (int i = 0; lista[i]; i++) if (strcasecmp(ext, lista[i]) == 0) return 1;
    return 0;
}

static int tipo_confere(const char *tipo, const char *nome) {
    if (!strcmp(tipo, "todos") || !strcmp(tipo, "arquivos") || !strcmp(tipo, "arquivo")) return 1;
    const char *ponto = strrchr(nome, '.');
    if (!ponto) return 0;
    const char *ext = ponto + 1;
    if (!strcmp(tipo, "video") || !strcmp(tipo, "videos") || !strcmp(tipo, "v\xc3\xad" "deo")) return ext_em(ext, EXT_VIDEO);
    if (!strcmp(tipo, "imagem") || !strcmp(tipo, "imagens")) return ext_em(ext, EXT_IMAGEM);
    if (!strcmp(tipo, "audio") || !strcmp(tipo, "audios") || !strcmp(tipo, "\xc3\xa1" "udio")) return ext_em(ext, EXT_AUDIO);
    if (!strcmp(tipo, "documento") || !strcmp(tipo, "documentos")) return ext_em(ext, EXT_DOC);
    if (!strcmp(tipo, "word")) return ext_em(ext, EXT_WORD);
    if (*tipo == '.') tipo++;
    return strcasecmp(ext, tipo) == 0;
}

typedef struct { char *p; double tam; time_t t; } Ach;
static Ach *res = NULL;
static int nres = 0, capres = 0;
static const char *busca_tipo;
static double busca_min, busca_max, busca_bytes;
static int busca_total, busca_trunc, busca_tem_ini, busca_tem_fim;
static time_t busca_ini, busca_fim;

static void res_limpar(void) {
    for (int i = 0; i < nres; i++) free(res[i].p);
    free(res);
    res = NULL; nres = capres = 0;
}

static void varrer(const char *dir, int prof) {
    if (prof > 12) return;
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char caminho[1024];
        int w = snprintf(caminho, sizeof caminho, "%s/%s", dir, e->d_name);
        if (w < 0 || w >= (int)sizeof caminho) continue;
        struct stat st;
        if (lstat(caminho, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) { varrer(caminho, prof + 1); continue; }
        if (!S_ISREG(st.st_mode)) continue;
        double tam = (double)st.st_size;
        if (tam <= busca_min) continue;
        if (busca_max >= 0 && tam >= busca_max) continue;
        if (busca_tem_ini && st.st_mtime < busca_ini) continue;
        if (busca_tem_fim && st.st_mtime > busca_fim) continue;
        if (!tipo_confere(busca_tipo, e->d_name)) continue;
        busca_total++;
        busca_bytes += tam;
        if (nres >= MAXBUSCA) { busca_trunc = 1; continue; }
        if (nres == capres) {
            int nc = capres ? capres * 2 : 64;
            Ach *p = realloc(res, (size_t)nc * sizeof(Ach));
            if (!p) { busca_trunc = 1; continue; }
            res = p; capres = nc;
        }
        res[nres].p = strdup(caminho);
        res[nres].tam = tam;
        res[nres].t = st.st_mtime;
        nres++;
    }
    closedir(d);
}

static int cmp_tam(const void *a, const void *b) { double x = ((const Ach *)a)->tam, y = ((const Ach *)b)->tam; return (x < y) - (x > y); }
static int cmp_nome(const void *a, const void *b) { return strcmp(((const Ach *)a)->p, ((const Ach *)b)->p); }
static int cmp_data(const void *a, const void *b) { time_t x = ((const Ach *)a)->t, y = ((const Ach *)b)->t; return (x > y) - (x < y); }

static int parse_data(const char *s, int fim_do_dia, time_t *out) {
    int d, m, a;
    char resto;
    if (sscanf(s, "%d/%d/%d%c", &d, &m, &a, &resto) != 3) return 0;
    if (d < 1 || d > 31 || m < 1 || m > 12 || a < 1970 || a > 2200) return 0;
    struct tm tm;
    memset(&tm, 0, sizeof tm);
    tm.tm_mday = d; tm.tm_mon = m - 1; tm.tm_year = a - 1900; tm.tm_isdst = -1;
    if (fim_do_dia) { tm.tm_hour = 23; tm.tm_min = 59; tm.tm_sec = 59; }
    time_t r = mktime(&tm);
    if (r == (time_t)-1 || tm.tm_mday != d) return 0;
    *out = r;
    return 1;
}

static int tokenizar_raw(char *s, char **t, int *q) {
    int n = 0;
    while (*s && n < 32) {
        while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
        if (!*s || *s == '#') break;
        if (*s == '"') {
            s++; t[n] = s; q[n] = 1;
            while (*s && *s != '"') s++;
            if (!*s) erro("aspas abertas no comando listar");
        } else {
            t[n] = s; q[n] = 0;
            while (*s && *s != ' ' && *s != '\t' && *s != '\r' && *s != '\n') s++;
        }
        n++;
        if (*s) *s++ = 0;
    }
    return n;
}

static double tok_num(const char *s) {
    Var *v = achar_var(s);
    if (v) {
        if (!es_num(&v->v)) erro("'%s' precisa ser um numero", s);
        return como_dec(&v->v);
    }
    char *e;
    double d = strtod(s, &e);
    if (e == s || *e) erro("esperava um numero, mas encontrei '%s'", s);
    return d;
}

static void comando_listar(const char *txt) {
    char copia[LINHAMAX + 8];
    char *t[34];
    int q[34];
    copiar(copia, txt, sizeof copia);
    int n = tokenizar_raw(copia, t, q);
    if (n < 2) erro("use: listar TIPO [maior N MB] [menor N MB] [em \"pasta\"] [limite N] [antes/depois/entre datas] [antigos N anos] [ordem tamanho|nome|data] [como lista]");
    double min_bytes = 0, max_bytes = -1;
    int lim = 10, ordem = 0;
    char pasta_buf[TXT], dest[NOMEMAX] = "";
    const char *pasta = NULL;
    busca_tem_ini = busca_tem_fim = 0;
    for (int i = 2; i < n; i++) {
        const char *w = t[i];
        if ((!strcmp(w, "maior") || !strcmp(w, "menor")) && i + 1 < n) {
            int maior = !strcmp(w, "maior");
            double bytes = tok_num(t[++i]) * 1048576.0;
            if (i + 1 < n && !strcasecmp(t[i + 1], "GB")) { bytes *= 1024; i++; }
            else if (i + 1 < n && !strcasecmp(t[i + 1], "MB")) i++;
            if (maior) min_bytes = bytes; else max_bytes = bytes;
        } else if (!strcmp(w, "em") && i + 1 < n) {
            i++;
            pasta = t[i];
            if (!q[i]) { Var *v = achar_var(t[i]); if (v && v->v.t == T_TXT) { copiar(pasta_buf, v->v.s, sizeof pasta_buf); pasta = pasta_buf; } }
        } else if (!strcmp(w, "limite") && i + 1 < n) {
            lim = (int)tok_num(t[++i]);
        } else if (!strcmp(w, "como") && i + 1 < n) {
            copiar(dest, t[++i], sizeof dest);
        } else if (!strcmp(w, "ordem") && i + 1 < n) {
            i++;
            if (!strcmp(t[i], "tamanho")) ordem = 1;
            else if (!strcmp(t[i], "nome")) ordem = 2;
            else if (!strcmp(t[i], "data")) ordem = 3;
            else erro("ordem deve ser: tamanho, nome ou data");
        } else if (!strcmp(w, "antes") && i + 1 < n) {
            time_t x;
            if (!parse_data(t[i + 1], 0, &x)) erro("data invalida '%s' (use DD/MM/AAAA)", t[i + 1]);
            busca_tem_fim = 1; busca_fim = x - 1; i++;
        } else if (!strcmp(w, "depois") && i + 1 < n) {
            time_t x;
            if (!parse_data(t[i + 1], 1, &x)) erro("data invalida '%s' (use DD/MM/AAAA)", t[i + 1]);
            busca_tem_ini = 1; busca_ini = x + 1; i++;
        } else if (!strcmp(w, "entre") && i + 3 < n && !strcmp(t[i + 2], "e")) {
            time_t x, y;
            if (!parse_data(t[i + 1], 0, &x) || !parse_data(t[i + 3], 1, &y)) erro("data invalida em 'entre' (use DD/MM/AAAA)");
            busca_tem_ini = 1; busca_ini = x; busca_tem_fim = 1; busca_fim = y; i += 3;
        } else if (!strcmp(w, "antigos") && i + 2 < n) {
            int qtd = (int)tok_num(t[i + 1]);
            const char *u = t[i + 2];
            time_t ag = time(NULL);
            struct tm tm = *localtime(&ag);
            if (!strcasecmp(u, "anos") || !strcasecmp(u, "ano")) tm.tm_year -= qtd;
            else if (!strcasecmp(u, "meses") || !strcasecmp(u, "mes") || !strcasecmp(u, "m\xc3\xaa" "s")) tm.tm_mon -= qtd;
            else if (!strcasecmp(u, "dias") || !strcasecmp(u, "dia")) tm.tm_mday -= qtd;
            else erro("use anos, meses ou dias (nao entendi '%s')", u);
            tm.tm_isdst = -1;
            busca_tem_fim = 1; busca_fim = mktime(&tm) - 1; i += 2;
        } else erro("nao entendi '%s' no comando listar", w);
    }
    if (!pasta) {
        if (access("/sdcard", R_OK) == 0) pasta = "/sdcard";
        else if (KAI_HOME()) pasta = KAI_HOME();
        else pasta = ".";
    }
    busca_tipo = t[1]; busca_min = min_bytes; busca_max = max_bytes;
    busca_total = 0; busca_trunc = 0; busca_bytes = 0;
    res_limpar();
    varrer(pasta, 0);
    g_achados = busca_total;
    g_tamanho_total = busca_bytes / 1048576.0;
    if (ordem == 1) qsort(res, (size_t)nres, sizeof(Ach), cmp_tam);
    else if (ordem == 2) qsort(res, (size_t)nres, sizeof(Ach), cmp_nome);
    else if (ordem == 3) qsort(res, (size_t)nres, sizeof(Ach), cmp_data);
    if (dest[0]) {
        Var *v = achar_var(dest);
        int h;
        if (v && v->v.t == T_LISTA) { h = v->v.lista; listas[h]->n = 0; }
        else { h = lista_nova(); Val lv = v_lista(h); definir(dest, &lv); }
        for (int i = 0; i < nres && i < MAXITENS; i++) { Val s = v_txt(res[i].p); lista_add(h, &s); }
        if (nres > MAXITENS) printf("(aviso: a lista guardou so os primeiros %d de %d arquivos)\n", MAXITENS, busca_total);
        else if (busca_trunc) printf("(aviso: busca limitada aos primeiros %d arquivos)\n", MAXBUSCA);
    } else if (lim > 0) {
        int mostrados = 0;
        for (int i = 0; i < nres && mostrados < lim; i++, mostrados++) {
            char data[16];
            strftime(data, sizeof data, "%d/%m/%Y", localtime(&res[i].t));
            printf("%s (%.1f MB, %s)\n", res[i].p, res[i].tam / 1048576.0, data);
        }
        if (busca_total == 0) printf("Nenhum arquivo encontrado.\n");
        else if (busca_total > mostrados) {
            int resto = busca_total - mostrados;
            printf("e mais %d arquivo%s\n", resto, resto == 1 ? "" : "s");
        }
    }
    res_limpar();
}

/* ================= carregar programa e modulos ================= */
static int caplin = 0;
static char *g_reais[128];
static int g_nreais = 0;

static void add_linha(const char *txt, int arq, int num) {
    if (nlin >= MAXLIN) erro("programa grande demais (mais de %d linhas)", MAXLIN);
    if (nlin == caplin) {
        int nc = caplin ? caplin * 2 : 256;
        Linha *p = realloc(lin, (size_t)nc * sizeof(Linha));
        if (!p) erro("sem memoria");
        lin = p; caplin = nc;
    }
    lin[nlin].txt = strdup(txt);
    if (!lin[nlin].txt) erro("sem memoria");
    lin[nlin].arq = arq; lin[nlin].num = num; lin[nlin].tipo = L_VAZIO;
    lin[nlin].alvo = lin[nlin].fim = lin[nlin].abre = -1;
    nlin++;
}

static const char *palavra(const char *s, char *w) {
    while (*s == ' ' || *s == '\t') s++;
    w[0] = 0;
    if (*s == '#') return s + strlen(s);
    size_t n = 0;
    while (isalnum((unsigned char)*s) || *s == '_' || (unsigned char)*s >= 128) {
        if (n + 1 < NOMEMAX) w[n++] = *s;
        s++;
    }
    w[n] = 0;
    return s;
}

/* ================= bibliotecas, internet e permissoes (0.6) ================= */
#define BIB_BASE "https://raw.githubusercontent.com/ez-kn/kairos/main/bibliotecas"

static void exe_dir(char *out, size_t n) {
    out[0] = 0;
#ifdef _WIN32
    char b[MAX_PATH];
    DWORD k = GetModuleFileNameA(NULL, b, sizeof b);
    if (k == 0 || k >= sizeof b) return;
    for (char *p = b; *p; p++) if (*p == '\\') *p = '/';
    char *s = strrchr(b, '/');
    if (s) *s = 0;
    copiar(out, b, n);
#else
    char b[PATH_MAX];
    ssize_t k = readlink("/proc/self/exe", b, sizeof b - 1);
    if (k <= 0) return;
    b[k] = 0;
    char *s = strrchr(b, '/');
    if (s) *s = 0;
    copiar(out, b, n);
#endif
}

static int e_url(const char *s) { return !strncmp(s, "http://", 7) || !strncmp(s, "https://", 8); }

static int url_valida(const char *u) {
    if (!e_url(u) || strlen(u) > 400) return 0;
    for (const char *p = u; *p; p++) if ((unsigned char)*p <= 32 || strchr("\"'`\\<>|^", *p)) return 0;
    return 1;
}

static int nome_biblioteca_valido(const char *s) {
    size_t k = strlen(s);
    if (k == 0 || k > 60) return 0;
    for (size_t i = 0; i < k; i++) if (!(islower((unsigned char)s[i]) || isdigit((unsigned char)s[i]) || s[i] == '_' || s[i] == '-')) return 0;
    return 1;
}

static void pasta_kairos(const char *sub, char *out, size_t n) {
    const char *h = KAI_HOME();
    snprintf(out, n, "%s/.kairos/%s", h ? h : ".", sub);
}

/* baixa url para destino usando o curl (Windows 10+ e Termux: pkg install curl) */
static int baixar_arquivo(const char *url, const char *destino) {
    char tmp[PATH_MAX + 16];
    snprintf(tmp, sizeof tmp, "%s.parte", destino);
    remove(tmp);
    char *av[] = {"curl", "-fsSL", "--max-time", "30", "--max-filesize", "2000000", "-o", tmp, (char *)url, NULL};
    int r = sis_rodar(av);
    long tam = -1;
    FILE *f = fopen(tmp, "rb");
    if (f) { fseek(f, 0, SEEK_END); tam = ftell(f); fclose(f); }
    if (r != 0 || tam <= 0) { remove(tmp); return 0; }
    remove(destino);
    if (rename(tmp, destino) != 0) { remove(tmp); return 0; }
    return 1;
}

static int tentar_pasta(char *alvo, size_t n, const char *base, const char *nome) {
    snprintf(alvo, n, "%s/%s", base, nome);
    if (fs_existe(alvo) && !fs_eh_pasta(alvo)) return 1;
    snprintf(alvo, n, "%s/%s.kai", base, nome);
    return fs_existe(alvo) && !fs_eh_pasta(alvo);
}

static void resolver_modulo(const char *nome, const char *dir_origem, char *alvo, size_t n) {
    if (e_url(nome)) {
        if (!url_valida(nome)) erro("endereco invalido em usar: '%s'", nome);
        const char *b = strrchr(nome, '/');
        b = b ? b + 1 : nome;
        char arq[128];
        size_t k = 0;
        for (; b[k] && b[k] != '?' && b[k] != '#' && k < 100; k++)
            arq[k] = (isalnum((unsigned char)b[k]) || b[k] == '_' || b[k] == '-' || b[k] == '.') ? b[k] : '_';
        arq[k] = 0;
        if (k == 0) copiar(arq, "modulo.kai", sizeof arq);
        unsigned long h = 5381;
        for (const char *p = nome; *p; p++) h = h * 33 + (unsigned char)*p;
        char pasta[PATH_MAX];
        pasta_kairos("cache", pasta, sizeof pasta);
        snprintf(alvo, n, "%s/%08lx_%s", pasta, h & 0xffffffffUL, arq);
        if (fs_existe(alvo)) return;
        if (!g_permitir_baixar) erro("'%s' e um endereco da internet. Para baixar, rode com --baixar (ou escreva 'permitir internet' no programa). Depois de baixado, fica guardado.", nome);
        fs_mkdir_p(pasta);
        fprintf(stderr, "[Kairos] baixando %s ...\n", nome);
        if (!baixar_arquivo(nome, alvo)) erro("nao consegui baixar '%s' (precisa de internet e do programa curl)", nome);
        return;
    }
    if (nome[0] == '/' || (nome[0] && nome[1] == ':')) {
        copiar(alvo, nome, n);
        if (fs_existe(alvo) && !fs_eh_pasta(alvo)) return;
        snprintf(alvo, n, "%s.kai", nome);
        if (fs_existe(alvo)) return;
        erro("modulo '%s' nao encontrado", nome);
    }
    char base[PATH_MAX], ed[PATH_MAX];
    if (tentar_pasta(alvo, n, dir_origem, nome)) return;
    exe_dir(ed, sizeof ed);
    if (ed[0]) {
        snprintf(base, sizeof base, "%s/bibliotecas", ed);
        if (tentar_pasta(alvo, n, base, nome)) return;
    }
    char pessoal[PATH_MAX];
    pasta_kairos("bibliotecas", pessoal, sizeof pessoal);
    if (tentar_pasta(alvo, n, pessoal, nome)) return;
    if (g_permitir_baixar && nome_biblioteca_valido(nome)) {
        const char *bs = getenv("KAIROS_BASE");
        char url[512];
        snprintf(url, sizeof url, "%s/%s.kai", bs && *bs ? bs : BIB_BASE, nome);
        if (url_valida(url)) {
            fs_mkdir_p(pessoal);
            snprintf(alvo, n, "%s/%s.kai", pessoal, nome);
            fprintf(stderr, "[Kairos] biblioteca '%s' nao encontrada; baixando da internet ...\n", nome);
            if (baixar_arquivo(url, alvo)) return;
        }
    }
    erro("biblioteca '%s' nao encontrada. Procurei na pasta do programa, em 'bibliotecas' ao lado do kairos e em %s. Para baixar a oficial: kairos --instalar %s", nome, pessoal, nome);
}

/* kairos --instalar NOME_OU_ENDERECO */
static int instalar_biblioteca(const char *x) {
    char url[512], nome[128], pasta[PATH_MAX], destino[PATH_MAX + 64];
    if (e_url(x)) {
        if (!url_valida(x)) { fprintf(stderr, "Endereco invalido.\n"); return 1; }
        const char *b = strrchr(x, '/');
        b = b ? b + 1 : x;
        size_t k = 0;
        for (; b[k] && b[k] != '?' && b[k] != '#' && k < 60; k++) nome[k] = (isalnum((unsigned char)b[k]) || b[k] == '_' || b[k] == '-') ? b[k] : '_';
        nome[k] = 0;
        char *ponto = strchr(nome, '.');
        if (ponto) *ponto = 0;
        copiar(url, x, sizeof url);
    } else {
        if (!nome_biblioteca_valido(x)) { fprintf(stderr, "Nome invalido: use letras minusculas, numeros, - e _ (ex.: texto)\n"); return 1; }
        const char *bs = getenv("KAIROS_BASE");
        copiar(nome, x, sizeof nome);
        snprintf(url, sizeof url, "%s/%s.kai", bs && *bs ? bs : BIB_BASE, nome);
    }
    if (!nome[0]) { fprintf(stderr, "Nao entendi o nome da biblioteca.\n"); return 1; }
    pasta_kairos("bibliotecas", pasta, sizeof pasta);
    fs_mkdir_p(pasta);
    snprintf(destino, sizeof destino, "%s/%s.kai", pasta, nome);
    printf("Baixando %s ...\n", url);
    if (!baixar_arquivo(url, destino)) { fprintf(stderr, "Nao consegui baixar. Confira a internet, o endereco e se o programa curl esta instalado.\n"); return 1; }
    printf("Pronto! Instalada em %s\nUse no programa:  usar \"%s\"\n", destino, nome);
    return 0;
}

static void listar_bibliotecas_em(const char *pasta, const char *rotulo) {
    DIR *d = opendir(pasta);
    if (!d) return;
    struct dirent *e;
    int ja = 0;
    while ((e = readdir(d)) != NULL) {
        size_t k = strlen(e->d_name);
        if (k > 4 && !strcmp(e->d_name + k - 4, ".kai")) {
            if (!ja) { printf("%s (%s):\n", rotulo, pasta); ja = 1; }
            printf("  %.*s\n", (int)(k - 4), e->d_name);
        }
    }
    closedir(d);
}

static int listar_bibliotecas(void) {
    char ed[PATH_MAX], p[PATH_MAX];
    exe_dir(ed, sizeof ed);
    if (ed[0]) { snprintf(p, sizeof p, "%s/bibliotecas", ed); listar_bibliotecas_em(p, "Junto do Kairos"); }
    pasta_kairos("bibliotecas", p, sizeof p);
    listar_bibliotecas_em(p, "Instaladas por voce");
    return 0;
}

static unsigned long long hash_arquivo(const char *caminho) {
    unsigned long long h = 1469598103934665603ULL;
    FILE *f = fopen(caminho, "rb");
    if (!f) return 0;
    int ch;
    while ((ch = fgetc(f)) != EOF) { h ^= (unsigned char)ch; h *= 1099511628211ULL; }
    fclose(f);
    return h;
}

/* permitir nativo|apagar|internet|tudo   (so vale no programa principal) */
static int bits_permissao(const char *linha_apos_palavra) {
    int bits = 0;
    const char *r = linha_apos_palavra;
    for (;;) {
        char w[NOMEMAX];
        r = palavra(r, w);
        if (!w[0]) break;
        if (!strcmp(w, "nativo")) bits |= 1;
        else if (!strcmp(w, "apagar")) bits |= 2;
        else if (!strcmp(w, "internet") || !strcmp(w, "baixar")) bits |= 4;
        else if (!strcmp(w, "tudo")) bits |= 7;
        else erro("permitir: use nativo, apagar, internet ou tudo (achei '%s')", w);
    }
    if (!bits) erro("permitir: diga o que liberar (nativo, apagar, internet ou tudo)");
    return bits;
}

static void resolver_pedidos(const char *caminho) {
    int falta = 0;
    if ((g_pedidos & 1) && !g_permitir_nativo) falta |= 1;
    if ((g_pedidos & 2) && !g_permitir_apagar) falta |= 2;
    if ((g_pedidos & 4) && !g_permitir_baixar) falta |= 4;
    if (!falta) return;
    char lista[80];
    snprintf(lista, sizeof lista, "%s%s%s%s%s", (falta & 1) ? "nativo" : "", ((falta & 1) && (falta & 6)) ? ", " : "",
             (falta & 2) ? "apagar" : "", ((falta & 2) && (falta & 4)) ? ", " : "", (falta & 4) ? "internet" : "");
    if (g_bloquear) { fprintf(stderr, "[Kairos] o programa pede permissao (%s), mas --bloquear esta ligado.\n", lista); return; }
    unsigned long long h = hash_arquivo(caminho);
    char arq[PATH_MAX], pasta[PATH_MAX];
    pasta_kairos("", pasta, sizeof pasta);
    pasta_kairos("confiados.txt", arq, sizeof arq);
    int achou = 0;
    FILE *f = fopen(arq, "r");
    if (f) {
        unsigned long long hh;
        int mm;
        while (fscanf(f, "%llx %d", &hh, &mm) == 2) if (hh == h && (mm & falta) == falta) achou = 1;
        fclose(f);
    }
    if (!achou) {
        if (!isatty(0) || getenv("KAIROS_EDITOR")) {
            fprintf(stderr, "[Kairos] o programa pede permissao para: %s. Nao liberado. No terminal o Kairos pergunta; no editor, marque as caixas de permissao; ou use --nativo / --apagar / --baixar.\n", lista);
            return;
        }
        fprintf(stderr, "[Kairos] Este programa pede permissao para: %s\n[Kairos] Isso pode mexer nos seus arquivos ou rodar codigo de verdade. Permitir? (s/n) ", lista);
        fflush(stderr);
        char r[16];
        if (!fgets(r, sizeof r, stdin) || (r[0] != 's' && r[0] != 'S')) { fprintf(stderr, "[Kairos] Nao liberado.\n"); return; }
        fs_mkdir_p(pasta);
        FILE *g = fopen(arq, "a");
        if (g) { fprintf(g, "%016llx %d\n", h, falta); fclose(g); }
    }
    if (falta & 1) g_permitir_nativo = 1;
    if (falta & 2) g_permitir_apagar = 1;
    if (falta & 4) g_permitir_baixar = 1;
}

static void carregar_arquivo(const char *caminho, int prof, const char *pref) {
    if (prof > 20) erro("modulos importando modulos demais (ciclo?)");
    char rp[PATH_MAX];
    if (!realpath(caminho, rp)) erro("nao encontrei o arquivo '%s'", caminho);
    if (prof == 0) {
        FILE *pf = fopen(rp, "r");
        if (pf) {
            char pl[LINHAMAX * 2];
            int pn = 0;
            while (fgets(pl, sizeof pl, pf)) {
                pn++;
                char *pi = pl;
                if (pn == 1 && !memcmp(pl, "\xEF\xBB\xBF", 3)) pi += 3;
                pi[strcspn(pi, "\r\n")] = 0;
                char pw[NOMEMAX];
                const char *pr = palavra(pi, pw);
                if (!strcmp(pw, "permitir")) { g_num = pn; g_arq = -1; g_pedidos |= bits_permissao(pr); }
            }
            fclose(pf);
        }
        g_num = 0;
        if (g_pedidos) resolver_pedidos(rp);
    }
    for (int i = 0; i < g_nreais; i++) if (!strcmp(g_reais[i], rp)) {
        if (pref) erro("o modulo '%s' ja foi usado antes sem este apelido; use o mesmo 'usar' em um so lugar", caminho);
        return; /* ja importado */
    }
    if (g_nreais >= 128 || g_narq >= 128) erro("modulos demais");
    g_reais[g_nreais++] = strdup(rp);
    FILE *f = fopen(rp, "r");
    if (!f) erro("nao consegui abrir '%s'", caminho);
    int arq = g_narq;
    g_pref[g_narq] = pref ? strdup(pref) : NULL;
    g_nomes[g_narq++] = strdup(caminho);
    char l[LINHAMAX * 2];
    int num = 0;
    while (fgets(l, sizeof l, f)) {
        num++;
        g_arq = arq; g_num = num;
        size_t len = strlen(l);
        if (len && l[len - 1] != '\n' && !feof(f)) { fclose(f); erro("linha longa demais (maximo %d caracteres)", LINHAMAX - 1); }
        l[strcspn(l, "\r\n")] = 0;
        char *ini = l;
        if (num == 1 && !memcmp(l, "\xEF\xBB\xBF", 3)) ini += 3;
        if (strlen(ini) >= LINHAMAX) { fclose(f); erro("linha longa demais (maximo %d caracteres)", LINHAMAX - 1); }
        char w[NOMEMAX];
        palavra(ini, w);
        if (!strcmp(w, "permitir")) {
            if (prof > 0) fprintf(stderr, "[Kairos] a biblioteca '%s' tentou usar 'permitir': ignorado (so vale no programa principal)\n", caminho);
            continue;
        }
        if (!strcmp(w, "usar")) {
            Tok t[MAXTOK];
            char ar[ARENA];
            lex(ini, t, ar);
            int com_apelido = t[2].k == K_ID && !strcmp(t[2].s, "como");
            if (t[1].k != K_STR || !(t[2].k == K_END || (com_apelido && t[3].k == K_ID && t[4].k == K_END))) {
                fclose(f); erro("use assim: usar \"modulo\"   ou   usar \"modulo\" como apelido");
            }
            if (com_apelido && (strchr(t[3].s, '.') || strlen(t[3].s) > 30 || reservado(t[3].s))) {
                fclose(f); erro("apelido invalido '%s' (use so letras, numeros e _, ate 30 caracteres)", t[3].s);
            }
            char alvo[PATH_MAX + 8], dir[PATH_MAX];
            copiar(dir, rp, sizeof dir);
            char *bb = strrchr(dir, '/');
            if (bb) *bb = 0; else copiar(dir, ".", sizeof dir);
            fclose(f);
            f = NULL;
            resolver_modulo(t[1].s, dir, alvo, sizeof alvo);
            f = fopen(rp, "r");
            if (!f) erro("nao consegui reabrir '%s'", caminho);
            for (int sk = 0; sk < num; sk++) { if (!fgets(l, sizeof l, f)) break; }
            carregar_arquivo(alvo, prof + 1, com_apelido ? t[3].s : NULL);
            continue;
        }
        add_linha(ini, arq, num);
    }
    fclose(f);
}

typedef struct { int abre, ultimo; } Pil;

/* posicao do '#' que comeca um comentario (ignora os que estao dentro de aspas) */
static size_t fim_codigo(const char *t) {
    int q = 0;
    size_t i = 0;
    for (; t[i]; i++) {
        if (q && t[i] == '\\' && t[i + 1]) { i++; continue; }
        if (t[i] == '"') q = !q;
        else if (!q && t[i] == '#') break;
    }
    return i;
}

static char *dup_n(const char *t, size_t n) {          /* strndup nao existe em todo MinGW */
    char *r = malloc(n + 1);
    if (!r) return NULL;
    memcpy(r, t, n);
    r[n] = 0;
    return r;
}

static void trocar_texto(Linha *L, const char *novo) {
    char *c = strdup(novo);
    if (!c) erro("sem memoria");
    free(L->txt);
    L->txt = c;
}

/* 'escolher x' + 'caso a, b' + 'senao' + 'fim'  viram  guardar / se / senao se / senao / fim */
static void desacucarar_de(int ini) {
    struct { int esc, id, casos; } st[256];
    static int contador = 0;
    int sp = 0;
    for (int i = ini; i < nlin; i++) {
        Linha *L = &lin[i];
        g_arq = L->arq; g_num = L->num;
        char w[NOMEMAX], w2[NOMEMAX];
        const char *r = palavra(L->txt, w);
        palavra(r, w2);
        if (!w[0]) continue;
        int abre = !strcmp(w, "se") || !strcmp(w, "enquanto") || !strcmp(w, "para") || !strcmp(w, "tarefa") ||
                   !strcmp(w, "bloco") || !strcmp(w, "estrutura") || !strcmp(w, "tentar") || !strcmp(w, "testar") ||
                   !strcmp(w, "transacao") || !strcmp(w, "quando");
        if (!strcmp(w, "escolher")) {
            size_t n = fim_codigo(r);
            char *ex = dup_n(r, n);
            if (!ex) erro("sem memoria");
            char *e0 = ex;
            while (*e0 == ' ' || *e0 == '\t') e0++;
            size_t le = strlen(e0);
            while (le > 0 && (e0[le - 1] == ' ' || e0[le - 1] == '\t')) e0[--le] = 0;
            if (!*e0) { free(ex); erro("use: escolher valor   (e nas linhas seguintes: caso 1, 2 ... senao ... fim)"); }
            if (sp >= 255) { free(ex); erro("blocos aninhados demais (maximo 255)"); }
            char novo[LINHAMAX * 2];
            snprintf(novo, sizeof novo, "guardar %s em __esc%d", e0, contador);
            free(ex);
            st[sp].esc = 1; st[sp].id = contador++; st[sp].casos = 0; sp++;
            trocar_texto(L, novo);
        } else if (!strcmp(w, "caso")) {
            if (sp == 0 || !st[sp - 1].esc) erro("'caso' so pode ser usado dentro de 'escolher'");
            size_t n = fim_codigo(r);
            char *resto = dup_n(r, n);
            if (!resto) erro("sem memoria");
            char cond[LINHAMAX * 2] = "";
            size_t co = 0;
            int itens = 0, prof = 0, q = 0;
            const char *ini = resto;
            for (const char *p = resto;; p++) {
                if (*p == '"' && (p == resto || p[-1] != '\\')) q = !q;
                if (!q) { if (*p == '(' || *p == '[') prof++; else if (*p == ')' || *p == ']') prof--; }
                if ((*p == ',' && !q && prof == 0) || !*p) {
                    size_t len = (size_t)(p - ini);
                    while (len > 0 && (*ini == ' ' || *ini == '\t')) { ini++; len--; }
                    while (len > 0 && (ini[len - 1] == ' ' || ini[len - 1] == '\t')) len--;
                    if (len == 0) { free(resto); erro("use: caso valor   (ou: caso valor1, valor2)"); }
                    int w1 = snprintf(cond + co, sizeof cond - co, "%s__esc%d == %.*s", itens ? " ou " : "", st[sp - 1].id, (int)len, ini);
                    if (w1 < 0 || (size_t)w1 >= sizeof cond - co) { free(resto); erro("'caso' comprido demais"); }
                    co += (size_t)w1;
                    itens++;
                    ini = p + 1;
                    if (!*p) break;
                }
            }
            free(resto);
            char novo[LINHAMAX * 2 + 16];
            snprintf(novo, sizeof novo, "%s %s", st[sp - 1].casos == 0 ? "se" : "senao se", cond);
            st[sp - 1].casos++;
            trocar_texto(L, novo);
        } else if (!strcmp(w, "senao") || !strcmp(w, "sen\xc3\xa3o")) {
            if (sp > 0 && st[sp - 1].esc && st[sp - 1].casos == 0) erro("'escolher' precisa de pelo menos um 'caso' antes do 'senao'");
        } else if (!strcmp(w, "fim")) {
            if (sp > 0) {
                if (st[sp - 1].esc && st[sp - 1].casos == 0) erro("'escolher' sem nenhum 'caso'");
                sp--;
            }
        } else if (abre) {
            if (sp >= 255) erro("blocos aninhados demais (maximo 255)");
            st[sp].esc = 0; st[sp].id = 0; st[sp].casos = 0; sp++;
        }
    }
}

static int kw(const char *w, const char *a, const char *b) { return !strcmp(w, a) || (b && !strcmp(w, b)); }

static void preparar_de(int ini) {
    desacucarar_de(ini);
    Pil st[256];
    int sp = 0;
    for (int i = ini; i < nlin; i++) {
        Linha *L = &lin[i];
        g_arq = L->arq; g_num = L->num;
        char w[NOMEMAX], w2[NOMEMAX];
        const char *r = palavra(L->txt, w);
        palavra(r, w2);
        int t = L_OUTRO;
        if (!w[0]) t = L_VAZIO;
        else if (kw(w, "se", NULL)) t = L_SE;
        else if (kw(w, "senao", "sen\xc3\xa3o")) t = kw(w2, "se", NULL) ? L_SENAOSE : L_SENAO;
        else if (kw(w, "enquanto", NULL)) t = L_ENQ;
        else if (kw(w, "para", NULL)) t = L_PARA;
        else if (kw(w, "tarefa", NULL)) t = L_TAREFA;
        else if (kw(w, "bloco", NULL)) t = L_BLOCO;
        else if (kw(w, "estrutura", NULL)) t = L_ESTR;
        else if (kw(w, "fim", NULL)) t = L_FIM;
        else if (kw(w, "parar", NULL)) t = L_PARAR;
        else if (kw(w, "continuar", NULL)) t = L_CONT;
        else if (kw(w, "tentar", NULL)) t = L_TENTAR;
        else if (kw(w, "se_falhar", NULL)) t = L_SEFALHOU;
        else if (kw(w, "testar", NULL)) t = L_TESTAR;
        else if (kw(w, "transacao", "transa\xc3\xa7\xc3\xa3o")) t = L_TRANSACAO;
        else if (kw(w, "quando", NULL)) t = L_QUANDO;
        L->tipo = t;
        switch (t) {
            case L_SE: case L_ENQ: case L_PARA: case L_TAREFA: case L_BLOCO: case L_ESTR: case L_TENTAR: case L_TESTAR:
            case L_TRANSACAO: case L_QUANDO:
                if ((t == L_TAREFA || t == L_BLOCO || t == L_ESTR || t == L_TESTAR || t == L_QUANDO) && sp > 0)
                    erro("'%s' nao pode ficar dentro de outro bloco; coloque no nivel de fora", w);
                if (sp >= 255) erro("blocos aninhados demais (maximo 255)");
                st[sp].abre = i; st[sp].ultimo = i; sp++;
                break;
            case L_SENAOSE: case L_SENAO: {
                if (sp == 0 || lin[st[sp - 1].abre].tipo != L_SE) erro("'senao' sem um 'se' correspondente");
                Pil *p = &st[sp - 1];
                if (lin[p->ultimo].tipo == L_SENAO) erro("depois de 'senao' nao pode vir outro 'senao' (use 'senao se')");
                lin[p->ultimo].alvo = i;
                p->ultimo = i;
                L->abre = p->abre;
                break;
            }
            case L_SEFALHOU: {
                if (sp == 0 || (lin[st[sp - 1].abre].tipo != L_TENTAR && lin[st[sp - 1].abre].tipo != L_TRANSACAO)) erro("'se_falhar' sem um 'tentar' (ou 'transacao') correspondente");
                Pil *p = &st[sp - 1];
                if (p->ultimo != p->abre) erro("so pode haver um 'se_falhar' por 'tentar' ou 'transacao'");
                lin[p->abre].alvo = i;
                p->ultimo = i;
                L->abre = p->abre;
                break;
            }
            case L_FIM: {
                if (sp == 0) erro("'fim' sobrando: nao ha nada aberto para fechar");
                Pil p = st[--sp];
                L->abre = p.abre;
                if (lin[p.abre].tipo == L_ESTR) {
                    lin[p.abre].fim = i;
                    definir_estrutura(p.abre, i, &estruturas[lin[p.abre].alvo]);
                    break;
                }
                if (lin[p.abre].tipo == L_TENTAR || lin[p.abre].tipo == L_TRANSACAO) {
                    lin[p.abre].fim = i;
                    if (p.ultimo == p.abre) lin[p.abre].alvo = i; else lin[p.ultimo].fim = i;
                    break;
                }
                if (lin[p.abre].tipo == L_SE) {
                    lin[p.ultimo].alvo = i;
                    for (int j = p.abre; j != i; j = lin[j].alvo) lin[j].fim = i;
                } else lin[p.abre].fim = i;
                break;
            }
            case L_PARAR: case L_CONT: {
                int ok = 0;
                for (int k = sp - 1; k >= 0; k--) {
                    int ti = lin[st[k].abre].tipo;
                    if (ti == L_ENQ || ti == L_PARA) { L->abre = st[k].abre; ok = 1; break; }
                }
                if (!ok) erro("'%s' so pode ser usado dentro de enquanto ou para", w);
                break;
            }
        }
        if (t == L_ESTR) {
            Tok tk[MAXTOK];
            char ar[ARENA];
            lex(L->txt, tk, ar);
            if (tk[1].k != K_ID || tk[2].k != K_END) erro("use: estrutura nome   (e nas linhas seguintes: campo tipo ... fim)");
            if (reservado(tk[1].s)) erro("'%s' e um nome reservado", tk[1].s);
            if (achar_estrutura(tk[1].s)) erro("a estrutura '%s' foi definida duas vezes", tk[1].s);
            if (nestruturas >= MAXESTR) erro("estruturas demais (maximo %d)", MAXESTR);
            memset(&estruturas[nestruturas], 0, sizeof estruturas[0]);
            copiar(estruturas[nestruturas].nome, tk[1].s, NOMEMAX);
            L->alvo = nestruturas++;
        }
        if (t == L_QUANDO) {
            if (nquandos >= 64) erro("regras 'quando' demais (maximo 64)");
            memset(&quandos[nquandos], 0, sizeof quandos[0]);
            quandos[nquandos].linha = i;
            nquandos++;
        }
        if (t == L_TAREFA || t == L_BLOCO) {
            Tok tk[MAXTOK];
            char ar[ARENA];
            lex(L->txt, tk, ar);
            if (tk[1].k != K_ID) erro("de um nome para a %s (ex.: %s nome)", w, w);
            if (reservado(tk[1].s)) erro("'%s' e um nome reservado", tk[1].s);
            int p = 2;
            if (t == L_TAREFA) {
                if (ntarefas >= 256) erro("tarefas demais");
                char nomec[NOMEMAX * 2];
                nome_no_modulo(nomec, sizeof nomec, tk[1].s);
                if (achar_tarefa(nomec)) {
                    if (!g_repl) erro("a tarefa '%s' foi definida duas vezes", tk[1].s);
                    for (int q = 0; q < ntarefas; q++) if (!strcmp(tarefas[q].nome, nomec)) { memmove(&tarefas[q], &tarefas[q + 1], (size_t)(ntarefas - q - 1) * sizeof tarefas[0]); ntarefas--; break; }
                }
                Tarefa *T = &tarefas[ntarefas];
                memset(T, 0, sizeof *T);
                copiar(T->nome, nomec, sizeof T->nome);
                T->linha = i;
                if (tk[p].k == K_OP && !strcmp(tk[p].s, "(")) {
                    p++;
                    while (tk[p].k != K_END && !(tk[p].k == K_OP && !strcmp(tk[p].s, ")"))) {
                        if (tk[p].k != K_ID) erro("parametro invalido na tarefa '%s'", T->nome);
                        if (T->np >= 8) erro("tarefa com parametros demais (maximo 8)");
                        copiar(T->p[T->np++], tk[p].s, NOMEMAX);
                        p++;
                        if (tk[p].k == K_OP && !strcmp(tk[p].s, ",")) p++;
                    }
                    if (!(tk[p].k == K_OP && !strcmp(tk[p].s, ")"))) erro("faltou fechar o parentese ')'");
                    p++;
                }
                if (tk[p].k != K_END) erro("sobrou algo depois do nome da tarefa");
                ntarefas++;
            } else {
                if (nblocos >= 256) erro("blocos demais");
                char nomec[NOMEMAX * 2];
                nome_no_modulo(nomec, sizeof nomec, tk[1].s);
                if (achar_bloco(nomec)) {
                    if (!g_repl) erro("o bloco '%s' foi definido duas vezes", tk[1].s);
                    for (int q = 0; q < nblocos; q++) if (!strcmp(blocos[q].nome, nomec)) { memmove(&blocos[q], &blocos[q + 1], (size_t)(nblocos - q - 1) * sizeof blocos[0]); nblocos--; break; }
                }
                Bloco *B = &blocos[nblocos];
                memset(B, 0, sizeof *B);
                copiar(B->nome, nomec, sizeof B->nome);
                B->linha = i; B->ativo = 1;
                while (tk[p].k == K_ID && (!strcmp(tk[p].s, "depende") || !strcmp(tk[p].s, "entradas") || !strcmp(tk[p].s, "saidas"))) {
                    int cat = tk[p].s[0] == 'd' ? 0 : tk[p].s[0] == 'e' ? 1 : 2;
                    p++;
                    for (;;) {
                        if (cat == 0) {
                            if (tk[p].k != K_ID) erro("depois de 'depende' va o nome de um bloco");
                            if (B->nd >= 8) erro("bloco com dependencias demais (maximo 8)");
                            { char dc[NOMEMAX * 2]; nome_no_modulo(dc, sizeof dc, tk[p].s); copiar(B->d[B->nd++], dc, NOMEMAX); }
                        } else {
                            if (tk[p].k != K_STR) erro("depois de '%s' va o caminho de um arquivo entre aspas", cat == 1 ? "entradas" : "saidas");
                            if (cat == 1) { if (B->nent >= 6) erro("bloco com entradas demais (maximo 6)"); copiar(B->ent[B->nent++], tk[p].s, sizeof B->ent[0]); }
                            else { if (B->nsai >= 6) erro("bloco com saidas demais (maximo 6)"); copiar(B->sai[B->nsai++], tk[p].s, sizeof B->sai[0]); }
                        }
                        p++;
                        if ((tk[p].k == K_ID && !strcmp(tk[p].s, "e")) || (tk[p].k == K_OP && !strcmp(tk[p].s, ","))) { p++; continue; }
                        break;
                    }
                }
                if (tk[p].k != K_END) erro("sobrou '%s' depois do bloco; use: bloco nome depende outro entradas \"a\" saidas \"b\"", tk[p].s);
                nblocos++;
            }
        }
    }
    if (sp > 0) {
        g_arq = lin[st[sp - 1].abre].arq; g_num = lin[st[sp - 1].abre].num;
        erro("este bloco foi aberto aqui mas nunca foi fechado com 'fim'");
    }
}

/* ================= execucao ================= */
typedef struct { int linha, lista, ehint; long long idx; double cur, fim, passo; char nome[NOMEMAX]; } Laco;
static Laco lacos[MAXLACOS];
static int nl = 0;
static long long g_passos = 0, g_limite = 10000000;
static int g_prof = 0;

static int exec_corpo(int pc, int ate);

static int cond_linha(const Linha *L, int ini) {
    Tok t[MAXTOK];
    char ar[ARENA];
    lex(L->txt, t, ar);
    if (t[ini].k == K_END) erro("faltou a condicao depois de '%s'", t[0].s);
    Pz z = {t, ini};
    Val v = ev_ou(&z);
    fim_linha(&z);
    return truthy(&v);
}

static int proxima_clausula(int l) {
    int j = lin[l].alvo;
    for (;;) {
        int ti = lin[j].tipo;
        if (ti == L_FIM) return j;
        if (ti == L_SENAO) return j + 1;
        g_arq = lin[j].arq; g_num = lin[j].num;
        if (cond_linha(&lin[j], 2)) return j + 1;
        j = lin[j].alvo;
    }
}

static void set_laco_var(Laco *lc) {
    Val v = lc->ehint ? v_int((long long)lc->cur) : v_dec(lc->cur);
    definir(lc->nome, &v);
}

static int iniciar_para(int pc) {
    Tok t[MAXTOK];
    char ar[ARENA];
    lex(lin[pc].txt, t, ar);
    Pz z = {t, 1};
    if (nl >= MAXLACOS) erro("lacos aninhados demais (maximo %d)", MAXLACOS);
    Laco loc;
    Laco *lc = &loc;
    memset(lc, 0, sizeof *lc);
    lc->linha = pc;
    lc->lista = -1;
    if (eh_id(&z, "cada")) {
        z.p++;
        if (t[z.p].k != K_ID) erro("use: para cada item em lista");
        copiar(lc->nome, t[z.p].s, sizeof lc->nome);
        z.p++;
        if (!eh_id(&z, "em")) erro("faltou 'em' (use: para cada item em lista)");
        z.p++;
        Val v = ev_ou(&z);
        fim_linha(&z);
        if (v.t == T_MAPA) {
            Mapa *m = mapas[v.lista];
            int h = lista_nova();
            for (int i = 0; i < m->n; i++) lista_add(h, &m->k[i]);
            v = v_lista(h);
        }
        if (v.t != T_LISTA) erro("'para cada' precisa de uma lista (ou mapa), mas recebeu %s", nome_tipo(v.t));
        Lista *l = listas[v.lista];
        if (l->n == 0) return lin[pc].fim + 1;
        lc->lista = v.lista;
        lc->idx = 1;
        lacos[nl] = loc;
        nl++;
        definir(lc->nome, &l->it[0]);
        return pc + 1;
    }
    if (t[1].k != K_ID) erro("use: para i de 1 ate 10   (ou: para cada item em lista)");
    copiar(lc->nome, t[1].s, sizeof lc->nome);
    z.p = 2;
    if (!eh_id(&z, "de")) erro("faltou 'de' (use: para i de 1 ate 10)");
    z.p++;
    Val a = ev_ou(&z);
    if (!(eh_id(&z, "ate") || eh_id(&z, "at\xc3\xa9"))) erro("faltou 'ate' (use: para i de 1 ate 10)");
    z.p++;
    Val b = ev_ou(&z);
    Val c = v_int(1);
    if (eh_id(&z, "passo")) { z.p++; c = ev_ou(&z); }
    fim_linha(&z);
    if (!es_num(&a) || !es_num(&b) || !es_num(&c)) erro("'para' precisa de numeros no inicio, no fim e no passo");
    lc->ehint = (a.t == T_INT && c.t == T_INT);
    lc->cur = como_dec(&a); lc->fim = como_dec(&b); lc->passo = como_dec(&c);
    if (lc->passo == 0) erro("o passo do 'para' nao pode ser zero");
    if (lc->passo > 0 ? lc->cur > lc->fim : lc->cur < lc->fim) return lin[pc].fim + 1;
    lacos[nl] = loc;
    nl++;
    set_laco_var(lc);
    return pc + 1;
}

static int avancar_para(int ab) {
    if (nl <= 0 || lacos[nl - 1].linha != ab) erro("erro interno: laco 'para' fora de ordem");
    Laco *lc = &lacos[nl - 1];
    if (lc->lista >= 0) {
        lc->idx++;
        Lista *l = listas[lc->lista];
        if (lc->idx > l->n) { nl--; return lin[ab].fim + 1; }
        definir(lc->nome, &l->it[lc->idx - 1]);
        return ab + 1;
    }
    lc->cur += lc->passo;
    if (lc->passo > 0 ? lc->cur > lc->fim : lc->cur < lc->fim) { nl--; return lin[ab].fim + 1; }
    set_laco_var(lc);
    return ab + 1;
}

static int dist(const char *a, const char *b);
/* 'Voce quis dizer ...?' para variavel digitada errado (devolve "" se nada parecido) */
static const char *sugerir_var(const char *nome) {
    static char sug[NOMEMAX * 2 + 40];
    sug[0] = 0;
    if (strlen(nome) < 3) return sug;
    const char *melhor = NULL;
    int md = 3;
    Escopo *es[2] = { sp_esc > 0 ? pilha[sp_esc - 1] : NULL, &glob };
    for (int k = 0; k < 2; k++) {
        if (!es[k]) continue;
        for (int i = 0; i < es[k]->n; i++) {
            const char *c = es[k]->v[i].nome;
            if (c[0] == '_') continue;
            int d = dist(nome, c);
            if (d < md) { md = d; melhor = c; }
        }
    }
    if (melhor) snprintf(sug, sizeof sug, ". Voce quis dizer '%s'?", melhor);
    return sug;
}

static int dist(const char *a, const char *b) {
    int la = (int)strlen(a), lb = (int)strlen(b);
    if (la > 30 || lb > 30) return 99;
    int d[32][32];
    for (int i = 0; i <= la; i++) d[i][0] = i;
    for (int j = 0; j <= lb; j++) d[0][j] = j;
    for (int i = 1; i <= la; i++)
        for (int j = 1; j <= lb; j++) {
            int m = d[i - 1][j - 1] + (a[i - 1] != b[j - 1]);
            if (d[i - 1][j] + 1 < m) m = d[i - 1][j] + 1;
            if (d[i][j - 1] + 1 < m) m = d[i][j - 1] + 1;
            d[i][j] = m;
        }
    return d[la][lb];
}

static const char *COMANDOS[] = {"mostrar", "guardar", "somar", "subtrair", "multiplicar", "dividir", "ler", "esperar",
    "listar", "apagar", "se", "senao", "enquanto", "para", "parar", "continuar", "fim", "tarefa", "bloco", "retornar",
    "rodar", "ativar", "desativar", "falhar", "escrever", "acrescentar", "copiar", "mover", "renomear", "criar_pasta",
    "adicionar", "remover", "ordenar", "notificar", "vibrar", "lanterna", "limite_passos", "chamar", "sair", "usar",
    "reservar", "liberar", "preencher", "proteger", "mapear", "desmapear", "estrutura",
    "definir_prioridade", "definir_afinidade", "encerrar", "biblioteca", "descarregar", "tentar", "se_falhar",
    "escolher", "caso", "testar", "constante", "afirmar", "afirmar_igual",
    "transacao", "cancelar_transacao", "quando", "vigiar", "parar_vigia", "historico", "sem_historico", "desfazer", "planejar", NULL};

static int try_numero(const char *s, Val *out) {
    char *e;
    while (*s == ' ') s++;
    if (!*s) return 0;
    errno = 0;
    long long i = strtoll(s, &e, 10);
    if (e != s && !errno) { while (*e == ' ') e++; if (!*e) { *out = v_int(i); return 1; } }
    double d = strtod(s, &e);
    if (e != s && isfinite(d)) { while (*e == ' ') e++; if (!*e) { *out = v_dec(d); return 1; } }
    return 0;
}

static Var *var_lista(const char *nome, const char *cmd) {
    Var *v = achar_var(nome);
    if (!v) erro("a lista '%s' ainda nao existe (crie com: guardar lista() em %s)", nome, nome);
    if (v->v.t != T_LISTA) erro("'%s' nao e uma lista, e %s (comando %s)", nome, nome_tipo(v->v.t), cmd);
    return v;
}

/* ---------- transacoes: desfazem as operacoes de arquivo se algo falhar ---------- */
enum { J_CRIOU, J_PASTA, J_BACKUP, J_MOVEU };
typedef struct { int tipo; char *a, *b; } JOp;
typedef struct { JOp *op; int n, cap; } Trans;
#define MAXTRANS 32
static Trans g_tr[MAXTRANS];
static int g_ntr = 0, g_tr_seq = 0, g_cancelando = 0;

static char *dup_s(const char *s) { return s ? dup_n(s, strlen(s)) : NULL; }

static void tr_reg(int tipo, const char *a, const char *b) {
    if (!g_ntr) return;
    Trans *t = &g_tr[g_ntr - 1];
    if (t->n == t->cap) {
        int nc = t->cap ? t->cap * 2 : 16;
        JOp *p = realloc(t->op, (size_t)nc * sizeof *p);
        if (!p) erro("sem memoria");
        t->op = p; t->cap = nc;
    }
    t->op[t->n].tipo = tipo; t->op[t->n].a = dup_s(a); t->op[t->n].b = dup_s(b);
    t->n++;
}
/* ja existe copia de seguranca (ou registro de criacao) deste caminho em alguma transacao aberta? */
static int tr_ja_guardado(const char *cam) {
    for (int k = 0; k < g_ntr; k++)
        for (int i = 0; i < g_tr[k].n; i++) {
            JOp *o = &g_tr[k].op[i];
            if (o->tipo == J_MOVEU && (!strcmp(o->a, cam) || !strcmp(o->b, cam))) return 0;
        }
    for (int k = 0; k < g_ntr; k++)
        for (int i = 0; i < g_tr[k].n; i++) {
            JOp *o = &g_tr[k].op[i];
            if ((o->tipo == J_CRIOU || o->tipo == J_BACKUP) && !strcmp(o->a, cam)) return 1;
        }
    return 0;
}
/* chamar ANTES de criar, sobrescrever, acrescentar ou apagar um arquivo */
static void tr_antes_modificar(const char *cam) {
    if (!g_ntr || tr_ja_guardado(cam)) return;
    if (fs_existe(cam) && !fs_eh_pasta(cam)) {
        char bk[1200];
        snprintf(bk, sizeof bk, "%s.kbak%d_%d", cam, (int)getpid(), ++g_tr_seq);
        if (!fs_copiar(cam, bk)) erro("transacao: nao consegui guardar uma copia de seguranca de '%s'", cam);
        tr_reg(J_BACKUP, cam, bk);
    } else if (!fs_existe(cam)) tr_reg(J_CRIOU, cam, NULL);
}
static void tr_abrir(void) {
    if (g_ntr >= MAXTRANS) erro("transacoes aninhadas demais (maximo %d)", MAXTRANS);
    memset(&g_tr[g_ntr++], 0, sizeof(Trans));
}
static void tr_op_liberar(JOp *o) { free(o->a); free(o->b); }
/* termina a transacao de cima com sucesso: as operacoes passam para a de fora (ou, se era a ultima, as copias somem) */
static void tr_fechar_ok(void) {
    Trans t = g_tr[g_ntr - 1];
    memset(&g_tr[g_ntr - 1], 0, sizeof(Trans));
    g_ntr--;
    for (int i = 0; i < t.n; i++) {
        JOp *o = &t.op[i];
        if (g_ntr > 0) tr_reg(o->tipo, o->a, o->b);
        else if (o->tipo == J_BACKUP) remove(o->b);
        tr_op_liberar(o);
    }
    free(t.op);
}
/* desfaz tudo o que a transacao de cima fez, da ultima operacao para a primeira */
static void tr_desfazer_topo(void) {
    Trans t = g_tr[g_ntr - 1];
    memset(&g_tr[g_ntr - 1], 0, sizeof(Trans));
    g_ntr--;
    for (int i = t.n - 1; i >= 0; i--) {
        JOp *o = &t.op[i];
        switch (o->tipo) {
            case J_CRIOU: remove(o->a); break;
            case J_PASTA:
#ifdef _WIN32
                RemoveDirectoryA(o->a);
#else
                remove(o->a);
#endif
                break;
            case J_BACKUP: fs_copiar(o->b, o->a); remove(o->b); break;
            case J_MOVEU: if (rename(o->b, o->a) != 0 && fs_copiar(o->b, o->a)) remove(o->b); break;
        }
        tr_op_liberar(o);
    }
    free(t.op);
}

static void escrever_arquivo(const char *c, const Val *conteudo, const char *modo, int sob) {
    const char *buf = fmt_val(conteudo);
    if (fs_eh_pasta(c)) erro("'%s' e uma pasta, nao um arquivo", c);
    if (modo[0] == 'w' && fs_existe(c) && !sob)
        erro("'%s' ja existe; use 'acrescentar' para adicionar no fim, ou coloque 'sobrescrever' no fim do comando", c);
    tr_antes_modificar(c);
    FILE *f = fopen(c, modo);
    if (!f) erro("nao consegui abrir '%s' para escrever (%s)", c, strerror(errno));
    fputs(buf, f);
    fputc('\n', f);
    if (fclose(f) != 0) erro("falha ao gravar '%s'", c);
}

static int exec_corpo(int pc, int ate);
static void rodar_grafo(Bloco *alvo, int paralelo, int nproc, int forcar);
static void planejar_grafo(Bloco *alvo, int forcar);
static void executar_bloco(Bloco *b, int forcar);

/* roda as linhas [ini, fim) protegidas: um erro vira "falhou" (devolve 0) em vez de derrubar o programa */
static int exec_protegido(int ini, int fim) {
    jmp_buf jb;
    jmp_buf *ant = g_handler;
    volatile int sp0 = sp_esc, nl0 = nl, prof0 = g_prof, ag = g_arq, nm = g_num, sil0 = g_silencio;
    volatile size_t tmp0 = tmp_n;
    volatile int ok = 1;
    g_handler = &jb;
    g_silencio = 0;
    if (setjmp(jb) == 0) {
        g_prof++;
        exec_corpo(ini, fim);
        g_prof--;
        g_handler = ant;
        g_silencio = sil0;
    } else {
        g_handler = ant;
        g_silencio = sil0;
        tmp_soltar(tmp0);
        desempilhar_ate(sp0);
        nl = nl0; g_prof = prof0; g_seco = 0;
        g_arq = ag; g_num = nm;
        ok = 0;
        if (g_cancelando && g_handler) longjmp(*g_handler, 1);   /* 'cancelar_transacao' atravessa blocos */
    }
    return ok;
}

/* ---------- quando: regras que reagem a condicoes (rodam dentro de 'vigiar') ---------- */

static double agora_mono(void) {
#ifdef _WIN32
    return (double)GetTickCount64() / 1000.0;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
#endif
}
/* indice do primeiro token que ja nao faz parte da condicao (uma virgula fora de parenteses, ou o fim) */
static int quando_corte(Tok *t) {
    int depth = 0, k = 1;
    for (; t[k].k != K_END; k++) {
        if (t[k].k != K_OP) continue;
        if (!strcmp(t[k].s, "(") || !strcmp(t[k].s, "[")) depth++;
        else if (!strcmp(t[k].s, ")") || !strcmp(t[k].s, "]")) depth--;
        else if (depth == 0 && !strcmp(t[k].s, ",")) break;
    }
    return k;
}
static void quando_ler_cabecalho(Quando *q) {
    Tok t[MAXTOK];
    char ar[ARENA];
    Linha *L = &lin[q->linha];
    g_arq = L->arq; g_num = L->num;
    lex(L->txt, t, ar);
    if (t[1].k == K_END) erro("faltou a condicao depois de 'quando'");
    q->intervalo = 1.0; q->modo = 0;
    int k = quando_corte(t);
    if (k == 1) erro("faltou a condicao depois de 'quando'");
    while (t[k].k == K_OP && !strcmp(t[k].s, ",")) {
        k++;
        if (t[k].k == K_ID && !strcmp(t[k].s, "a") && t[k + 1].k == K_ID && !strcmp(t[k + 1].s, "cada")) {
            Pz z = {t, k + 2};
            Val v = ev_ou(&z);
            q->intervalo = un_segundos(&v, "'a cada'");
            if (q->intervalo <= 0) erro("'a cada' precisa de um tempo maior que zero");
            k = z.p;
        } else if (t[k].k == K_ID && !strcmp(t[k].s, "sempre")) { q->modo = 1; k++; }
        else if (t[k].k == K_ID && !strcmp(t[k].s, "uma_vez")) { q->modo = 2; k++; }
        else erro("depois da virgula use: a cada <tempo>   ou   sempre   ou   uma_vez");
    }
    if (t[k].k != K_END) erro("sobrou '%s' no fim da linha 'quando'", t[k].s);
}
/* avalia a condicao: 1 verdadeira, 0 falsa, -1 deu erro */
static int quando_cond(Quando *q) {
    jmp_buf jb;
    jmp_buf *ant = g_handler;
    volatile int sp0 = sp_esc, nl0 = nl, prof0 = g_prof, ag = g_arq, nm = g_num, sil0 = g_silencio;
    volatile size_t tmp0 = tmp_n;
    volatile int r = -1;
    g_handler = &jb;
    g_silencio = 0;
    if (setjmp(jb) == 0) {
        Tok t[MAXTOK];
        char ar[ARENA];
        Linha *L = &lin[q->linha];
        g_arq = L->arq; g_num = L->num;
        lex(L->txt, t, ar);
        t[quando_corte(t)].k = K_END;
        Pz z = {t, 1};
        Val v = ev_ou(&z);
        fim_linha(&z);
        r = truthy(&v) ? 1 : 0;
        g_handler = ant;
        g_silencio = sil0;
    } else {
        g_handler = ant;
        g_silencio = sil0;
        desempilhar_ate(sp0);
        nl = nl0; g_prof = prof0; g_seco = 0;
        r = -1;
    }
    tmp_soltar(tmp0);
    g_arq = ag; g_num = nm;
    return r;
}
static void vigiar(double limite_s, int tem_limite) {
    if (nquandos == 0) erro("vigiar: o programa nao tem nenhuma regra 'quando'");
    g_vigiou = 1; g_parar_vigia = 0;
    double ini = agora_mono();
    for (int i = 0; i < nquandos; i++) {
        quando_ler_cabecalho(&quandos[i]);
        quandos[i].ativo = 1; quandos[i].anterior = 0; quandos[i].proximo = ini;
    }
    for (;;) {
        double agora = agora_mono();
        int vivas = 0;
        for (int i = 0; i < nquandos; i++) if (quandos[i].ativo) vivas++;
        if (!vivas || g_parar_vigia) break;
        if (tem_limite && agora - ini >= limite_s) break;
        double prox_min = agora + 0.2;
        for (int i = 0; i < nquandos && !g_parar_vigia; i++) {
            Quando *q = &quandos[i];
            if (!q->ativo) continue;
            if (agora >= q->proximo) {
                int c = quando_cond(q);
                q->proximo = agora + q->intervalo;
                if (c < 0) { q->ativo = 0; printf("A regra 'quando' da linha %d foi desligada por causa do erro.\n", lin[q->linha].num); continue; }
                int dispara = c && (q->modo == 1 || !q->anterior);
                q->anterior = c;
                if (dispara) {
                    if (q->modo == 2) q->ativo = 0;
                    if (!exec_protegido(q->linha + 1, lin[q->linha].fim))
                        printf("A regra 'quando' da linha %d foi interrompida por um erro.\n", lin[q->linha].num);
                    g_passos = 0;
                }
            }
            if (q->ativo && q->proximo < prox_min) prox_min = q->proximo;
        }
        double esp = prox_min - agora_mono();
        if (tem_limite) { double r = ini + limite_s - agora_mono(); if (r < esp) esp = r; }
        fflush(stdout);
        if (esp > 0) usleep((useconds_t)(esp * 1e6));
    }
    g_parar_vigia = 0;
}

/* ---------- grafo de blocos: pular o que esta atualizado (como o make) ---------- */
static int bloco_mtime(const char *cam, double *m) {
    struct stat st;
    if (stat(cam, &st) != 0) return 0;
#if defined(_WIN32)
    *m = (double)st.st_mtime;
#elif defined(__APPLE__)
    *m = (double)st.st_mtimespec.tv_sec + (double)st.st_mtimespec.tv_nsec / 1e9;
#else
    *m = (double)st.st_mtim.tv_sec + (double)st.st_mtim.tv_nsec / 1e9;
#endif
    return 1;
}
/* 1 = precisa rodar. 'motivo' diz por que (ou por que pode pular) */
static int bloco_desatualizado(Bloco *b, const char **motivo) {
    if (b->nsai == 0) { *motivo = "sem 'saidas', entao sempre roda"; return 1; }
    double minsai = 1e300;
    for (int i = 0; i < b->nsai; i++) {
        double m;
        if (!bloco_mtime(b->sai[i], &m)) { *motivo = "falta uma saida"; return 1; }
        if (m < minsai) minsai = m;
    }
    for (int i = 0; i < b->nent; i++) {
        double m;
        if (!bloco_mtime(b->ent[i], &m)) { *motivo = "falta uma entrada"; return 1; }
        if (m > minsai) { *motivo = "uma entrada e mais nova que as saidas"; return 1; }
    }
    *motivo = "as saidas estao atualizadas";
    return 0;
}

/* igualdade pelo CONTEUDO (listas e mapas comparados item a item), so para os testes */
static int igual_fundo(const Val *a, const Val *b, int prof) {
    if (prof > 20) return 0;
    if (a->t == T_NADA && b->t == T_NADA) return 1;
    if (a->t == T_LISTA && b->t == T_LISTA) {
        Lista *x = listas[a->lista], *y = listas[b->lista];
        if (x->n != y->n) return 0;
        for (int i = 0; i < x->n; i++) if (!igual_fundo(&x->it[i], &y->it[i], prof + 1)) return 0;
        return 1;
    }
    if (a->t == T_MAPA && b->t == T_MAPA) {
        Mapa *x = mapas[a->lista], *y = mapas[b->lista];
        if (x->n != y->n) return 0;
        for (int i = 0; i < x->n; i++) {
            int j = mapa_achar(y, &x->k[i]);
            if (j < 0 || !igual_fundo(&x->v[i], &y->v[j], prof + 1)) return 0;
        }
        return 1;
    }
    return val_igual(a, b);
}

static int comando(const Linha *L) {
    char w0[NOMEMAX];
    palavra(L->txt, w0);
    if (!strcmp(w0, "listar")) { comando_listar(L->txt); return 0; }
    Tok t[MAXTOK];
    char ar[ARENA];
    lex(L->txt, t, ar);
    if (t[0].k != K_ID) erro("a linha precisa comecar com um comando (ex.: mostrar, guardar, se...)");
    const char *c = t[0].s;
    Pz z = {t, 1};

    if (!strcmp(c, "mostrar")) {
        while (t[z.p].k != K_END) {
            if (eh_op(&z, ",")) { z.p++; continue; }
            Val v = ev_ou(&z);
            fputs(fmt_val(&v), stdout);
        }
        putchar('\n');
        return 0;
    }
    if (!strcmp(c, "guardar")) {
        Val v = ev_ou(&z);
        if (!eh_id(&z, "em")) erro("use: guardar valor em nome");
        z.p++;
        if (t[z.p].k != K_ID) erro("depois de 'em' va o nome da variavel");
        char nome[NOMEMAX];
        copiar(nome, t[z.p].s, sizeof nome);
        z.p++;
        if (eh_op(&z, "[") && t[z.p].colado) {
            z.p++;
            Val idx = ev_ou(&z);
            if (!eh_op(&z, "]")) erro("faltou fechar o colchete ']'");
            z.p++;
            fim_linha(&z);
            Var *mv = achar_var(nome);
            if (mv && mv->v.t == T_MAPA) { mapa_guardar(mv->v.lista, &idx, &v); return 0; }
            if (mv && mv->v.t == T_MEM) {
                if (idx.t == T_TXT) { campo_escrever("guardar", reg_de(&mv->v, "guardar"), idx.s, &v); return 0; }
                if (idx.t != T_INT) erro("a posicao precisa ser um numero inteiro");
                mem_escrever("guardar", reg_de(&mv->v, "guardar"), idx.i, M_BYTE, &v);
                return 0;
            }
            Var *lv = var_lista(nome, "guardar");
            Lista *l = listas[lv->v.lista];
            if (idx.t != T_INT) erro("o indice precisa ser um numero inteiro");
            if (idx.i < 1 || idx.i > l->n) erro("indice %lld fora da lista (ela tem %d itens; use 'adicionar' para aumentar)", idx.i, l->n);
            val_ref(&v);
            val_unref(&l->it[idx.i - 1]);
            l->it[idx.i - 1] = v;
        } else {
            fim_linha(&z);
            definir(nome, &v);
        }
        return 0;
    }
    if (!strcmp(c, "afirmar")) {
        Val v = ev_ou(&z);
        const char *msg = NULL;
        if (eh_op(&z, ",")) { z.p++; Val m = ev_ou(&z); msg = fmt_val(&m); }
        fim_linha(&z);
        if (!truthy(&v)) erro("%s", msg ? msg : "a afirmacao e falsa");
        return 0;
    }
    if (!strcmp(c, "afirmar_igual")) {
        Val v1 = ev_ou(&z);
        if (!eh_op(&z, ",")) erro("use: afirmar_igual valor, esperado");
        z.p++;
        Val v2 = ev_ou(&z);
        const char *msg = NULL;
        if (eh_op(&z, ",")) { z.p++; Val m = ev_ou(&z); msg = fmt_val(&m); }
        fim_linha(&z);
        if (!igual_fundo(&v1, &v2, 0)) {
            char b1[160], b2[160];
            copiar(b1, fmt_val(&v1), sizeof b1);
            copiar(b2, fmt_val(&v2), sizeof b2);
            if (msg) erro("%s (veio %s, esperava %s)", msg, b1, b2);
            erro("veio %s, mas esperava %s", b1, b2);
        }
        return 0;
    }
    if (!strcmp(c, "constante")) {
        Val v = ev_ou(&z);
        if (!eh_id(&z, "em")) erro("use: constante valor em NOME");
        z.p++;
        if (t[z.p].k != K_ID) erro("depois de 'em' va o nome da constante");
        char nome[NOMEMAX];
        copiar(nome, t[z.p].s, sizeof nome);
        z.p++;
        fim_linha(&z);
        definir(nome, &v);
        achar_var(nome)->fixo = 1;
        return 0;
    }
    if (!strcmp(c, "somar") || !strcmp(c, "subtrair") || !strcmp(c, "multiplicar") || !strcmp(c, "dividir")) {
        if (t[1].k != K_ID) erro("use: %s variavel valor", c);
        char nome[NOMEMAX];
        copiar(nome, t[1].s, sizeof nome);
        z.p = 2;
        Val x = ev_ou(&z);
        fim_linha(&z);
        Var *v = achar_var(nome);
        if (!v) erro("a variavel '%s' ainda nao existe (crie com: guardar 0 em %s)%s", nome, nome, sugerir_var(nome));
        char op = c[0] == 's' ? (c[1] == 'o' ? '+' : '-') : c[0] == 'm' ? '*' : '/';
        Val r = aritmetica(op, &v->v, &x);
        definir(nome, &r);
        return 0;
    }
    if (!strcmp(c, "ler")) {
        int modo = 0, p = 1;
        if (t[1].k == K_ID && (!strcmp(t[1].s, "texto") || !strcmp(t[1].s, "numero")) && t[2].k == K_ID) {
            modo = t[1].s[0] == 't' ? 1 : 2;
            p = 2;
        }
        if (t[p].k != K_ID) erro("use: ler nome   (ou: ler texto nome, ler numero nome, e opcionalmente uma pergunta no fim)");
        char nome[NOMEMAX];
        copiar(nome, t[p].s, sizeof nome);
        z.p = p + 1;
        if (t[z.p].k != K_END) {
            Val pr = ev_ou(&z);
            fim_linha(&z);
            fputs(fmt_val(&pr), stdout);
            fflush(stdout);
        }
        SB lb;
        sb_init(&lb);
        char chunk[1024];
        int lido = 0, fim_ln = 0;
        while (!fim_ln && fgets(chunk, sizeof chunk, stdin)) {
            lido = 1;
            size_t cl = strlen(chunk);
            if (cl && chunk[cl - 1] == '\n') fim_ln = 1;
            sb_cat_n(&lb, chunk, cl);
        }
        if (!lido) { sb_liberar(&lb); erro("a entrada acabou: nao ha mais nada para ler"); }
        lb.p[strcspn(lb.p, "\r\n")] = 0;
        Val lv = v_txt_n(lb.p, strlen(lb.p));
        sb_liberar(&lb);
        const char *l = lv.s;
        Val v;
        if (modo == 1) v = v_txt(l);
        else if (try_numero(l, &v)) { }
        else if (modo == 2) erro("'%s' nao e um numero", l);
        else if (!strcmp(l, "verdadeiro")) v = v_bool(1);
        else if (!strcmp(l, "falso")) v = v_bool(0);
        else v = v_txt(l);
        definir(nome, &v);
        return 0;
    }
    if (!strcmp(c, "reservar")) {
        Val n;
        Estrutura *es = NULL;
        if (eh_id(&z, "estrutura")) {
            z.p++;
            if (t[z.p].k != K_ID) erro("use: reservar estrutura nome em variavel");
            es = achar_estrutura(t[z.p].s);
            if (!es) erro("nao existe a estrutura '%s' (defina com: estrutura nome ... fim)", t[z.p].s);
            z.p++;
            n = v_int((long long)es->tam);
        } else {
            n = ev_ou(&z);
            if (eh_id(&z, "bytes") || eh_id(&z, "byte")) z.p++;
        }
        if (!eh_id(&z, "em")) erro("use: reservar 64 bytes em nome   (ou: reservar estrutura nome em variavel)");
        z.p++;
        if (t[z.p].k != K_ID) erro("depois de 'em' va o nome da regiao");
        char nome[NOMEMAX];
        copiar(nome, t[z.p].s, sizeof nome);
        z.p++;
        fim_linha(&z);
        if (n.t != T_INT || n.i < 1) erro("reservar precisa de um numero inteiro de bytes (1 ou mais)");
        if (reservado(nome)) erro("'%s' e um nome reservado da linguagem; escolha outro nome", nome);
        Var *ex = achar_var(nome);
        if (ex && reg_viva(&ex->v)) erro("'%s' ja e uma regiao reservada; use 'liberar %s' antes de reservar de novo", nome, nome);
        Val r = reg_criar(n.i);
        if (es) regs[r.lista].est = (int)(es - estruturas) + 1;
        definir(nome, &r);
        return 0;
    }
    if (!strcmp(c, "liberar")) {
        Val r = ev_ou(&z);
        fim_linha(&z);
        reg_liberar(reg_de(&r, "liberar"));
        return 0;
    }
    if (!strcmp(c, "preencher")) {
        Val rv = ev_ou(&z);
        if (!eh_id(&z, "com")) erro("use: preencher nome com valor   (opcional: de 1 ate 10)");
        z.p++;
        Val val = ev_ou(&z);
        long long de = 1, ate = -1;
        if (eh_id(&z, "de")) {
            z.p++;
            Val a = ev_ou(&z);
            if (!(eh_id(&z, "ate") || eh_id(&z, "at\xc3\xa9"))) erro("use: preencher nome com valor de 1 ate 10");
            z.p++;
            Val b = ev_ou(&z);
            if (a.t != T_INT || b.t != T_INT) erro("as posicoes precisam ser numeros inteiros");
            de = a.i; ate = b.i;
        }
        fim_linha(&z);
        Regiao *r = reg_de(&rv, "preencher");
        if (ate < 0) ate = (long long)r->cap;
        if (ate < de) erro("preencher: o fim (%lld) vem antes do comeco (%lld)", ate, de);
        mem_checar("preencher", r, de, (size_t)(ate - de + 1));
        if (r->so_leitura) erro("preencher: essa regiao esta protegida contra escrita");
        if (val.t != T_INT || val.i < 0 || val.i > 255) erro("preencher: o valor precisa ser um byte (inteiro de 0 a 255)");
        memset(r->d + (de - 1), (int)val.i, (size_t)(ate - de + 1));
        mem_marcar(r, de, (size_t)(ate - de + 1));
        return 0;
    }
    if (!strcmp(c, "proteger")) {
        Val rv = ev_ou(&z);
        if (t[z.p].k != K_ID) erro("use: proteger nome somente_leitura   (ou: leitura_escrita)");
        const char *m = t[z.p].s;
        int so;
        if (!strcmp(m, "somente_leitura")) so = 1;
        else if (!strcmp(m, "leitura_escrita")) so = 0;
        else erro("modo '%s' desconhecido (use: somente_leitura ou leitura_escrita)", m);
        z.p++;
        fim_linha(&z);
        Regiao *pr = reg_de(&rv, "proteger");
        if (!so && pr->fixo_ro) erro("essa regiao foi mapeada so para leitura; mapeie de novo com a palavra 'escrita'");
        pr->so_leitura = so;
        return 0;
    }
    if (!strcmp(c, "mapear")) {
        Val cam = ev_ou(&z);
        if (!eh_id(&z, "em")) erro("use: mapear \"arquivo\" em nome [escrita]");
        z.p++;
        if (t[z.p].k != K_ID) erro("depois de 'em' va o nome da regiao");
        char nome[NOMEMAX];
        copiar(nome, t[z.p].s, sizeof nome);
        z.p++;
        int esc = 0;
        if (eh_id(&z, "escrita")) { esc = 1; z.p++; }
        fim_linha(&z);
        const char *p = arg_txt(c, &cam);
        if (reservado(nome)) erro("'%s' e um nome reservado da linguagem; escolha outro nome", nome);
        Var *ex = achar_var(nome);
        if (ex && reg_viva(&ex->v)) erro("'%s' ja e uma regiao; use 'liberar %s' antes", nome, nome);
        struct stat st;
        if (stat(p, &st) != 0) erro("nao encontrei '%s'", p);
        if (!S_ISREG(st.st_mode)) erro("mapear so funciona com arquivos comuns");
        if (st.st_size < 1) erro("'%s' esta vazio; nao da para mapear", p);
        if (st.st_size > MAXREGBYTES) erro("arquivo grande demais para mapear (maximo %lld MB)", MAXREGBYTES >> 20);
        Val r = reg_mapear(p, (size_t)st.st_size, esc);
        definir(nome, &r);
        return 0;
    }
    if (!strcmp(c, "desmapear")) {
        Val rv = ev_ou(&z);
        fim_linha(&z);
        Regiao *r = reg_de(&rv, "desmapear");
        if (!r->mapa) erro("essa regiao nao veio de 'mapear'; use 'liberar'");
        reg_liberar(r);
        return 0;
    }
    if (!strcmp(c, "definir_prioridade")) {
        Val v = ev_ou(&z);
        fim_linha(&z);
        if (v.t != T_INT || v.i < -20 || v.i > 19) erro("a prioridade e um inteiro de -20 (mais urgente) a 19 (menos urgente)");
        if (setpriority(PRIO_PROCESS, 0, (int)v.i) != 0)
            erro("o sistema nao deixou mudar a prioridade (%s); sem permissao especial so da para aumentar o numero", strerror(errno));
        return 0;
    }
    if (!strcmp(c, "definir_afinidade")) {
        cpu_set_t cs;
        CPU_ZERO(&cs);
        int cont = 0;
        long nc = sysconf(_SC_NPROCESSORS_CONF);
        if (nc < 1 || nc > CPU_SETSIZE) nc = CPU_SETSIZE;
        while (t[z.p].k != K_END) {
            if (eh_op(&z, ",")) { z.p++; continue; }
            Val v = ev_ou(&z);
            if (v.t != T_INT || v.i < 0 || v.i >= nc) erro("nucleo invalido (use numeros de 0 a %ld)", nc - 1);
            CPU_SET((int)v.i, &cs);
            cont++;
        }
        if (!cont) erro("use: definir_afinidade 0 1   (numeros dos nucleos que podem ser usados)");
        if (sched_setaffinity(0, sizeof cs, &cs) != 0) erro("o sistema nao deixou mudar a afinidade (%s)", strerror(errno));
        return 0;
    }
    if (!strcmp(c, "encerrar")) {
        Val pv = ev_ou(&z);
        int forca = 0;
        if (eh_id(&z, "forcar")) { forca = 1; z.p++; }
        fim_linha(&z);
        if (pv.t != T_INT) erro("use: encerrar pid   (ou: encerrar pid forcar)");
        Filho *fh = achar_filho(pv.i);
        if (!fh) erro("encerrar so funciona com processos que o proprio Kairos iniciou (iniciar_processo)");
#ifdef _WIN32
        (void)forca;
        if (filho_atualizar(fh)) TerminateProcess((HANDLE)fh->h, 1);
#else
        if (filho_atualizar(fh)) kill(fh->pid, forca ? SIGKILL : SIGTERM);
#endif
        return 0;
    }
    if (!strcmp(c, "biblioteca")) {
        Val cam = ev_ou(&z);
        if (!eh_id(&z, "em")) erro("use: biblioteca \"libm.so\" em nome");
        z.p++;
        if (t[z.p].k != K_ID) erro("depois de 'em' va o nome da biblioteca");
        char nome[NOMEMAX];
        copiar(nome, t[z.p].s, sizeof nome);
        z.p++;
        fim_linha(&z);
if (g_permitir_nativo) {
        const char *p = arg_txt(c, &cam);
        if (nbibs >= MAXBIBS) erro("bibliotecas demais carregadas (maximo %d)", MAXBIBS);
        void *h = dlopen(p, RTLD_NOW | RTLD_LOCAL);
        if (!h) erro("nao consegui carregar '%s' (%s)", p, dlerror());
        bibs[nbibs] = h;
        Val bv = v_bib(nbibs++);
        definir(nome, &bv);
} else {
        (void)cam;
        erro("biblioteca esta desativada nesta versao (por seguranca): rode com: ./kairos --nativo programa.kai");
}
        return 0;
    }
    if (!strcmp(c, "descarregar")) {
        Val bv = ev_ou(&z);
        fim_linha(&z);
        void *h = bib_de(&bv, "descarregar");
        dlclose(h);
        bibs[bv.lista] = NULL;
        return 0;
    }
    if (!strcmp(c, "esperar")) {
        Val v = ev_ou(&z);
        fim_linha(&z);
        if (!es_num(&v) || como_dec(&v) < 0) erro("esperar precisa de um numero de segundos (0 ou mais)");
        double seg = un_segundos(&v, "esperar");
        g_passos = 0;
        fflush(stdout);
        usleep((useconds_t)(seg * 1000000));
        return 0;
    }
    if (!strcmp(c, "adicionar") || !strcmp(c, "remover") || !strcmp(c, "ordenar")) {
        if (t[1].k != K_ID) erro("use: %s lista%s", c, c[0] == 'o' ? "" : c[0] == 'a' ? " valor" : " posicao");
        { Var *mv = achar_var(t[1].s);
          if (mv && mv->v.t == T_MAPA) {
            if (c[0] != 'r') erro("%s so serve para listas (para mapas use: guardar valor em mapa[\"chave\"] e remover mapa \"chave\")", c);
            z.p = 2;
            Val k = ev_ou(&z);
            fim_linha(&z);
            mapa_checar_chave("remover", &k);
            if (!mapa_remover(mv->v.lista, &k)) erro("o mapa nao tem essa chave para remover");
            return 0;
          } }
        Var *lv = var_lista(t[1].s, c);
        Lista *l = listas[lv->v.lista];
        z.p = 2;
        if (c[0] == 'o') {
            fim_linha(&z);
            int num = 0, tx = 0;
            for (int i = 0; i < l->n; i++) { if (es_num(&l->it[i])) num++; else if (l->it[i].t == T_TXT) tx++; }
            if (num + tx != l->n || (num && tx)) erro("ordenar so funciona com lista so de numeros ou so de textos");
            if (l->n > 1) qsort(l->it, (size_t)l->n, sizeof(Val), cmp_val);
            return 0;
        }
        Val v = ev_ou(&z);
        fim_linha(&z);
        if (c[0] == 'a') { lista_add(lv->v.lista, &v); return 0; }
        if (v.t != T_INT || v.i < 1 || v.i > l->n) erro("posicao invalida para remover (a lista tem %d itens; a primeira posicao e 1)", l->n);
        val_unref(&l->it[v.i - 1]);
        memmove(&l->it[v.i - 1], &l->it[v.i], (size_t)(l->n - v.i) * sizeof(Val));
        l->n--;
        return 0;
    }
    if (!strcmp(c, "retornar")) {
        if (g_prof <= 0) erro("'retornar' so pode ser usado dentro de uma tarefa ou bloco");
        g_ret = v_nada();
        if (t[1].k != K_END) { g_ret = ev_ou(&z); fim_linha(&z); }
        return 1;
    }
    if (!strcmp(c, "sair")) {
        long long cod = 0;
        if (t[1].k != K_END) { Val v = ev_ou(&z); fim_linha(&z); if (v.t != T_INT) erro("sair espera um numero inteiro (codigo)"); cod = v.i; }
        fflush(stdout);
        liberar_tudo();
        exit((int)cod);
    }
    if (!strcmp(c, "falhar")) {
        const char *buf = "falha pedida pelo programa";
        if (t[1].k != K_END) { Val v = ev_ou(&z); fim_linha(&z); buf = fmt_val(&v); }
        erro("%s", buf);
    }
    if (!strcmp(c, "planejar")) {
        if (t[1].k != K_ID) erro("use: planejar nome [forcar]");
        int fc = 0;
        if (t[2].k == K_ID && !strcmp(t[2].s, "forcar") && t[3].k == K_END) fc = 1;
        else if (t[2].k != K_END) erro("use: planejar nome [forcar]");
        char nbl2[NOMEMAX * 2];
        nome_no_modulo(nbl2, sizeof nbl2, t[1].s);
        Bloco *pb = achar_bloco(nbl2);
        if (!pb) pb = achar_bloco(t[1].s);
        if (!pb) erro("nao existe um bloco chamado '%s'", t[1].s);
        planejar_grafo(pb, fc);
        return 0;
    }
    if (!strcmp(c, "vigiar")) {
        double lim = 0;
        int tem = 0;
        if (t[1].k == K_ID && !strcmp(t[1].s, "por")) {
            z.p = 2;
            Val v = ev_ou(&z);
            fim_linha(&z);
            lim = un_segundos(&v, "vigiar por");
            if (lim < 0) erro("vigiar por precisa de um tempo de 0 ou mais");
            tem = 1;
        } else if (t[1].k != K_END) erro("use: vigiar   ou   vigiar por <tempo>   (ex.: vigiar por 30 s)");
        vigiar(lim, tem);
        return 0;
    }
    if (!strcmp(c, "parar_vigia")) {
        if (t[1].k != K_END) erro("use: parar_vigia");
        g_parar_vigia = 1;
        return 0;
    }
    if (!strcmp(c, "cancelar_transacao")) {
        if (t[1].k != K_END) erro("use: cancelar_transacao");
        if (!g_ntr) erro("cancelar_transacao so funciona dentro de um bloco 'transacao'");
        g_cancelando = 1;
        g_silencio = 1;
        erro("transacao cancelada");
    }
    if (!strcmp(c, "historico") || !strcmp(c, "sem_historico") || !strcmp(c, "desfazer")) {
        if (t[1].k != K_ID) erro("use: %s variavel%s", c, c[0] == 'h' ? " [limite]" : "");
        long long lim = 32;
        if (c[0] == 'h' && t[2].k != K_END) {
            z.p = 2;
            Val v = ev_ou(&z);
            fim_linha(&z);
            if (v.t != T_INT || v.i < 1 || v.i > 10000) erro("historico: o limite precisa ser um numero inteiro de 1 a 10000");
            lim = v.i;
        } else if (c[0] != 'h' && t[2].k != K_END) erro("use: %s variavel", c);
        Var *vr = achar_var(t[1].s);
        if (!vr) erro("a variavel '%s' ainda nao existe", t[1].s);
        if (c[0] == 'h') {
            hist_liberar(vr->h);
            vr->h = calloc(1, sizeof(Hist));
            if (vr->h) vr->h->it = calloc((size_t)lim, sizeof(Val));
            if (!vr->h || !vr->h->it) erro("sem memoria");
            vr->h->lim = (int)lim;
        } else if (c[0] == 's') {
            hist_liberar(vr->h);
            vr->h = NULL;
        } else {
            if (!vr->h) erro("'%s' nao tem historico (ligue com: historico %s)", t[1].s, t[1].s);
            if (vr->fixo) erro("'%s' e uma constante: o valor dela nao pode mudar", t[1].s);
            if (vr->h->n == 0) erro("nao ha o que desfazer em '%s' (ainda nao mudou)", t[1].s);
            val_unref(&vr->v);
            vr->v = vr->h->it[--vr->h->n];
            vr->h->mud--;
        }
        return 0;
    }
    if (!strcmp(c, "rodar") || !strcmp(c, "ativar") || !strcmp(c, "desativar")) {
        if (t[1].k != K_ID) erro("use: %s nome", c);
        if ((c[0] == 'a' || c[0] == 'd') && t[2].k != K_END) erro("use: %s nome", c);
        char nbl[NOMEMAX * 2];
        nome_no_modulo(nbl, sizeof nbl, t[1].s);
        Bloco *b = achar_bloco(nbl);
        if (!b) b = achar_bloco(t[1].s);
        if (c[0] == 'a' || c[0] == 'd') {
            if (!b) erro("nao existe um bloco chamado '%s'", t[1].s);
            b->ativo = (c[0] == 'a');
            return 0;
        }
        int graf = 0, par = 0, forcar = 0, np = 4, pp = 2;
        while (t[pp].k != K_END) {
            if (t[pp].k == K_ID && !strcmp(t[pp].s, "forcar")) { forcar = 1; pp++; }
            else if (t[pp].k == K_ID && !strcmp(t[pp].s, "com_dependencias")) { graf = 1; pp++; }
            else if (t[pp].k == K_ID && !strcmp(t[pp].s, "em_paralelo")) { graf = par = 1; pp++; }
            else if (t[pp].k == K_ID && !strcmp(t[pp].s, "com")) {
                z.p = pp + 1;
                Val nv = ev_ou(&z);
                pp = z.p;
                if (nv.t != T_INT || nv.i < 1 || nv.i > 64) erro("'com' precisa de um numero inteiro de 1 a 64 (quantos blocos ao mesmo tempo)");
                np = (int)nv.i;
            } else erro("use: rodar nome [com_dependencias] [em_paralelo [com quantidade]] [forcar]");
        }
        if (b && graf) { rodar_grafo(b, par, np, forcar); return 0; }
        if (b) { executar_bloco(b, forcar); return 0; }
        if (graf || forcar) erro("'%s' nao e um bloco; com_dependencias, em_paralelo e forcar so servem para blocos", t[1].s);
        Tarefa *tf = achar_tarefa_c(t[1].s);
        if (tf && tf->np == 0) { chamar_tarefa(tf, NULL, 0); return 0; }
        erro("nao existe bloco (nem tarefa sem parametros) chamado '%s'", t[1].s);
    }
    if (!strcmp(c, "escrever") || !strcmp(c, "acrescentar")) {
        Val p = ev_ou(&z);
        if (p.t == T_MEM) {
            if (c[0] == 'a') erro("acrescentar so serve para arquivos; para regioes use: escrever nome valor em posicao");
            Val v = ev_ou(&z);
            if (!eh_id(&z, "em")) erro("use: escrever regiao valor em posicao [como tipo]");
            z.p++;
            Val pos = ev_ou(&z);
            char tn[NOMEMAX] = "";
            if (eh_id(&z, "como")) {
                z.p++;
                if (t[z.p].k == K_ID) { copiar(tn, t[z.p].s, sizeof tn); z.p++; }
                else { Val tv = ev_ou(&z); copiar(tn, arg_txt(c, &tv), sizeof tn); }
            }
            fim_linha(&z);
            if (pos.t == T_TXT) { campo_escrever(c, reg_de(&p, c), pos.s, &v); return 0; }
            if (pos.t != T_INT) erro("a posicao precisa ser um numero inteiro");
            int tp = tn[0] ? mem_tipo(c, tn) : v.t == T_DEC ? M_F64 : v.t == T_TXT ? M_TXT : M_BYTE;
            mem_escrever(c, reg_de(&p, c), pos.i, tp, &v);
            return 0;
        }
        Val v = ev_ou(&z);
        int sob = 0;
        if (eh_id(&z, "sobrescrever")) { sob = 1; z.p++; }
        fim_linha(&z);
        escrever_arquivo(arg_txt(c, &p), &v, c[0] == 'e' ? "w" : "a", sob);
        return 0;
    }
    if (!strcmp(c, "copiar") || !strcmp(c, "mover") || !strcmp(c, "renomear")) {
        Val a = ev_ou(&z);
        Val b = ev_ou(&z);
        if (a.t == T_MEM || b.t == T_MEM) {
            if (c[0] != 'c') erro("%s so serve para arquivos", c);
            if (a.t != T_MEM || b.t != T_MEM) erro("copiar: os dois lados precisam ser regioes de memoria (ou os dois arquivos)");
            long long qtd = -1, pde = 1, ppara = 1;
            for (;;) {
                if (eh_id(&z, "quantidade")) { z.p++; Val q = ev_ou(&z); if (q.t != T_INT) erro("quantidade precisa ser inteiro"); qtd = q.i; }
                else if (eh_id(&z, "de")) { z.p++; Val q = ev_ou(&z); if (q.t != T_INT) erro("'de' precisa de posicao inteira"); pde = q.i; }
                else if (eh_id(&z, "para")) { z.p++; Val q = ev_ou(&z); if (q.t != T_INT) erro("'para' precisa de posicao inteira"); ppara = q.i; }
                else break;
            }
            fim_linha(&z);
            Regiao *ra = reg_de(&a, "copiar"), *rb = reg_de(&b, "copiar");
            if (pde < 1 || (size_t)(pde - 1) > ra->cap) erro("copiar: posicao de origem %lld fora da regiao", pde);
            if (qtd < 0) qtd = (long long)ra->cap - (pde - 1);
            if (qtd < 1) erro("copiar: quantidade precisa ser 1 ou mais");
            mem_checar("copiar (origem)", ra, pde, (size_t)qtd);
            mem_checar("copiar (destino)", rb, ppara, (size_t)qtd);
            if (rb->so_leitura) erro("copiar: a regiao de destino esta protegida contra escrita");
            memmove(rb->d + (ppara - 1), ra->d + (pde - 1), (size_t)qtd);
            mem_marcar(rb, ppara, (size_t)qtd);
            return 0;
        }
        int sob = 0;
        if (eh_id(&z, "sobrescrever")) { sob = 1; z.p++; }
        fim_linha(&z);
        const char *de = arg_txt(c, &a), *para = arg_txt(c, &b);
        if (!fs_existe(de)) erro("nao encontrei '%s'", de);
        if (fs_eh_pasta(para)) erro("o destino '%s' e uma pasta; informe o nome completo do arquivo", para);
        if (fs_existe(para) && !sob) erro("'%s' ja existe; coloque 'sobrescrever' no fim do comando se quiser trocar", para);
        if (c[0] == 'c') {
            if (fs_eh_pasta(de)) erro("copiar so funciona com arquivos, nao com pastas");
            tr_antes_modificar(para);
            if (!fs_copiar(de, para)) erro("nao consegui copiar para '%s'", para);
        } else {
            if (fs_existe(para)) tr_antes_modificar(para);
            if (rename(de, para) != 0) {
                if (errno == EXDEV && !fs_eh_pasta(de) && fs_copiar(de, para)) remove(de);
                else erro("nao consegui mover '%s' (%s)", de, strerror(errno));
            }
            tr_reg(J_MOVEU, de, para);
        }
        return 0;
    }
    if (!strcmp(c, "criar_pasta")) {
        Val p = ev_ou(&z);
        fim_linha(&z);
        const char *cam = arg_txt(c, &p);
        if (fs_existe(cam) && !fs_eh_pasta(cam)) erro("'%s' ja existe e nao e uma pasta", cam);
        if (g_ntr) {
            char pf[1200];
            copiar(pf, cam, sizeof pf);
            for (size_t k = 1; ; k++) {
                if (pf[k] == '/' || pf[k] == '\\' || pf[k] == 0) {
                    char sv = pf[k];
                    pf[k] = 0;
                    if (!fs_existe(pf)) tr_reg(J_PASTA, pf, NULL);
                    pf[k] = sv;
                    if (!sv) break;
                }
            }
        }
        if (!fs_mkdir_p(cam)) erro("nao consegui criar a pasta '%s' (%s)", cam, strerror(errno));
        return 0;
    }
    if (!strcmp(c, "apagar")) {
if (g_permitir_apagar) {
        Val p = ev_ou(&z);
        fim_linha(&z);
        const char *cam = arg_txt(c, &p);
        struct stat st;
        if (stat(cam, &st) != 0) erro("nao encontrei '%s'", cam);
        if (!S_ISREG(st.st_mode)) erro("apagar so remove arquivos, nao pastas");
        tr_antes_modificar(cam);
        if (remove(cam) != 0) erro("nao consegui apagar '%s' (%s)", cam, strerror(errno));
} else {
        printf("apagar esta desativado (por seguranca). Para liberar: ./kairos --apagar programa.kai\n");
}
        return 0;
    }
    if (!strcmp(c, "notificar")) {
        Val a = ev_ou(&z), b = v_txt("Kairos");
        int dois = t[z.p].k != K_END;
        if (dois) b = ev_ou(&z);
        fim_linha(&z);
        const char *x = fmt_val(&a), *y = fmt_val(&b);
        if (dois) sis_acao_aparelho("notificar", x, y);
        else sis_acao_aparelho("notificar", y, x);
        return 0;
    }
    if (!strcmp(c, "vibrar")) {
        long long ms = 300;
        if (t[1].k != K_END) { Val v = ev_ou(&z); fim_linha(&z); ms = arg_int(c, &v); }
        if (ms < 1 || ms > 5000) erro("vibrar: use de 1 a 5000 milissegundos");
        char b[16];
        snprintf(b, sizeof b, "%lld", ms);
        sis_acao_aparelho("vibrar", b, NULL);
        return 0;
    }
    if (!strcmp(c, "lanterna")) {
        if (t[1].k != K_ID || t[2].k != K_END) erro("use: lanterna ligar   ou   lanterna desligar");
        int on = !strcmp(t[1].s, "ligar") || !strcmp(t[1].s, "on");
        if (!on && strcmp(t[1].s, "desligar") && strcmp(t[1].s, "off")) erro("use: lanterna ligar   ou   lanterna desligar");
        sis_acao_aparelho("lanterna", on ? "on" : "off", NULL);
        return 0;
    }
    if (!strcmp(c, "limite_passos")) {
        Val v = ev_ou(&z);
        fim_linha(&z);
        if (v.t != T_INT || v.i < 0) erro("limite_passos espera um numero inteiro (0 = sem limite)");
        g_limite = v.i;
        return 0;
    }
    if (!strcmp(c, "chamar") || (t[1].k == K_OP && t[1].colado && !strcmp(t[1].s, "("))) {
        if (!strcmp(c, "chamar")) z.p = 1; else z.p = 0;
        ev_ou(&z);
        fim_linha(&z);
        return 0;
    }
    /* comando desconhecido: sugere o mais parecido */
    const char *melhor = NULL;
    int md = 3;
    for (int i = 0; COMANDOS[i]; i++) {
        int d = dist(c, COMANDOS[i]);
        if (d < md) { md = d; melhor = COMANDOS[i]; }
    }
    if (melhor) erro("comando desconhecido '%s'. Voce quis dizer '%s'?", c, melhor);
    erro("comando desconhecido '%s'. Comandos: mostrar, guardar, ler, se, enquanto, para, tarefa, bloco, listar...", c);
}

static Val chamar_tarefa(Tarefa *t, Val *args, int n) {
    if (n != t->np) erro("a tarefa '%s' espera %d argumento(s), mas recebeu %d", t->nome, t->np, n);
    if (sp_esc >= MAXPROF) erro("chamadas dentro de chamadas demais (maximo %d): recursao sem fim?", MAXPROF);
    Escopo *e = calloc(1, sizeof *e);
    if (!e) erro("sem memoria");
    pilha[sp_esc++] = e;
    size_t tmp0 = tmp_n;
    for (int i = 0; i < t->np; i++) { Var *v = criar_em(e, t->p[i], MAXLOCAL); val_ref(&args[i]); v->v = args[i]; }
    int nl0 = nl, ag = g_arq, nm = g_num;
    g_prof++;
    g_ret = v_nada();
    int r = exec_corpo(t->linha + 1, lin[t->linha].fim);
    g_prof--;
    nl = nl0;
    Val ret = (r == 1) ? g_ret : v_nada();
    if (ret.t == T_TXT) str_ref(ret.s);          /* segura o retorno enquanto os temporarios da tarefa somem */
    tmp_soltar(tmp0);
    desempilhar_ate(sp_esc - 1);
    if (ret.t == T_TXT) tmp_empurrar(ret.s);     /* e entrega ao chamador como temporario dele */
    g_arq = ag; g_num = nm;
    return ret;
}

static int g_salto = 0;
static void executar_teste(int pc);

static int executar_tentar(int pc, int *proximo) {
    int clausula = lin[pc].alvo, fimt = lin[pc].fim;
    jmp_buf jb;
    jmp_buf *ant = g_handler;
    volatile int sp0 = sp_esc, nl0 = nl, prof0 = g_prof, ag = g_arq, nm = g_num, sil0 = g_silencio;
    volatile size_t tmp0 = tmp_n;
    volatile int r = 0;
    g_handler = &jb;
    g_silencio = 1;
    if (setjmp(jb) == 0) {
        r = exec_corpo(pc + 1, clausula);
        g_handler = ant;
        g_silencio = sil0;
    } else {
        g_handler = ant;
        g_silencio = sil0;
        if (g_cancelando && g_handler) longjmp(*g_handler, 1);   /* 'cancelar_transacao' atravessa o 'tentar' */
        tmp_soltar(tmp0);
        desempilhar_ate(sp0);
        nl = nl0; g_prof = prof0; g_seco = 0;
        g_arq = ag; g_num = nm;
        r = 0;
        if (lin[clausula].tipo == L_SEFALHOU) r = exec_corpo(clausula + 1, fimt);
    }
    if (r == 1) return 1;
    if (r == 3) { *proximo = g_salto; return 3; }
    *proximo = fimt + 1;
    return 0;
}

/* transacao ... [se_falhar ...] fim: se algo falhar (ou houver cancelar_transacao) os arquivos voltam ao que eram */
static int executar_transacao(int pc, int *proximo) {
    int clausula = lin[pc].alvo, fimt = lin[pc].fim;
    jmp_buf jb;
    jmp_buf *ant = g_handler;
    volatile int sp0 = sp_esc, nl0 = nl, prof0 = g_prof, ag = g_arq, nm = g_num, sil0 = g_silencio, ntr0 = g_ntr;
    volatile size_t tmp0 = tmp_n;
    volatile int r = 0;
    tr_abrir();
    g_handler = &jb;
    g_silencio = 1;
    if (setjmp(jb) == 0) {
        r = exec_corpo(pc + 1, clausula);
        g_handler = ant;
        g_silencio = sil0;
        tr_fechar_ok();
    } else {
        g_handler = ant;
        g_silencio = sil0;
        int cancelou = g_cancelando;
        g_cancelando = 0;
        while (g_ntr > ntr0 + 1) tr_desfazer_topo();
        tr_desfazer_topo();
        if (!cancelou && lin[clausula].tipo != L_SEFALHOU) erro("%s", g_ultimo_erro);   /* sem se_falhar: o erro continua depois de desfazer */
        tmp_soltar(tmp0);
        desempilhar_ate(sp0);
        nl = nl0; g_prof = prof0; g_seco = 0;
        g_arq = ag; g_num = nm;
        r = 0;
        if (!cancelou) r = exec_corpo(clausula + 1, fimt);
    }
    if (r == 1) return 1;
    if (r == 3) { *proximo = g_salto; return 3; }
    *proximo = fimt + 1;
    return 0;
}

static void executar_bloco(Bloco *b, int forcar) {
    if (!b->ativo) { printf("Bloco '%s' esta desativado.\n", b->nome); return; }
    for (int i = 0; i < b->nd; i++) {
        Bloco *d = achar_bloco(b->d[i]);
        if (!d) erro("o bloco '%s' depende de '%s', que nao existe", b->nome, b->d[i]);
        if (d->estado != 1) {
            printf("Bloco '%s' nao rodou: depende de '%s', que ainda nao rodou com sucesso.\n", b->nome, d->nome);
            return;
        }
    }
    if (!forcar && b->nsai > 0) {
        const char *mot;
        if (!bloco_desatualizado(b, &mot)) { printf("Bloco '%s' pulado: %s.\n", b->nome, mot); b->estado = 1; return; }
    }
    if (exec_protegido(b->linha + 1, lin[b->linha].fim)) b->estado = 1;
    else { b->estado = 2; printf("Bloco '%s' foi interrompido por um erro.\n", b->nome); }
}

/* ---------- grafo de blocos: ordem, etapas, pular o atualizado e rodar em paralelo ---------- */
static void grafo_dfs(int i, int *marca, int *ord, int *nord) {
    if (marca[i] == 2) return;
    if (marca[i] == 1) erro("ciclo nas dependencias: o bloco '%s' depende dele mesmo (direta ou indiretamente)", blocos[i].nome);
    marca[i] = 1;
    for (int k = 0; k < blocos[i].nd; k++) {
        Bloco *d = achar_bloco(blocos[i].d[k]);
        if (!d) erro("o bloco '%s' depende de '%s', que nao existe", blocos[i].nome, blocos[i].d[k]);
        grafo_dfs((int)(d - blocos), marca, ord, nord);
    }
    marca[i] = 2;
    ord[(*nord)++] = i;
}

static void planejar_grafo(Bloco *alvo, int forcar) {
    int marca[256] = {0}, ord[256], nord = 0, nivel[256] = {0}, vai[256] = {0}, maxn = 0;
    const char *razao[256];
    grafo_dfs((int)(alvo - blocos), marca, ord, &nord);
    for (int k = 0; k < nord; k++) {
        int i = ord[k];
        Bloco *b = &blocos[i];
        int lv = 1, dep_roda = 0;
        for (int d = 0; d < b->nd; d++) {
            int j = (int)(achar_bloco(b->d[d]) - blocos);
            if (nivel[j] + 1 > lv) lv = nivel[j] + 1;
            if (vai[j]) dep_roda = 1;
        }
        nivel[i] = lv;
        if (lv > maxn) maxn = lv;
        const char *mot;
        int desat = bloco_desatualizado(b, &mot);
        if (!b->ativo) { vai[i] = 0; razao[i] = "desativado, nao roda"; }
        else if (forcar) { vai[i] = 1; razao[i] = "forcado"; }
        else if (desat) { vai[i] = 1; razao[i] = mot; }
        else if (dep_roda) { vai[i] = 1; razao[i] = "uma dependencia vai rodar"; }
        else { vai[i] = 0; razao[i] = mot; }
    }
    printf("Plano para '%s' (%d bloco(s)):\n", alvo->nome, nord);
    for (int lv = 1; lv <= maxn; lv++) {
        printf("  etapa %d:\n", lv);
        for (int k = 0; k < nord; k++) {
            int i = ord[k];
            if (nivel[i] == lv) printf("    - %s: %s (%s)\n", blocos[i].nome, vai[i] ? "rodar" : "pular", razao[i]);
        }
    }
    printf("Blocos da mesma etapa podem rodar juntos: rodar %s em_paralelo\n", alvo->nome);
}

static void rodar_grafo(Bloco *alvo, int paralelo, int nproc, int forcar) {
    int marca[256] = {0}, ord[256], nord = 0;
    int est[256] = {0};              /* 0 espera, 1 rodando, 2 rodou, 3 pulado, 4 falhou, 5 bloqueado */
    int rod = 0, pul = 0, fal = 0, blo = 0, emand = 0, falhou = 0;
#ifndef _WIN32
    pid_t pids[256];
    memset(pids, 0, sizeof pids);
#else
    if (paralelo) { printf("(paralelismo ainda nao existe no Windows: rodando um bloco de cada vez)\n"); paralelo = 0; }
#endif
    grafo_dfs((int)(alvo - blocos), marca, ord, &nord);
    for (;;) {
        int progresso = 0, pend = 0;
        for (int k = 0; k < nord; k++) {
            int i = ord[k];
            if (est[i] != 0) continue;
            Bloco *b = &blocos[i];
            int pronto = 1, bloq = 0, dep_rodou = 0;
            for (int d = 0; d < b->nd; d++) {
                int j = (int)(achar_bloco(b->d[d]) - blocos);
                if (est[j] == 0 || est[j] == 1) pronto = 0;
                else if (est[j] == 4 || est[j] == 5) bloq = 1;
                else if (est[j] == 2) dep_rodou = 1;
            }
            if (!pronto) { pend++; continue; }
            if (bloq || falhou) {
                est[i] = 5; blo++; progresso = 1;
                printf("Bloco '%s' nao rodou: %s.\n", b->nome, bloq ? "uma dependencia falhou" : "houve uma falha antes");
                continue;
            }
            if (!b->ativo) { est[i] = 5; blo++; progresso = 1; printf("Bloco '%s' esta desativado.\n", b->nome); continue; }
            const char *mot;
            int desat = bloco_desatualizado(b, &mot);
            if (!forcar && !desat && !dep_rodou) {
                est[i] = 3; pul++; b->estado = 1; progresso = 1;
                printf("Bloco '%s' pulado: %s.\n", b->nome, mot);
                continue;
            }
            if (paralelo) {
#ifndef _WIN32
                if (emand >= nproc) { pend++; continue; }
                fflush(stdout);
                pid_t p = fork();
                if (p < 0) erro("nao consegui criar um processo para o bloco '%s' (%s)", b->nome, strerror(errno));
                if (p == 0) {
                    int ok = exec_protegido(b->linha + 1, lin[b->linha].fim);
                    if (!ok) printf("Bloco '%s' foi interrompido por um erro.\n", b->nome);
                    fflush(stdout);
                    _exit(ok ? 0 : 1);
                }
                pids[i] = p; est[i] = 1; emand++; progresso = 1;
#endif
            } else {
                int ok = exec_protegido(b->linha + 1, lin[b->linha].fim);
                progresso = 1;
                if (ok) { est[i] = 2; rod++; b->estado = 1; }
                else { est[i] = 4; fal++; falhou = 1; b->estado = 2; printf("Bloco '%s' foi interrompido por um erro.\n", b->nome); }
            }
        }
#ifndef _WIN32
        if (emand > 0) {
            int stt = 0;
            pid_t p = waitpid(-1, &stt, 0);
            if (p < 0) break;
            for (int k = 0; k < nord; k++) {
                int i = ord[k];
                if (est[i] == 1 && pids[i] == p) {
                    int ok = WIFEXITED(stt) && WEXITSTATUS(stt) == 0;
                    emand--;
                    if (ok) { est[i] = 2; rod++; blocos[i].estado = 1; }
                    else { est[i] = 4; fal++; falhou = 1; blocos[i].estado = 2; }
                    break;
                }
            }
            continue;
        }
#endif
        if (!pend || !progresso) break;
    }
    printf("Resumo de '%s': %d rodaram, %d puladas, %d falharam, %d bloqueadas.\n", alvo->nome, rod, pul, fal, blo);
}

/* testar "nome" ... fim: so roda com 'kairos --testar'; um erro dentro dele e uma falha, nao derruba o programa */
static void executar_teste(int pc) {
    Tok t[MAXTOK];
    char ar[ARENA];
    lex(lin[pc].txt, t, ar);
    if (t[1].k == K_END) erro("use: testar \"nome do teste\"");
    Pz z = {t, 1};
    Val nv = ev_ou(&z);
    fim_linha(&z);
    char nome[200];
    copiar(nome, fmt_val(&nv), sizeof nome);
    int fimt = lin[pc].fim;
    jmp_buf jb;
    jmp_buf *ant = g_handler;
    volatile int sp0 = sp_esc, nl0 = nl, prof0 = g_prof, ag = g_arq, nm = g_num, sil0 = g_silencio;
    volatile size_t tmp0 = tmp_n;
    volatile int falhou = 0, linha_falha = 0;
    char motivo[512] = "";
    g_handler = &jb;
    g_silencio = 1;
    if (setjmp(jb) == 0) {
        exec_corpo(pc + 1, fimt);
    } else {
        falhou = 1;
        linha_falha = g_num;
        copiar(motivo, g_ultimo_erro, sizeof motivo);
        tmp_soltar(tmp0);
        desempilhar_ate(sp0);
        nl = nl0; g_prof = prof0; g_seco = 0;
    }
    g_handler = ant;
    g_silencio = sil0;
    g_arq = ag; g_num = nm;
    if (falhou) { g_testes_falhas++; printf("  FALHOU  %s\n          linha %d: %s\n", nome, linha_falha, motivo); }
    else { g_testes_ok++; printf("  ok      %s\n", nome); }
    fflush(stdout);
}

static int exec_corpo(int pc, int ate) {
    while (pc < ate) {
        Linha *L = &lin[pc];
        g_arq = L->arq; g_num = L->num;
        if (g_limite > 0 && ++g_passos > g_limite)
            erro("passos demais sem 'esperar' (%lld): sera um laco infinito? Para programas longos use 'limite_passos 0'", g_limite);
        switch (L->tipo) {
            case L_VAZIO: pc++; break;
            case L_SE: {
                size_t marca = tmp_n;
                if (cond_linha(L, 1)) pc++; else pc = proxima_clausula(pc);
                tmp_soltar(marca);
                break;
            }
            case L_SENAOSE: case L_SENAO: case L_SEFALHOU: pc = L->fim; break;
            case L_TENTAR: {
                int prox = 0;
                int rt = executar_tentar(pc, &prox);
                if (rt == 1) return 1;
                if (rt == 3 && prox > ate) { g_salto = prox; return 3; }
                pc = prox;
                break;
            }
            case L_ENQ: {
                size_t marca = tmp_n;
                if (cond_linha(L, 1)) pc++; else pc = L->fim + 1;
                tmp_soltar(marca);
                break;
            }
            case L_PARA: {
                size_t marca = tmp_n;
                pc = iniciar_para(pc);
                tmp_soltar(marca);
                break;
            }
            case L_TAREFA: case L_BLOCO: case L_ESTR: case L_QUANDO: pc = L->fim + 1; break;
            case L_TRANSACAO: {
                int prox = 0;
                int rt = executar_transacao(pc, &prox);
                if (rt == 1) return 1;
                if (rt == 3 && prox > ate) { g_salto = prox; return 3; }
                pc = prox;
                break;
            }
            case L_TESTAR: {
                size_t marca = tmp_n;
                if (g_modo_teste) executar_teste(pc);
                tmp_soltar(marca);
                pc = L->fim + 1;
                break;
            }
            case L_FIM: {
                int ab = L->abre;
                if (lin[ab].tipo == L_ENQ) pc = ab;
                else if (lin[ab].tipo == L_PARA) pc = avancar_para(ab);
                else pc++;
                break;
            }
            case L_PARAR: {
                int ab = L->abre;
                if (lin[ab].tipo == L_PARA && nl > 0) nl--;
                int alvo = lin[ab].fim + 1;
                if (alvo > ate) { g_salto = alvo; return 3; }
                pc = alvo;
                break;
            }
            case L_CONT: {
                int ab = L->abre;
                int alvo = (lin[ab].tipo == L_ENQ) ? ab : lin[ab].fim;
                if (alvo > ate) { g_salto = alvo; return 3; }
                pc = alvo;
                break;
            }
            default: {
                size_t marca = tmp_n;
                if (comando(L) == 1) return 1;   /* 'retornar': o chamador promove o valor */
                tmp_soltar(marca);
                pc++;
            }
        }
    }
    return 0;
}

static void liberar_tudo(void) {
    for (int i = 0; i < nlin; i++) free(lin[i].txt);
    free(lin); lin = NULL; nlin = 0;
    for (int i = 0; i < g_narq; i++) { free(g_nomes[i]); free(g_pref[i]); g_pref[i] = NULL; }
    g_narq = 0;
    for (int i = 0; i < g_nreais; i++) free(g_reais[i]);
    g_nreais = 0;
    for (int i = 0; i < nlistas; i++) {
        for (int j = 0; j < listas[i]->n; j++) val_unref(&listas[i]->it[j]);
        free(listas[i]->it); free(listas[i]);
    }
    free(listas); listas = NULL; nlistas = caplistas = 0;
    for (int i = 0; i < nmapas; i++) {
        Mapa *m = mapas[i];
        for (int j = 0; j < m->n; j++) { val_unref(&m->k[j]); val_unref(&m->v[j]); }
        free(m->k); free(m->v); free(m->idx); free(m);
    }
    free(mapas); mapas = NULL; nmapas = capmapas = 0;
    while (g_ntr > 0) tr_fechar_ok();
    reg_liberar_todas();
    bib_fechar_todas();
    desempilhar_ate(0);
    escopo_soltar_valores(&glob);
    free(glob.v); glob.v = NULL; glob.n = glob.cap = 0;
    tmp_soltar(0);
    free(tmp_pilha); tmp_pilha = NULL; tmp_cap = 0;
    res_limpar();
}


/* kairos --verificar programa.kai: le o programa inteiro e aponta os problemas sem executar nada */
static void verificar_programa(void) {
    int problemas = 0;
    jmp_buf jb;
    g_handler = &jb;
    for (int i = 0; i < nlin; i++) {
        Linha *L = &lin[i];
        g_arq = L->arq; g_num = L->num;
        if (L->tipo == L_ESTR) { i = L->fim; continue; }      /* dentro de 'estrutura' as linhas sao campos */
        if (setjmp(jb) != 0) { problemas++; continue; }
        Tok t[MAXTOK];
        char ar[ARENA];
        lex(L->txt, t, ar);
        if (t[0].k == K_END) continue;
        if (t[0].k != K_ID) erro("a linha precisa comecar com um comando (ex.: mostrar, guardar, se...)");
        int conhecido = L->tipo != L_OUTRO;
        char w0[NOMEMAX];
        palavra(L->txt, w0);
        for (int c = 0; COMANDOS[c] && !conhecido; c++) if (!strcmp(COMANDOS[c], w0)) conhecido = 1;
        if (!conhecido && !(t[1].k == K_OP && t[1].colado && !strcmp(t[1].s, "("))) {
            const char *melhor = NULL;
            int md = 3;
            for (int c = 0; COMANDOS[c]; c++) { int d = dist(w0, COMANDOS[c]); if (d < md) { md = d; melhor = COMANDOS[c]; } }
            if (melhor) erro("comando desconhecido '%s'. Voce quis dizer '%s'?", w0, melhor);
            erro("comando desconhecido '%s'", w0);
        }
        /* toda chamada nome(...) precisa existir (funcao do Kairos ou tarefa) */
        for (int k = 0; t[k].k != K_END; k++) {
            if (t[k].k != K_ID || t[k + 1].k != K_OP || !t[k + 1].colado || strcmp(t[k + 1].s, "(")) continue;
            if (L->tipo == L_TAREFA && k == 1) continue;             /* a propria declaracao */
            if (!strcmp(t[k].s, "chamar") || achar_tarefa_c(t[k].s)) continue;
            int ok = 0;
            for (int q = 0; FUNCOES[q] && !ok; q++) if (!strcmp(FUNCOES[q], t[k].s)) ok = 1;
            if (!ok) erro("nao conheco a funcao ou tarefa '%s'%s", t[k].s, sugerir_funcao(t[k].s));
        }
    }
    g_handler = NULL;
    g_arq = -1; g_num = 0;
    if (problemas) { printf("%d problema(s) encontrado(s).\n", problemas); g_codigo_saida = 1; }
    else printf("OK: %d linha(s), %d tarefa(s), %d bloco(s) - nenhum problema encontrado.\n", nlin, ntarefas, nblocos);
}

/* ---------- REPL: kairos --repl (ou so 'kairos' no terminal) ---------- */
static int repl_delta(const char *txt) {
    char w[NOMEMAX];
    palavra(txt, w);
    if (!strcmp(w, "fim")) return -1;
    if (!strcmp(w, "se") || !strcmp(w, "enquanto") || !strcmp(w, "para") || !strcmp(w, "tarefa") || !strcmp(w, "bloco") ||
        !strcmp(w, "estrutura") || !strcmp(w, "tentar") || !strcmp(w, "escolher") || !strcmp(w, "testar") ||
        !strcmp(w, "transacao") || !strcmp(w, "quando")) return 1;
    return 0;
}

/* uma linha que e so uma conta/valor (ex.: 2 + 3, nome, dobro(4)) mostra o resultado */
static int repl_eh_expressao(const char *txt) {
    while (*txt == ' ' || *txt == '\t') txt++;
    if (!*txt || *txt == '#') return 0;
    if (isdigit((unsigned char)*txt) || strchr("\"($-[", *txt)) return 1;
    char w[NOMEMAX];
    const char *r = palavra(txt, w);
    if (!w[0]) return 0;
    for (int c = 0; COMANDOS[c]; c++) if (!strcmp(COMANDOS[c], w)) return 0;
    if (!strcmp(w, "senao") || !strcmp(w, "sen\xc3\xa3o") || !strcmp(w, "caso")) return 0;
    if (*r == '(' || !strcmp(w, "verdadeiro") || !strcmp(w, "falso") || !strcmp(w, "nao") || !strcmp(w, "n\xc3\xa3o")) return 1;
    if (achar_var(w) != NULL || achar_consulta(w) >= 0) return 1;
    int md = 99;                                  /* parecido com um comando? entao e erro de digitacao dele */
    for (int c = 0; COMANDOS[c]; c++) { int d = dist(w, COMANDOS[c]); if (d < md) md = d; }
    return md > (strlen(w) <= 3 ? 1 : 2);
}

static void repl(void) {
    int tty = isatty(0);
    int num = 0, depth = 0, npend = 0, cappend = 0;
    char **pend = NULL;
    g_nomes[0] = strdup("<repl>");
    g_narq = 1;
    if (tty) { printf("Kairos %s (REPL) - escreva comandos; 'sair' termina.\n", VERSAO); }
    for (;;) {
        if (tty) { fputs(depth > 0 ? "...    " : "kairos> ", stdout); fflush(stdout); }
        char l[LINHAMAX * 2];
        if (!fgets(l, sizeof l, stdin)) break;
        l[strcspn(l, "\r\n")] = 0;
        num++;
        char *ini = l;
        while (*ini == ' ' || *ini == '\t') ini++;
        if (depth == 0 && (!*ini || *ini == '#')) continue;
        if (strlen(ini) >= LINHAMAX) { fprintf(stderr, "linha longa demais (maximo %d caracteres)\n", LINHAMAX - 1); depth = 0; for (int i = 0; i < npend; i++) free(pend[i]); npend = 0; continue; }
        if (depth == 0 && repl_eh_expressao(ini)) {
            jmp_buf jb;
            g_handler = &jb;
            if (setjmp(jb) == 0) {
                g_arq = -1; g_num = 0;
                Tok t[MAXTOK];
                char ar[ARENA];
                lex(ini, t, ar);
                Pz z = {t, 0};
                Val v = ev_ou(&z);
                fim_linha(&z);
                if (v.t != T_NADA) { puts(fmt_val(&v)); }
            } else {
                tmp_soltar(0); desempilhar_ate(0); nl = 0; g_prof = 0; g_seco = 0; g_silencio = 0;
            }
            g_handler = NULL;
            tmp_soltar(0);
            fflush(stdout);
            continue;
        }
        if (npend == cappend) {
            cappend = cappend ? cappend * 2 : 16;
            pend = realloc(pend, (size_t)cappend * sizeof *pend);
            if (!pend) erro("sem memoria");
        }
        pend[npend++] = strdup(ini);
        depth += repl_delta(ini);
        if (depth < 0) { fprintf(stderr, "'fim' sobrando: nao ha nada aberto para fechar\n"); depth = 0; for (int i = 0; i < npend; i++) free(pend[i]); npend = 0; continue; }
        if (depth > 0) continue;
        /* o bloco esta completo: carrega e executa */
        int primeira = nlin;
        for (int i = 0; i < npend; i++) { add_linha(pend[i], 0, num - npend + 1 + i); free(pend[i]); }
        npend = 0;
        jmp_buf jb;
        g_handler = &jb;
        volatile int fase = 0;
        if (setjmp(jb) == 0) {
            preparar_de(primeira);
            fase = 1;
            g_arq = -1; g_num = 0;
            exec_corpo(primeira, nlin);
        } else {
            tmp_soltar(0); desempilhar_ate(0); nl = 0; g_prof = 0; g_seco = 0; g_silencio = 0;
            if (fase == 0) {                       /* nao passou do preparo: esquece essas linhas */
                while (ntarefas > 0 && tarefas[ntarefas - 1].linha >= primeira) ntarefas--;
                while (nblocos > 0 && blocos[nblocos - 1].linha >= primeira) nblocos--;
                for (int i = primeira; i < nlin; i++) free(lin[i].txt);
                nlin = primeira;
            }
        }
        g_handler = NULL;
        tmp_soltar(0);
        fflush(stdout);
    }
    for (int i = 0; i < npend; i++) free(pend[i]);
    free(pend);
}

static void *principal(void *arg) {
    (void)arg;
    srandom((unsigned)(time(NULL) ^ getpid()));
    g_ret = v_nada();
    if (g_repl) { repl(); liberar_tudo(); return NULL; }
    carregar_arquivo(g_prog, 0, NULL);
    preparar_de(0);
    g_arq = -1; g_num = 0;
    if (g_verificar) { verificar_programa(); liberar_tudo(); return NULL; }
    exec_corpo(0, nlin);
    if (nquandos > 0 && !g_vigiou)
        fprintf(stderr, "Aviso: o programa tem %d regra(s) 'quando', mas 'vigiar' nunca foi chamado; elas nao rodaram.\n", nquandos);
    if (g_modo_teste) {
        printf("\n%d passaram, %d falharam\n", g_testes_ok, g_testes_falhas);
        if (g_testes_falhas) g_codigo_saida = 1;
    }
    fflush(stdout);
    liberar_tudo();
    return NULL;
}

/* ==================================================================
   EDITOR GRAFICO (so Windows), tema escuro. Abre ao dar dois cliques no
   kairos.exe (ou ao rodar "kairos" sem programa). Escreva, clique em Rodar (F5).
   As caixas de permissao liberam nativo, apagar e internet SO para esta execucao.
   ================================================================== */
#ifdef _WIN32
#define ID_ABRIR 101
#define ID_SALVAR 102
#define ID_RODAR 103
#define ID_PARAR 104
#define ID_LIMPAR 105
#define ID_ENVIAR 106
#define ID_CK0 111
#define WM_SAIDA (WM_APP + 1)
#define WM_FIM (WM_APP + 2)

#define C_FUNDO RGB(22, 22, 22)
#define C_ED RGB(8, 8, 8)
#define C_ED_TXT RGB(232, 232, 232)
#define C_OUT RGB(0, 0, 0)
#define C_OUT_TXT RGB(166, 227, 161)
#define C_BTN RGB(48, 48, 48)
#define C_BTN_SEL RGB(78, 78, 78)
#define C_BORDA RGB(80, 80, 80)
#define C_TXT RGB(236, 236, 236)
#define C_DES RGB(115, 115, 115)
#define C_ACENTO RGB(58, 123, 213)

static HWND g_jan, g_ed, g_out, g_in, g_rot, g_bt[6], g_ck[3];
static int g_chk[3] = {0, 0, 0};
static HANDLE g_proc_gui = NULL, g_pipe_rd = NULL, g_in_wr = NULL;
static HBRUSH g_br_fundo, g_br_ed, g_br_out;
static HFONT g_fonte_ui, g_fonte_mono;
static wchar_t g_arq_gui[MAX_PATH] = L"";

static char *gui_para_utf8(const wchar_t *w, int *n) {
    int t = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    char *b = malloc(t > 0 ? (size_t)t : 1);
    if (!b) { *n = 0; return NULL; }
    if (t > 0) WideCharToMultiByte(CP_UTF8, 0, w, -1, b, t, NULL, NULL);
    *n = t > 0 ? t - 1 : 0;
    return b;
}

/* UTF-8 -> UTF-16, trocando \n por \r\n (a caixa de texto do Windows exige) */
static wchar_t *gui_de_utf8(const char *s, int len) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, len, NULL, 0);
    wchar_t *t = malloc(((size_t)n + 1) * sizeof(wchar_t));
    wchar_t *w = malloc((2 * (size_t)n + 1) * sizeof(wchar_t));
    if (!t || !w) { free(t); free(w); return NULL; }
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s, len, t, n);
    int j = 0;
    for (int i = 0; i < n; i++) {
        if (t[i] == L'\n' && (i == 0 || t[i - 1] != L'\r')) w[j++] = L'\r';
        w[j++] = t[i];
    }
    w[j] = 0;
    free(t);
    return w;
}

static void gui_anexar(const wchar_t *w) {
    int n = GetWindowTextLengthW(g_out);
    SendMessageW(g_out, EM_SETSEL, (WPARAM)n, (LPARAM)n);
    SendMessageW(g_out, EM_REPLACESEL, FALSE, (LPARAM)w);
}

static void gui_titulo(void) {
    wchar_t t[MAX_PATH + 64];
    if (g_arq_gui[0]) swprintf(t, MAX_PATH + 64, L"Kairos 0.7 - %ls", g_arq_gui);
    else wcscpy(t, L"Kairos 0.7 - Editor");
    SetWindowTextW(g_jan, t);
}

static DWORD WINAPI gui_leitor(LPVOID p) {
    (void)p;
    char buf[4096 + 8];
    int resto = 0;
    DWORD n;
    for (;;) {
        if (!ReadFile(g_pipe_rd, buf + resto, 4096, &n, NULL) || n == 0) break;
        int tot = resto + (int)n, corte = tot, i = tot - 1, k = 0;
        while (i >= 0 && k < 3 && ((unsigned char)buf[i] & 0xC0) == 0x80) { i--; k++; }
        if (i >= 0 && (unsigned char)buf[i] >= 0xC0) {
            int precisa = (unsigned char)buf[i] >= 0xF0 ? 4 : (unsigned char)buf[i] >= 0xE0 ? 3 : 2;
            if (tot - i < precisa) corte = i;
        }
        wchar_t *w = gui_de_utf8(buf, corte);
        if (w) PostMessageW(g_jan, WM_SAIDA, 0, (LPARAM)w);
        resto = tot - corte;
        memmove(buf, buf + corte, (size_t)resto);
    }
    PostMessageW(g_jan, WM_FIM, 0, 0);
    return 0;
}

static void gui_botoes(int rodando) {
    EnableWindow(g_bt[2], !rodando);
    EnableWindow(g_bt[3], rodando);
    InvalidateRect(g_bt[2], NULL, TRUE);
    InvalidateRect(g_bt[3], NULL, TRUE);
}

static void gui_rodar(void) {
    if (g_proc_gui) return;
    int len = GetWindowTextLengthW(g_ed), n = 0;
    wchar_t *w = malloc(((size_t)len + 1) * sizeof(wchar_t));
    if (!w) return;
    GetWindowTextW(g_ed, w, len + 1);
    char *u = gui_para_utf8(w, &n);
    free(w);
    if (!u) return;
    wchar_t tmp[MAX_PATH + 32];
    GetTempPathW(MAX_PATH, tmp);
    wcscat(tmp, L"kairos_editor.kai");
    HANDLE f = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) { free(u); MessageBoxW(g_jan, L"Nao consegui gravar o programa temporario.", L"Kairos", MB_ICONERROR); return; }
    DWORD esc;
    WriteFile(f, u, (DWORD)n, &esc, NULL);
    CloseHandle(f);
    free(u);
    SetWindowTextW(g_out, L"");
    wchar_t exe[MAX_PATH], cmd[1500], pasta[MAX_PATH];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    swprintf(cmd, 1500, L"\"%ls\"%ls%ls%ls \"%ls\"", exe, g_chk[0] ? L" --nativo" : L"", g_chk[1] ? L" --apagar" : L"", g_chk[2] ? L" --baixar" : L"", tmp);
    const wchar_t *cwd = NULL;
    if (g_arq_gui[0]) {
        wcscpy(pasta, g_arq_gui);
        wchar_t *b = wcsrchr(pasta, L'\\');
        if (b) { *b = 0; cwd = pasta; }
    }
    SetEnvironmentVariableW(L"KAIROS_EDITOR", L"1");
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = TRUE;
    HANDLE rd, wr, in_rd, in_wr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return;
    if (!CreatePipe(&in_rd, &in_wr, &sa, 0)) { CloseHandle(rd); CloseHandle(wr); return; }
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(in_wr, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = in_rd; si.hStdOutput = wr; si.hStdError = wr;
    PROCESS_INFORMATION pi;
    BOOL ok = CreateProcessW(exe, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, cwd, &si, &pi);
    CloseHandle(wr);
    CloseHandle(in_rd);
    if (!ok) { CloseHandle(rd); CloseHandle(in_wr); MessageBoxW(g_jan, L"Nao consegui iniciar o Kairos.", L"Kairos", MB_ICONERROR); return; }
    CloseHandle(pi.hThread);
    g_proc_gui = pi.hProcess;
    g_pipe_rd = rd;
    g_in_wr = in_wr;
    gui_botoes(1);
    HANDLE th = CreateThread(NULL, 0, gui_leitor, NULL, 0, NULL);
    if (th) CloseHandle(th);
    SetFocus(g_in);
}

static void gui_enviar(void) {
    if (!g_proc_gui || !g_in_wr) return;
    wchar_t w[2048];
    GetWindowTextW(g_in, w, 2048);
    int n = 0;
    char *u = gui_para_utf8(w, &n);
    if (!u) return;
    DWORD e;
    WriteFile(g_in_wr, u, (DWORD)n, &e, NULL);
    WriteFile(g_in_wr, "\n", 1, &e, NULL);
    free(u);
    gui_anexar(w);
    gui_anexar(L"\r\n");
    SetWindowTextW(g_in, L"");
    SetFocus(g_in);
}

static int gui_dialogo(int salvar) {
    OPENFILENAMEW o;
    memset(&o, 0, sizeof o);
    wchar_t dest[MAX_PATH];
    wcscpy(dest, salvar && !g_arq_gui[0] ? L"meu.kai" : g_arq_gui);
    o.lStructSize = sizeof o; o.hwndOwner = g_jan; o.lpstrFile = dest; o.nMaxFile = MAX_PATH;
    o.lpstrFilter = L"Programas Kairos (*.kai)\0*.kai\0Todos os arquivos\0*.*\0";
    o.lpstrDefExt = L"kai";
    o.Flags = OFN_PATHMUSTEXIST | (salvar ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(salvar ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o))) return 0;
    wcscpy(g_arq_gui, dest);
    return 1;
}

static void gui_abrir(void) {
    if (!gui_dialogo(0)) return;
    HANDLE f = CreateFileW(g_arq_gui, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) { MessageBoxW(g_jan, L"Nao consegui abrir o arquivo.", L"Kairos", MB_ICONERROR); return; }
    DWORD tam = GetFileSize(f, NULL), lido = 0;
    if (tam == INVALID_FILE_SIZE || tam > (16u << 20)) { CloseHandle(f); MessageBoxW(g_jan, L"Arquivo grande demais.", L"Kairos", MB_ICONERROR); return; }
    char *b = malloc((size_t)tam + 1);
    if (!b) { CloseHandle(f); return; }
    ReadFile(f, b, tam, &lido, NULL);
    CloseHandle(f);
    char *ini = b;
    int nb = (int)lido;
    if (nb >= 3 && (unsigned char)b[0] == 0xEF && (unsigned char)b[1] == 0xBB && (unsigned char)b[2] == 0xBF) { ini += 3; nb -= 3; }
    wchar_t *w = gui_de_utf8(ini, nb);
    if (w) { SetWindowTextW(g_ed, w); free(w); }
    free(b);
    gui_titulo();
}

static void gui_salvar(void) {
    if (!g_arq_gui[0] && !gui_dialogo(1)) return;
    int len = GetWindowTextLengthW(g_ed), n = 0;
    wchar_t *w = malloc(((size_t)len + 1) * sizeof(wchar_t));
    if (!w) return;
    GetWindowTextW(g_ed, w, len + 1);
    char *u = gui_para_utf8(w, &n);
    free(w);
    if (!u) return;
    HANDLE f = CreateFileW(g_arq_gui, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) { free(u); MessageBoxW(g_jan, L"Nao consegui salvar.", L"Kairos", MB_ICONERROR); return; }
    DWORD esc;
    WriteFile(f, u, (DWORD)n, &esc, NULL);
    CloseHandle(f);
    free(u);
    gui_titulo();
}

static void gui_layout(int w, int h) {
    int topo = 84, base = 40, ed = (h - topo - base) * 55 / 100;
    if (ed < 60) ed = 60;
    MoveWindow(g_ed, 8, topo, w - 16, ed, TRUE);
    int oy = topo + ed + 6, oh = h - oy - base;
    if (oh < 40) oh = 40;
    MoveWindow(g_out, 8, oy, w - 16, oh, TRUE);
    MoveWindow(g_in, 8, h - 34, w - 16 - 96, 26, TRUE);
    MoveWindow(g_bt[5], w - 96, h - 35, 88, 28, TRUE);
}

static void gui_desenhar(const DRAWITEMSTRUCT *d) {
    int id = (int)d->CtlID;
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    int sel = (d->itemState & ODS_SELECTED) != 0, des = (d->itemState & ODS_DISABLED) != 0;
    wchar_t tx[64];
    GetWindowTextW(d->hwndItem, tx, 64);
    SelectObject(dc, g_fonte_ui);
    SetBkMode(dc, TRANSPARENT);
    if (id >= ID_CK0 && id < ID_CK0 + 3) {
        int on = g_chk[id - ID_CK0];
        HBRUSH bf = CreateSolidBrush(C_FUNDO);
        FillRect(dc, &r, bf);
        DeleteObject(bf);
        int cy = (r.top + r.bottom) / 2;
        HBRUSH fb = CreateSolidBrush(on ? C_ACENTO : C_ED);
        HPEN pen = CreatePen(PS_SOLID, 1, on ? C_ACENTO : RGB(140, 140, 140));
        HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, fb);
        Rectangle(dc, r.left + 2, cy - 9, r.left + 20, cy + 9);
        SelectObject(dc, op);
        SelectObject(dc, ob);
        DeleteObject(pen);
        DeleteObject(fb);
        if (on) {
            HPEN wp = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
            op = SelectObject(dc, wp);
            MoveToEx(dc, r.left + 6, cy, NULL);
            LineTo(dc, r.left + 10, cy + 4);
            LineTo(dc, r.left + 16, cy - 4);
            SelectObject(dc, op);
            DeleteObject(wp);
        }
        SetTextColor(dc, C_TXT);
        RECT t = {r.left + 28, r.top, r.right, r.bottom};
        DrawTextW(dc, tx, -1, &t, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        return;
    }
    HBRUSH b = CreateSolidBrush(des ? RGB(34, 34, 34) : sel ? C_BTN_SEL : C_BTN);
    HPEN pen = CreatePen(PS_SOLID, 1, C_BORDA);
    HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, b);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, 8, 8);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(pen);
    DeleteObject(b);
    SetTextColor(dc, des ? C_DES : C_TXT);
    DrawTextW(dc, tx, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
}

static void gui_barra_escura(HWND h) {
    HMODULE d = LoadLibraryW(L"dwmapi.dll");
    if (d) {
        typedef HRESULT (WINAPI *FnDwm)(HWND, DWORD, LPCVOID, DWORD);
        FnDwm f = (FnDwm)(void *)GetProcAddress(d, "DwmSetWindowAttribute");
        BOOL v = TRUE;
        if (f && FAILED(f(h, 20, &v, sizeof v))) f(h, 19, &v, sizeof v);
    }
}

static void gui_tema_escuro(HWND c) {
    HMODULE u = LoadLibraryW(L"uxtheme.dll");
    if (u) {
        typedef HRESULT (WINAPI *FnTema)(HWND, LPCWSTR, LPCWSTR);
        FnTema f = (FnTema)(void *)GetProcAddress(u, "SetWindowTheme");
        if (f) f(c, L"DarkMode_Explorer", NULL);
    }
}

static LRESULT CALLBACK gui_proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
        case WM_CREATE: {
            g_jan = h;
            static const wchar_t *nomes[6] = {L"Abrir", L"Salvar", L"Rodar (F5)", L"Parar", L"Limpar saída", L"Enviar"};
            static const wchar_t *cks[3] = {L"Nativo", L"Apagar", L"Internet"};
            HINSTANCE hi = GetModuleHandleW(NULL);
            gui_barra_escura(h);
            for (int i = 0; i < 6; i++) {
                int x = i < 5 ? 8 + i * 118 : 0;
                g_bt[i] = CreateWindowExW(0, L"BUTTON", nomes[i], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, x, 8, 112, 30, h, (HMENU)(INT_PTR)(ID_ABRIR + i), hi, NULL);
            }
            EnableWindow(g_bt[3], FALSE);
            g_rot = CreateWindowExW(0, L"STATIC", L"Permissões (só para esta execução):", WS_CHILD | WS_VISIBLE, 8, 52, 250, 22, h, NULL, hi, NULL);
            SendMessageW(g_rot, WM_SETFONT, (WPARAM)g_fonte_ui, TRUE);
            for (int i = 0; i < 3; i++) {
                g_ck[i] = CreateWindowExW(0, L"BUTTON", cks[i], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 270 + i * 110, 50, 104, 24, h, (HMENU)(INT_PTR)(ID_CK0 + i), hi, NULL);
            }
            DWORD est = WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL;
            g_ed = CreateWindowExW(0, L"EDIT", L"", est | ES_WANTRETURN, 0, 0, 10, 10, h, NULL, hi, NULL);
            g_out = CreateWindowExW(0, L"EDIT", L"", est | ES_READONLY, 0, 0, 10, 10, h, NULL, hi, NULL);
            g_in = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 0, 0, 10, 10, h, NULL, hi, NULL);
            SendMessageW(g_ed, WM_SETFONT, (WPARAM)g_fonte_mono, TRUE);
            SendMessageW(g_out, WM_SETFONT, (WPARAM)g_fonte_mono, TRUE);
            SendMessageW(g_in, WM_SETFONT, (WPARAM)g_fonte_mono, TRUE);
            SendMessageW(g_ed, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
            SendMessageW(g_out, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
            gui_tema_escuro(g_ed);
            gui_tema_escuro(g_out);
            SetWindowTextW(g_ed, L"# Escreva seu programa aqui e clique em Rodar (ou aperte F5)\r\n"
                                 L"ler nome \"Qual e o seu nome? \"\r\n"
                                 L"mostrar \"Ola, \", nome, \"!\"\r\n"
                                 L"para i de 1 ate 3\r\n"
                                 L"    mostrar \"volta \", i\r\n"
                                 L"fim\r\n");
            return 0;
        }
        case WM_SIZE: gui_layout(LOWORD(lp), HIWORD(lp)); return 0;
        case WM_GETMINMAXINFO: ((MINMAXINFO *)lp)->ptMinTrackSize.x = 600; ((MINMAXINFO *)lp)->ptMinTrackSize.y = 420; return 0;
        case WM_DRAWITEM: gui_desenhar((const DRAWITEMSTRUCT *)lp); return TRUE;
        case WM_CTLCOLOREDIT: {
            HDC dc = (HDC)wp;
            SetTextColor(dc, C_ED_TXT);
            SetBkColor(dc, C_ED);
            return (LRESULT)(INT_PTR)g_br_ed;
        }
        case WM_CTLCOLORSTATIC: {
            HDC dc = (HDC)wp;
            if ((HWND)lp == g_out) {
                SetTextColor(dc, C_OUT_TXT);
                SetBkColor(dc, C_OUT);
                return (LRESULT)(INT_PTR)g_br_out;
            }
            SetTextColor(dc, RGB(170, 170, 170));
            SetBkColor(dc, C_FUNDO);
            return (LRESULT)(INT_PTR)g_br_fundo;
        }
        case WM_COMMAND: {
            int id = LOWORD(wp);
            if (id >= ID_CK0 && id < ID_CK0 + 3) { g_chk[id - ID_CK0] ^= 1; InvalidateRect(g_ck[id - ID_CK0], NULL, TRUE); return 0; }
            switch (id) {
                case ID_ABRIR: gui_abrir(); break;
                case ID_SALVAR: gui_salvar(); break;
                case ID_RODAR: gui_rodar(); break;
                case ID_PARAR: if (g_proc_gui) TerminateProcess(g_proc_gui, 1); break;
                case ID_LIMPAR: SetWindowTextW(g_out, L""); break;
                case ID_ENVIAR: gui_enviar(); break;
            }
            return 0;
        }
        case WM_SAIDA: gui_anexar((wchar_t *)lp); free((void *)lp); return 0;
        case WM_FIM: {
            DWORD ec = 0;
            wchar_t t[80];
            if (g_proc_gui) {
                WaitForSingleObject(g_proc_gui, 3000);
                GetExitCodeProcess(g_proc_gui, &ec);
                CloseHandle(g_proc_gui);
                g_proc_gui = NULL;
            }
            if (g_pipe_rd) { CloseHandle(g_pipe_rd); g_pipe_rd = NULL; }
            if (g_in_wr) { CloseHandle(g_in_wr); g_in_wr = NULL; }
            swprintf(t, 80, L"\r\n[terminou com codigo %lu]\r\n", (unsigned long)ec);
            gui_anexar(t);
            gui_botoes(0);
            return 0;
        }
        case WM_CLOSE:
            if (g_proc_gui) TerminateProcess(g_proc_gui, 1);
            DestroyWindow(h);
            return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

static int kairos_gui(void) {
    FreeConsole();
    SetProcessDPIAware();
    g_br_fundo = CreateSolidBrush(C_FUNDO);
    g_br_ed = CreateSolidBrush(C_ED);
    g_br_out = CreateSolidBrush(C_OUT);
    g_fonte_ui = CreateFontW(-15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    g_fonte_mono = CreateFontW(-17, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    WNDCLASSW wc;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = gui_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"KairosEditor";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hbrBackground = g_br_fundo;
    if (!RegisterClassW(&wc)) return 1;
    HWND j = CreateWindowExW(0, L"KairosEditor", L"Kairos 0.7 - Editor", WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, 940, 720, NULL, NULL, wc.hInstance, NULL);
    if (!j) return 1;
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.hwnd == g_in && msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) { gui_enviar(); continue; }
        if (msg.hwnd == g_in && msg.message == WM_CHAR && msg.wParam == VK_RETURN) continue;
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F5) { gui_rodar(); continue; }
        if (msg.message == WM_KEYDOWN && msg.wParam == 'S' && (GetKeyState(VK_CONTROL) & 0x8000)) { gui_salvar(); continue; }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
#endif

#ifdef _WIN32
#ifndef STACK_SIZE_PARAM_IS_A_RESOURCE_RESERVATION
#define STACK_SIZE_PARAM_IS_A_RESOURCE_RESERVATION 0x10000
#endif
static DWORD WINAPI principal_win(LPVOID a) { principal(a); return 0; }
#endif

int main(int argc, char **argv) {
    int ai = 1;
    for (; ai < argc && argv[ai][0] == '-' && argv[ai][1] == '-'; ai++) {
        if (!strcmp(argv[ai], "--versao")) { printf("Kairos %s\n", VERSAO); return 0; }
        else if (!strcmp(argv[ai], "--ajuda")) break;
        else if (!strcmp(argv[ai], "--nativo")) g_permitir_nativo = 1;
        else if (!strcmp(argv[ai], "--apagar")) g_permitir_apagar = 1;
        else if (!strcmp(argv[ai], "--tudo")) g_permitir_nativo = g_permitir_apagar = g_permitir_baixar = 1;
        else if (!strcmp(argv[ai], "--baixar") || !strcmp(argv[ai], "--internet")) g_permitir_baixar = 1;
        else if (!strcmp(argv[ai], "--bloquear")) g_bloquear = 1;
        else if (!strcmp(argv[ai], "--testar")) g_modo_teste = 1;
        else if (!strcmp(argv[ai], "--verificar")) g_verificar = 1;
        else if (!strcmp(argv[ai], "--repl")) g_repl = 1;
        else if (!strcmp(argv[ai], "--bibliotecas")) return listar_bibliotecas();
        else if (!strcmp(argv[ai], "--instalar")) {
            if (ai + 1 >= argc) { fprintf(stderr, "Use: %s --instalar nome   (ou um endereco https://.../arquivo.kai)\n", argv[0]); return 1; }
            return instalar_biblioteca(argv[ai + 1]);
        }
        else { fprintf(stderr, "Opcao desconhecida: %s (use --nativo, --apagar, --baixar, --tudo, --bloquear, --instalar, --bibliotecas ou --versao)\n", argv[ai]); return 1; }
    }
    if (ai < argc && !strcmp(argv[ai], "-v")) { printf("Kairos %s\n", VERSAO); return 0; }
#ifdef _WIN32
    if (argc == 1) return kairos_gui();
#endif
#ifndef _WIN32
    if (!g_repl && argc == 1 && isatty(0)) g_repl = 1;     /* 'kairos' sozinho, no terminal, abre o REPL */
#endif
    if (g_repl) { g_prog_i = argc - 1; g_argc = argc; g_argv = argv; }
    if (!g_repl && (ai >= argc || !strcmp(argv[ai], "--ajuda") || !strcmp(argv[ai], "-h"))) {
        printf("Kairos %s - linguagem de script em portugues\nUso: %s [--nativo] [--apagar] [--baixar] [--tudo] programa.kai\n     %s --instalar nome | --bibliotecas\n", VERSAO, argv[0], argv[0]);
        return ai >= argc && argc < 2 ? 1 : 0;
    }
    if (!g_repl) { g_prog = argv[ai]; g_prog_i = ai; }
    if (getenv("KAIROS_EDITOR")) setvbuf(stdout, NULL, _IONBF, 0);
    if (g_permitir_nativo || g_permitir_apagar || g_permitir_baixar)
        fprintf(stderr, "[Kairos] Modo liberado:%s%s%s. Rode so programas em que voce confia.\n", g_permitir_nativo ? " nativo" : "", g_permitir_apagar ? " apagar" : "", g_permitir_baixar ? " internet" : "");
    g_argc = argc; g_argv = argv;
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    size_t tamanhos[] = {256UL << 20, 64UL << 20, 16UL << 20};
    for (int i = 0; i < 3; i++) {
        HANDLE th = CreateThread(NULL, tamanhos[i], principal_win, NULL, STACK_SIZE_PARAM_IS_A_RESOURCE_RESERVATION, NULL);
        if (th) { WaitForSingleObject(th, INFINITE); CloseHandle(th); return g_codigo_saida; }
    }
    principal(NULL);
#else
    /* roda numa thread com pilha grande, para a recursao nao estourar a memoria */
    size_t tamanhos[] = {256UL << 20, 64UL << 20, 16UL << 20};
    for (int i = 0; i < 3; i++) {
        pthread_attr_t at;
        pthread_t th;
        pthread_attr_init(&at);
        if (pthread_attr_setstacksize(&at, tamanhos[i]) == 0 && pthread_create(&th, &at, principal, NULL) == 0) {
            pthread_join(th, NULL);
            return g_codigo_saida;
        }
    }
    principal(NULL);
#endif
    return g_codigo_saida;
}
