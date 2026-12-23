/* Thunar 右键菜单里自己的动作，用得上的时候才出现。
 *
 * ~/.config/Thunar/actions/ 里每个可执行文件是一项，按文件名排序，文件名就是菜单里的字，
 * 开头的“数字-”只用来排序，不显示。什么时候出现，写在文件开头的注释里，都可以不写：
 *
 *   # Show-On: background folder    在空白处、在文件夹上；不写就只在空白处
 *   # Clipboard: image/             剪贴板里有这一类内容，写类型的开头
 *   # Needs: code                   装了这个程序
 *
 * 在空白处运行时，参数是当前文件夹，工作目录也是它；在文件夹上运行时，参数是选中的每个文件夹。 */

#include <string.h>
#include <thunarx/thunarx.h>

typedef struct { GObject parent; } SmartActions;
typedef struct { GObjectClass parent; } SmartActionsClass;

typedef struct { gchar *cwd, **argv; } Action;

static void menu_provider_init (ThunarxMenuProviderIface *iface);

THUNARX_DEFINE_TYPE_WITH_CODE (SmartActions, smart_actions, G_TYPE_OBJECT,
                               THUNARX_IMPLEMENT_INTERFACE (THUNARX_TYPE_MENU_PROVIDER, menu_provider_init))

/* 剪贴板里现在有哪些类型。内容变了才问一次，只问类型，不读内容。 */
static gchar **offered = NULL;

static void
targets_received (GtkClipboard *clipboard, GdkAtom *atoms, gint n_atoms, gpointer data)
{
  g_strfreev (offered);
  offered = g_new0 (gchar *, MAX (n_atoms, 0) + 1);
  for (gint n = 0; n < n_atoms; n++)
    offered[n] = gdk_atom_name (atoms[n]);
}

static void
clipboard_changed (GtkClipboard *clipboard)
{
  gtk_clipboard_request_targets (clipboard, targets_received, NULL);
}

static gboolean
is_offered (const gchar *type)
{
  for (gchar **lp = offered; lp != NULL && *lp != NULL; lp++)
    if (g_str_has_prefix (*lp, type))
      return TRUE;
  return FALSE;
}

/* 文件开头 "# <key>: a b" 里的 {a, b}；没有这一行就是 NULL。 */
static gchar **
header (const gchar *head, const gchar *key)
{
  gchar       *start = g_strconcat ("\n# ", key, ":", NULL), *line;
  const gchar *found = strstr (head, start);
  gchar      **words = NULL;

  if (found != NULL)
    {
      found += strlen (start);
      line = g_strndup (found, strcspn (found, "\n"));
      words = g_strsplit_set (g_strstrip (line), " ", 0);
      g_free (line);
    }
  g_free (start);
  return words;
}

static gboolean
is_useful (const gchar *script, const gchar *place)
{
  gchar     head[1024] = "";
  gchar   **words, *program;
  gboolean  useful;
  FILE     *file = fopen (script, "r");

  if (file == NULL)
    return FALSE;
  head[fread (head, 1, sizeof (head) - 1, file)] = '\0';
  fclose (file);

  words = header (head, "Show-On");
  useful = words != NULL ? g_strv_contains ((const gchar *const *) words, place) : g_str_equal (place, "background");
  g_strfreev (words);

  words = header (head, "Clipboard");
  for (gchar **lp = words; useful && lp != NULL && (useful = *lp != NULL) && !is_offered (*lp); lp++) {}
  g_strfreev (words);

  words = header (head, "Needs");
  for (gchar **lp = words; useful && lp != NULL && *lp != NULL; lp++)
    {
      program = g_find_program_in_path (*lp);
      useful = program != NULL;
      g_free (program);
    }
  g_strfreev (words);
  return useful;
}

static void
action_free (gpointer data, GClosure *closure)
{
  Action *action = data;

  g_free (action->cwd);
  g_strfreev (action->argv);
  g_free (action);
}

static void
action_run (ThunarxMenuItem *item, Action *action)
{
  GError *error = NULL;

  if (!g_spawn_async (action->cwd, action->argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, &error))
    {
      g_warning ("%s", error->message);
      g_error_free (error);
    }
}

