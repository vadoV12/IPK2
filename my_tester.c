#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>
#include <errno.h>

#define COLOR_RED     "\x1b[31m"
#define COLOR_GREEN   "\x1b[32m"
#define COLOR_YELLOW  "\x1b[33m"
#define COLOR_RESET   "\x1b[0m"

static int passed = 0;
static int failed = 0;

/* --- Pomocné funkcie --- */

void generate_random_file(const char *filename, size_t size) {
    FILE *f = fopen(filename, "wb");
    if (!f) exit(1);
    for (size_t i = 0; i < size; i++) fputc(rand() % 256, f);
    fclose(f);
}

int compare_files(const char *f1, const char *f2) {
    FILE *fp1 = fopen(f1, "rb");
    FILE *fp2 = fopen(f2, "rb");
    if (!fp1 || !fp2) { if (fp1) fclose(fp1); if (fp2) fclose(fp2); return 0; }
    int ch1, ch2;
    do {
        ch1 = fgetc(fp1); ch2 = fgetc(fp2);
        if (ch1 != ch2) { fclose(fp1); fclose(fp2); return 0; }
    } while (ch1 != EOF && ch2 != EOF);
    fclose(fp1); fclose(fp2);
    return ch1 == ch2;
}

void netem_set(const char *args) {
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "tc qdisc replace dev lo root netem %s 2>/dev/null", args);
    system(cmd);
}

void netem_clear(void) {
    system("tc qdisc del dev lo root 2>/dev/null");
}

/* --- Parser testy --- */

typedef struct {
    char *name;
    char **argv;
    int expected_exit;
} ParserTest;

void run_parser_test(ParserTest pt) {
    printf("Parser Test: %-40s ", pt.name);
    fflush(stdout);

    pid_t pid = fork();
    if (pid == 0) {
        FILE *devnull = fopen("/dev/null", "w");
        dup2(fileno(devnull), STDERR_FILENO);
        dup2(fileno(devnull), STDOUT_FILENO);
        execv("./ipk-rdt", pt.argv);
        exit(127);
    }

    int status;
    waitpid(pid, &status, 0);
    int exit_code = WEXITSTATUS(status);

    if (pt.expected_exit != 0) {
        if (exit_code != 0 && exit_code != 127) {
            printf("[%sPASS%s]\n", COLOR_GREEN, COLOR_RESET);
            passed++;
        } else {
            printf("[%sFAIL%s] (vrátil %d, očakávaný nenulový)\n", COLOR_RED, COLOR_RESET, exit_code);
            failed++;
        }
    } else {
        if (exit_code == 0) {
            printf("[%sPASS%s]\n", COLOR_GREEN, COLOR_RESET);
            passed++;
        } else {
            printf("[%sFAIL%s] (vrátil %d, očakávaný 0)\n", COLOR_RED, COLOR_RESET, exit_code);
            failed++;
        }
    }
}

/* --- Prenosové testy --- */

void run_transfer_test(const char *name, size_t size, int timeout_s) {
    printf("Transfer Test: %-38s ", name);
    fflush(stdout);

    generate_random_file("test_in.bin", size);
    remove("test_out.bin");

    int port = 15000 + (rand() % 5000);
    char p_str[10];
    char w_str[10];
    snprintf(p_str, sizeof(p_str), "%d", port);
    snprintf(w_str, sizeof(w_str), "%d", timeout_s);

    pid_t s_pid = fork();
    if (s_pid == 0) {
        execl("./ipk-rdt", "./ipk-rdt", "-s", "-p", p_str,
              "-o", "test_out.bin", "-w", w_str, NULL);
        exit(1);
    }
    usleep(200000);

    pid_t c_pid = fork();
    if (c_pid == 0) {
        execl("./ipk-rdt", "./ipk-rdt", "-c", "-a", "127.0.0.1",
              "-p", p_str, "-i", "test_in.bin", "-w", w_str, NULL);
        exit(1);
    }

    int c_status;
    waitpid(c_pid, &c_status, 0);
    usleep(300000);
    kill(s_pid, SIGTERM);
    waitpid(s_pid, NULL, 0);

    int c_exit = WEXITSTATUS(c_status);
    if (c_exit == 0 && compare_files("test_in.bin", "test_out.bin")) {
        printf("[%sPASS%s]\n", COLOR_GREEN, COLOR_RESET);
        passed++;
    } else {
        printf("[%sFAIL%s] (client exit=%d, zhoda=%d)\n",
               COLOR_RED, COLOR_RESET, c_exit,
               compare_files("test_in.bin", "test_out.bin"));
        failed++;
    }
}

