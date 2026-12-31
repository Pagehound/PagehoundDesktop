// Drive only our own GTK widgets on a private Xvfb display.
#include <gtk/gtk.h>
#include <stdint.h>
#include <string.h>

int32_t ph_pick_folder(char *, size_t);
int32_t ph_save_as(const char *, size_t, char *, size_t);

static const char suggestion[] = "A short novel.epub";
static gboolean folder, accept, requested, clicked;
static char *directory, *expected;

static gboolean respond(gpointer unused) {
    (void)unused;
    GList *windows = gtk_window_list_toplevels();
    GtkWidget *dialog = NULL;
    for (GList *item = windows; item; item = item->next) {
        if (!GTK_IS_FILE_CHOOSER_DIALOG(item->data) || !gtk_widget_get_mapped(item->data)) continue;
        g_assert_null(dialog);
        dialog = item->data;
    }
    g_list_free(windows);
    if (!dialog) return G_SOURCE_CONTINUE;

    GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
    g_assert_cmpstr(gtk_window_get_title(GTK_WINDOW(dialog)), ==, folder ? "Choose a folder" : "Save a copy");
    g_assert_cmpint(gtk_file_chooser_get_action(chooser), ==,
                    folder ? GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER : GTK_FILE_CHOOSER_ACTION_SAVE);
    g_assert_false(gtk_file_chooser_get_select_multiple(chooser));
    if (!requested) {
        requested = TRUE;
        g_assert_true(gtk_file_chooser_set_current_folder(chooser, directory));
        return G_SOURCE_CONTINUE;
    }
    g_autofree char *current = gtk_file_chooser_get_current_folder(chooser);
    if (g_strcmp0(current, directory)) return G_SOURCE_CONTINUE;
    if (!folder) {
        g_autofree char *name = gtk_file_chooser_get_current_name(chooser);
        g_assert_cmpstr(name, ==, suggestion);
    }
    g_autofree char *selection = gtk_file_chooser_get_filename(chooser);
    if (g_strcmp0(selection, expected)) return G_SOURCE_CONTINUE;
    GtkWidget *button = gtk_dialog_get_widget_for_response(GTK_DIALOG(dialog),
        accept ? GTK_RESPONSE_ACCEPT : GTK_RESPONSE_CANCEL);
    g_assert_true(GTK_IS_BUTTON(button));
    if (!gtk_widget_is_sensitive(button) || !gtk_widget_get_mapped(button)) return G_SOURCE_CONTINUE;
    clicked = TRUE;
    gtk_button_clicked(GTK_BUTTON(button));
    return G_SOURCE_REMOVE;
}

int main(int argc, char **argv) {
    g_assert_cmpint(argc, ==, 3);
    folder = !strcmp(argv[1], "folder");
    accept = !strcmp(argv[2], "accept");
    g_assert_true(folder || !strcmp(argv[1], "save"));
    g_assert_true(accept || !strcmp(argv[2], "cancel"));
    g_autofree char *root = g_get_current_dir();
    directory = g_build_filename(root, "Shelf 1", NULL);
    expected = folder ? g_strdup(directory) : g_build_filename(directory, suggestion, NULL);
    g_assert_true(gtk_init_check(NULL, NULL));
    char out[8192];
    memset(out, 0x5a, sizeof out);
    g_timeout_add(100, respond, NULL);
    int32_t count = folder ? ph_pick_folder(out, sizeof out) :
        ph_save_as(suggestion, strlen(suggestion), out, sizeof out);
    g_assert_true(clicked);
    size_t bytes = accept ? strlen(expected) + 1 : 0;
    g_assert_cmpint(count, ==, bytes);
    g_assert_cmpuint(bytes, <, sizeof out);
    g_assert_cmpmem(out, bytes, expected, bytes);
    for (size_t i = bytes; i < sizeof out; i++) g_assert_cmpint(out[i], ==, 0x5a);
    g_free(expected);
    g_free(directory);
    return 0;
}