/* paths：交给脚本的每一个路径，归这个函数释放。 */
static GList *
menu_items (const gchar *place, gchar *cwd, GPtrArray *paths)
{
  gchar *scripts = g_build_filename (g_get_user_config_dir (), "Thunar", "actions", NULL);
  GDir  *dir = g_dir_open (scripts, 0, NULL);
  GList *names = NULL, *items = NULL;

  for (const gchar *name; dir != NULL && (name = g_dir_read_name (dir)) != NULL;)
    names = g_list_prepend (names, g_strdup (name));
  names = g_list_sort (names, (GCompareFunc) g_utf8_collate);

  for (GList *lp = names; lp != NULL; lp = lp->next)
    {
      gchar *script = g_build_filename (scripts, lp->data, NULL);

      if (g_file_test (script, G_FILE_TEST_IS_REGULAR) && g_file_test (script, G_FILE_TEST_IS_EXECUTABLE)
          && is_useful (script, place))
        {
          const gchar     *label = lp->data;
          gchar           *id = g_strconcat ("SmartActions::", label, NULL);
          Action          *action = g_new (Action, 1);
          ThunarxMenuItem *item;

          label += strspn (label, "0123456789");
          label = (*label == '-' && label != (gchar *) lp->data) ? label + 1 : lp->data;

          action->cwd = g_strdup (cwd);
          action->argv = g_new0 (gchar *, paths->len + 2);
          action->argv[0] = g_strdup (script);
          for (guint n = 0; n < paths->len; n++)
            action->argv[n + 1] = g_strdup (paths->pdata[n]);

          item = thunarx_menu_item_new (id, label, NULL, NULL);
          g_signal_connect_data (item, "activate", G_CALLBACK (action_run), action, action_free, 0);
          items = g_list_append (items, item);
          g_free (id);
        }
      g_free (script);
    }

  g_list_free_full (names, g_free);
  if (dir != NULL)
    g_dir_close (dir);
  g_free (scripts);
  g_free (cwd);
  g_ptr_array_unref (paths);
  return items;
}

static gchar *
file_path (ThunarxFileInfo *file)
{
  GFile *location = thunarx_file_info_get_location (file);
  gchar *path = g_file_get_path (location);

  g_object_unref (location);
  return path;
}

static GList *
folder_menu_items (ThunarxMenuProvider *provider, GtkWidget *window, ThunarxFileInfo *folder)
{
  GPtrArray *paths = g_ptr_array_new_with_free_func (g_free);
  gchar     *path = file_path (folder);

  if (path == NULL) /* 不在本机上，比如回收站 */
    {
      g_ptr_array_unref (paths);
      return NULL;
    }
  g_ptr_array_add (paths, path);
  return menu_items ("background", g_strdup (path), paths);
}

static GList *
file_menu_items (ThunarxMenuProvider *provider, GtkWidget *window, GList *files)
{
  GPtrArray *paths = g_ptr_array_new_with_free_func (g_free);

  for (GList *lp = files; lp != NULL; lp = lp->next)
    {
      gchar *path = thunarx_file_info_is_directory (lp->data) ? file_path (lp->data) : NULL;

      if (path == NULL)
        {
          g_ptr_array_unref (paths);
          return NULL;
        }
      g_ptr_array_add (paths, path);
    }
  if (paths->len == 0)
    {
      g_ptr_array_unref (paths);
      return NULL;
    }
  return menu_items ("folder", g_path_get_dirname (paths->pdata[0]), paths);
}

static void
menu_provider_init (ThunarxMenuProviderIface *iface)
{
  iface->get_folder_menu_items = folder_menu_items;
  iface->get_file_menu_items = file_menu_items;
}

static void smart_actions_class_init (SmartActionsClass *klass) {}
static void smart_actions_init (SmartActions *self) {}

/* Thunar 认的三个入口。 */
G_MODULE_EXPORT void
thunar_extension_initialize (ThunarxProviderPlugin *plugin)
{
  const gchar  *mismatch = thunarx_check_version (THUNARX_MAJOR_VERSION, THUNARX_MINOR_VERSION, THUNARX_MICRO_VERSION);
  static gulong watching = 0;

  if (mismatch != NULL)
    {
      g_warning ("Version mismatch: %s", mismatch);
      return;
    }
  smart_actions_register_type (plugin);

  /* 剪贴板会叫到这里的函数，所以装进来以后不再卸下。 */
  thunarx_provider_plugin_set_resident (plugin, TRUE);
  if (watching == 0)
    {
      GtkClipboard *clipboard = gtk_clipboard_get (GDK_SELECTION_CLIPBOARD);

      watching = g_signal_connect (clipboard, "owner-change", G_CALLBACK (clipboard_changed), NULL);
      clipboard_changed (clipboard);
    }
}

G_MODULE_EXPORT void
thunar_extension_shutdown (void) {}

G_MODULE_EXPORT void
thunar_extension_list_types (const GType **types, gint *n_types)
{
  static GType list[1];

  list[0] = smart_actions_type;
  *types = list;
  *n_types = list[0] != G_TYPE_INVALID ? 1 : 0;
}