/* Prenosový test s netem parametrami (vyžaduje root) */
void run_network_test(const char *name, size_t size, const char *netem_args, int timeout_s) {
    printf("Network Test: %-39s ", name);
    fflush(stdout);

    if (geteuid() != 0) {
        printf("[%sSKIP%s] (vyžaduje root pre tc netem)\n", COLOR_YELLOW, COLOR_RESET);
        return;
    }

    generate_random_file("test_in.bin", size);
    remove("test_out.bin");

    netem_set(netem_args);

    int port = 20000 + (rand() % 5000);
    char p_str[10];
    char w_str[10];
    snprintf(p_str, sizeof(p_str), "%d", port);
    snprintf(w_str, sizeof(w_str), "%d", timeout_s);

    pid_t s_pid = fork();
    if (s_pid == 0) {
        execl("./ipk-rdt", "./ipk-rdt", "-s", "-p", p_str,
              "-o", "test_out.bin", "-w", w_str, NULL);
        exit(1);
    }
    usleep(300000);

    pid_t c_pid = fork();
    if (c_pid == 0) {
        execl("./ipk-rdt", "./ipk-rdt", "-c", "-a", "127.0.0.1",
              "-p", p_str, "-i", "test_in.bin", "-w", w_str, NULL);
        exit(1);
    }

    int c_status;
    waitpid(c_pid, &c_status, 0);
    usleep(500000);
    kill(s_pid, SIGTERM);
    waitpid(s_pid, NULL, 0);

    netem_clear();

    int c_exit = WEXITSTATUS(c_status);
    if (c_exit == 0 && compare_files("test_in.bin", "test_out.bin")) {
        printf("[%sPASS%s]\n", COLOR_GREEN, COLOR_RESET);
        passed++;
    } else {
        printf("[%sFAIL%s] (client exit=%d)\n", COLOR_RED, COLOR_RESET, c_exit);
        failed++;
    }
}

/* --- Stdin/stdout test --- */

void run_stdin_stdout_test(void) {
    printf("Transfer Test: %-38s ", "stdin -> stdout");
    fflush(stdout);

    int port = 25000 + (rand() % 5000);
    char p_str[10];
    snprintf(p_str, sizeof(p_str), "%d", port);

    /* Server zapisuje stdout do súboru cez shell */
    pid_t s_pid = fork();
    if (s_pid == 0) {
        FILE *out = fopen("test_stdout.bin", "wb");
        dup2(fileno(out), STDOUT_FILENO);
        execl("./ipk-rdt", "./ipk-rdt", "-s", "-p", p_str, "-w", "3", NULL);
        exit(1);
    }
    usleep(200000);

    const char *msg = "Hello IPK RDT Test";
    FILE *tmp = fopen("test_stdin.bin", "w");
    fprintf(tmp, "%s", msg);
    fclose(tmp);

    pid_t c_pid = fork();
    if (c_pid == 0) {
        FILE *in = fopen("test_stdin.bin", "r");
        dup2(fileno(in), STDIN_FILENO);
        execl("./ipk-rdt", "./ipk-rdt", "-c", "-a", "127.0.0.1",
              "-p", p_str, "-w", "3", NULL);
        exit(1);
    }

    waitpid(c_pid, NULL, 0);
    usleep(300000);
    kill(s_pid, SIGTERM);
    waitpid(s_pid, NULL, 0);

    if (compare_files("test_stdin.bin", "test_stdout.bin")) {
        printf("[%sPASS%s]\n", COLOR_GREEN, COLOR_RESET);
        passed++;
    } else {
        printf("[%sFAIL%s]\n", COLOR_RED, COLOR_RESET);
        failed++;
    }

    remove("test_stdin.bin");
    remove("test_stdout.bin");
}

