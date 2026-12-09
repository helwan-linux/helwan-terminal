#include <gtk/gtk.h>
#include <stdio.h>
#include <string.h>
#include "terminal_window.h"

int helwan_exit_status = 0;

static void print_usage(void) {
    g_print("Helwan Terminal %s\n\n"
            "Usage: helwan-terminal [OPTIONS] [-e COMMAND [ARGS...]]\n\n"
            "  -e, -x, --command CMD...   Run COMMAND instead of the shell (rest of line)\n"
            "      --command=STRING       Run STRING (parsed like a shell would)\n"
            "  -w, --working-directory D  Start in directory D\n"
            "  -t, -T, --title TITLE      Fixed window title\n"
            "  -H, --hold                 Keep the tab open after the command exits\n"
            "  -v, --version              Show version\n"
            "  -h, --help                 Show this help\n", HELWAN_VERSION);
}

// يتوافق مع xterm / gnome-terminal / x-terminal-emulator
static gchar **command_from_rest(int argc, char **argv, int start) {
    int n = argc - start;
    if (n <= 0) return NULL;
    if (n == 1 && strpbrk(argv[start], " \t") != NULL) {
        gchar **parsed = NULL;
        if (g_shell_parse_argv(argv[start], NULL, &parsed, NULL)) return parsed;
    }
    gchar **v = g_new0(gchar *, n + 1);
    for (int i = 0; i < n; i++) v[i] = g_strdup(argv[start + i]);
    return v;
}

// returns -1 للمتابعة، أو exit code
static int parse_args(int argc, char **argv, HelwanOptions *o) {
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-e") || !strcmp(a, "-x") || !strcmp(a, "--command") || !strcmp(a, "--")) {
            o->command = command_from_rest(argc, argv, i + 1);
            break;
        } else if (g_str_has_prefix(a, "--command=")) {
            g_shell_parse_argv(a + 10, NULL, &o->command, NULL);
        } else if (!strcmp(a, "-H") || !strcmp(a, "--hold")) {
            o->hold = TRUE;
        } else if (g_str_has_prefix(a, "--working-directory=")) {
            g_free(o->workdir); o->workdir = g_strdup(a + 20);
        } else if ((!strcmp(a, "-w") || !strcmp(a, "--working-directory") || !strcmp(a, "--workdir")) && i + 1 < argc) {
            g_free(o->workdir); o->workdir = g_strdup(argv[++i]);
        } else if (g_str_has_prefix(a, "--title=")) {
            g_free(o->title); o->title = g_strdup(a + 8);
        } else if ((!strcmp(a, "-t") || !strcmp(a, "-T") || !strcmp(a, "--title")) && i + 1 < argc) {
            g_free(o->title); o->title = g_strdup(argv[++i]);
        } else if (!strcmp(a, "-v") || !strcmp(a, "--version")) {
            g_print("Helwan Terminal %s\n", HELWAN_VERSION);
            return 0;
        } else if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
            print_usage();
            return 0;
        } else if (a[0] == '-' && (!strcmp(a, "-name") || !strcmp(a, "--name") || !strcmp(a, "--class") ||
                                   !strcmp(a, "--role") || !strcmp(a, "-geometry") || !strcmp(a, "--geometry")) && i + 1 < argc) {
            i++;  // خيارات معروفة من تيرمنالات أخرى: نتجاهلها بهدوء
        } else if (g_str_has_prefix(a, "--gtk-") || g_str_has_prefix(a, "--g-") ||
                   g_str_has_prefix(a, "--display") || g_str_has_prefix(a, "--sm-")) {
            // خيارات GTK العامة: يعالجها gtk_init
        } else if (a[0] == '-') {
            g_printerr("helwan-terminal: ignoring unknown option '%s'\n", a);
        }
    }
    return -1;
}

int main(int argc, char *argv[]) {
    g_set_prgname("helwan-terminal");
    g_set_application_name("Helwan Terminal");

    HelwanOptions opts = { NULL, NULL, FALSE, NULL };
    int rc = parse_args(argc, argv, &opts);
    if (rc >= 0) return rc;

    gtk_init(&argc, &argv);

    GtkWidget *window = create_terminal_window(&opts);
    gtk_widget_show_all(window);
    gtk_main();

    return helwan_exit_status;
}