/* --- main --- */

int main(void) {
    srand((unsigned)time(NULL));

    printf("╔══════════════════════════════════════════════════════╗\n");
    printf("║          IPK-RDT Automated Test Suite               ║\n");
    printf("╚══════════════════════════════════════════════════════╝\n\n");

    /* ── SEKCIA 1: Parser ── */
    printf("=== SEKCIA 1: PARSER TESTY ===\n");

    char *p1[] = {"./ipk-rdt", "-x", "wrong", NULL};
    run_parser_test((ParserTest){"Neznámy prepínač -x", p1, 1});

    char *p2[] = {"./ipk-rdt", "-s", "-c", "-p", "9000", NULL};
    run_parser_test((ParserTest){"Kombinácia -s a -c", p2, 1});

    char *p3[] = {"./ipk-rdt", "-s", NULL};
    run_parser_test((ParserTest){"Chýbajúci port (server)", p3, 1});

    char *p4[] = {"./ipk-rdt", "-c", "-a", "127.0.0.1", NULL};
    run_parser_test((ParserTest){"Chýbajúci port (klient)", p4, 1});

    char *p5[] = {"./ipk-rdt", "-c", "-p", "9000", NULL};
    run_parser_test((ParserTest){"Chýbajúca adresa (klient)", p5, 1});

    char *p6[] = {"./ipk-rdt", "--help", NULL};
    run_parser_test((ParserTest){"--help vracia exit 0", p6, 0});

    /* ── SEKCIA 2: Prenos (čistý kanál) ── */
    printf("\n=== SEKCIA 2: PRENOSOVÉ TESTY (čistý kanál) ===\n");

    run_transfer_test("Prázdny súbor (0 B)", 0, 3);
    run_transfer_test("Jeden byte (1 B)", 1, 3);
    run_transfer_test("Malý súbor (10 KB)", 10000, 3);
    run_transfer_test("Stredný súbor (50 KB)", 50000, 3);
    run_transfer_test("Veľký súbor (200 KB)", 200000, 5);
    run_transfer_test("Binárne dáta (50 KB)", 50000, 3);
    run_stdin_stdout_test();

    /* ── SEKCIA 3: Sieťové podmienky (vyžaduje root) ── */
    printf("\n=== SEKCIA 3: SIEŤOVÉ TESTY (tc netem, vyžaduje root) ===\n");

    run_network_test("Strata paketov 5%",  80000, "loss 5%",               10);
    run_network_test("Strata paketov 15%", 80000, "loss 15%",              15);
    run_network_test("Strata paketov 30%", 50000, "loss 30%",              20);
    run_network_test("Duplikácia 15%",     80000, "duplicate 15%",         10);
    run_network_test("Preusporiadanie 20%",80000, "delay 80ms reorder 20%",15);
    run_network_test("Jitter ±50ms",       80000, "delay 20ms 50ms",       15);
    run_network_test("Pevné oneskorenie 100ms", 50000, "delay 100ms",      10);
    run_network_test("Kombinácia: loss=10% dup=8% delay=10ms",
                     60000, "loss 10% duplicate 8% delay 10ms",            20);

    /* ── Súhrn ── */
    printf("\n══════════════════════════════════════════════════════\n");
    printf("  Výsledky: %s%d PASSED%s  |  %s%d FAILED%s  |  Celkom: %d\n",
           COLOR_GREEN, passed, COLOR_RESET,
           COLOR_RED,   failed, COLOR_RESET,
           passed + failed);
    printf("══════════════════════════════════════════════════════\n");

    /* Cleanup */
    remove("test_in.bin");
    remove("test_out.bin");

    return (failed > 0) ? 1 : 0;
}