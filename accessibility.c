// SPDX-License-Identifier: AGPL-3.0-only
#include <stdint.h>
#include <stddef.h>

// Blood ui.engine.A11yNode ABI. Only labels cross the adapter boundary.
typedef struct {
    uint64_t id, parent;
    float x, y, w, h;
    uint32_t label_at, label_len, value_at, value_len, pos, total;
    uint8_t role, flags;
    uint16_t reserved;
    uint32_t pad;
} Sem;
_Static_assert(sizeof(Sem) == 64, "semantic node ABI");

#ifndef __linux__
uint64_t ph_access_generation(void) { return 0; }
void ph_access_publish(uint64_t epoch, const Sem *nodes, size_t count,
    const uint8_t *labels, size_t len, uint64_t focus, uint64_t active,
    float x, float y, float w, float h, float scale) {}
#else
#include <gio/gio.h>
#include <at-spi-2.0/atspi/atspi-constants.h>
#include <math.h>
#include <string.h>

// Linux support for read-only AT-SPI clients. All D-Bus objects, replies,
// and signals live on one private GLib context. Never run GTK's context on
// this thread, and never wait for a service in the window loop.
#define BASE "/org/a11y/atspi/accessible/"
#define ROOT BASE "root"
#define FRAME BASE "window"
#define BUS "org.a11y.Bus"
#define SERVICE "/org/a11y/bus"
#define STATUS "org.a11y.Status"
#define PROPS "org.freedesktop.DBus.Properties"
#define ACCESS ATSPI_DBUS_INTERFACE_ACCESSIBLE
#define APP ATSPI_DBUS_INTERFACE_APPLICATION
#define COMPONENT ATSPI_DBUS_INTERFACE_COMPONENT
#define CACHE ATSPI_DBUS_INTERFACE_CACHE
#define CACHE_PATH "/org/a11y/atspi/cache"
#define ITEM "((so)(so)(so)iiassusau)"
#define EVENT ATSPI_DBUS_INTERFACE_EVENT_OBJECT
#define WINDOW "org.a11y.atspi.Event.Window"
#define REGISTRY ATSPI_DBUS_NAME_REGISTRY
#define ROLE(x, name) { ATSPI_ROLE_##x, name }
static const struct { unsigned role; const char *name; } roles[] = {
    ROLE(PANEL,"panel"), ROLE(TABLE,"table"), ROLE(SCROLL_PANE,"scroll pane"),
    ROLE(LIST,"list"), ROLE(LIST_ITEM,"list item"), ROLE(HEADING,"heading"),
    ROLE(LABEL,"label"), ROLE(PUSH_BUTTON,"push button"), ROLE(ENTRY,"entry"),
    ROLE(CHECK_BOX,"check box"), ROLE(DIALOG,"dialog"), ROLE(EMBEDDED,"embedded"),
    ROLE(RADIO_BUTTON,"radio button"), ROLE(IMAGE,"image"), ROLE(PASSWORD_TEXT,"password text")
};

#define IN(t) "<arg type='" t "' direction='in'/>"
#define OUT(t) "<arg type='" t "' direction='out'/>"
#define METHOD(n, args) "<method name='" #n "'>" args "</method>"
#define PROP(n, t) "<property name='" #n "' type='" t "' access='read'/>"
#define IFACE(i) "<interface name='" i "'>"
static const char xml[] = "<node>" IFACE(ACCESS)
    PROP(Name,"s") PROP(Description,"s") PROP(Parent,"(so)") PROP(ChildCount,"i")
    PROP(Locale,"s") PROP(AccessibleId,"s") PROP(version,"u")
    METHOD(GetIndexInParent,OUT("i")) METHOD(GetChildAtIndex,IN("i") OUT("(so)"))
    METHOD(GetChildren,OUT("a(so)")) METHOD(GetApplication,OUT("(so)"))
    METHOD(GetRole,OUT("u")) METHOD(GetRoleName,OUT("s")) METHOD(GetLocalizedRoleName,OUT("s"))
    METHOD(GetState,OUT("au")) METHOD(GetAttributes,OUT("a{ss}"))
    METHOD(GetRelationSet,OUT("a(ua(so))")) METHOD(GetInterfaces,OUT("as"))
    "</interface>" IFACE(APP)
    "<property name='Id' type='i' access='readwrite'/>"
    PROP(ToolkitName,"s") PROP(Version,"s") PROP(AtspiVersion,"s")
    PROP(ToolkitVersion,"s") PROP(InterfaceVersion,"u")
    METHOD(GetLocale,IN("u") OUT("s")) METHOD(GetApplicationBusAddress,OUT("s"))
    "</interface>" IFACE(COMPONENT)
    PROP(version,"u")
    METHOD(GetExtents,IN("u") OUT("(iiii)")) METHOD(GetPosition,IN("u") OUT("i") OUT("i"))
    METHOD(GetSize,OUT("i") OUT("i")) METHOD(GetLayer,OUT("u"))
    METHOD(GetMDIZOrder,OUT("n")) METHOD(GetAlpha,OUT("d"))
    METHOD(Contains,IN("i") IN("i") IN("u") OUT("b"))
    METHOD(GetAccessibleAtPoint,IN("i") IN("i") IN("u") OUT("(so)"))
    METHOD(GrabFocus,OUT("b")) METHOD(SetPosition,IN("i") IN("i") IN("u") OUT("b"))
    METHOD(SetSize,IN("i") IN("i") OUT("b"))
    METHOD(SetExtents,IN("i") IN("i") IN("i") IN("i") IN("u") OUT("b"))
    METHOD(ScrollTo,IN("u") OUT("b")) METHOD(ScrollToPoint,IN("u") IN("i") IN("i") OUT("b"))
    "</interface>" IFACE(CACHE)
    PROP(version,"u")
    METHOD(GetItems,OUT("a" ITEM))
    "</interface></node>";

typedef struct {
    uint64_t epoch, focus;
    int active;
    float x, y, w, h, scale;
    size_t count;
    char *labels;
    Sem nodes[];
} Snapshot;
typedef struct Node {
    char *path, *name;
    const char *role_name;
    uint64_t states;
    guint role, index;
    float x, y, w, h;
    struct Node *parent;
    GPtrArray *children;
    guint accessible, secondary;
} Node;
typedef struct {
    GHashTable *by_path;
    GPtrArray *nodes;
    int x, y;
} Tree;

static GMutex lock;
static GMainContext *context;
static Snapshot *pending;
static uint64_t enabled;

// Worker-only state. Never publish a tree on the session bus.
static GDBusConnection *session, *bus;
static GDBusNodeInfo *schema;
static GVariant *desktop;
static int app_id;
static guint cache_id, owner_subscription;
static gboolean wanted, retry_status;
static Tree tree;

static void free_node(gpointer data) {
    Node *n = data;
    g_ptr_array_unref(n->children);
    g_free(n->path);
    g_free(n->name);
    g_free(n);
}

static void clear_tree(Tree *t) {
    g_clear_pointer(&t->by_path, g_hash_table_unref);
    g_clear_pointer(&t->nodes, g_ptr_array_unref);
}

#define BIT(state) (UINT64_C(1) << ATSPI_STATE_##state)
static Node *add_node(Tree *t, Node *parent, char *path, char *name, guint role, const char *role_name) {
    Node *n = g_new0(Node, 1);
    n->children = g_ptr_array_new();
    n->name = name;
    n->path = path;
    n->parent = parent;
    n->role = role;
    n->role_name = role_name;
    n->states = BIT(VISIBLE) | BIT(SHOWING) | BIT(ENABLED) | BIT(SENSITIVE);
    if (parent) {
        n->index = parent->children->len;
        g_ptr_array_add(parent->children, n);
    }
    g_ptr_array_add(t->nodes, n);
    g_hash_table_insert(t->by_path, path, n);
    return n;
}

static Tree build_tree(const Snapshot *s) {
    Tree t = { g_hash_table_new(g_str_hash, g_str_equal), g_ptr_array_new_with_free_func(free_node),
               (int)roundf(s->x * s->scale), (int)roundf(s->y * s->scale) };
    Node *root = add_node(&t, NULL, g_strdup(ROOT), g_strdup("Pagehound"), ATSPI_ROLE_APPLICATION, "application");
    Node *frame = add_node(&t, root, g_strdup(FRAME), g_strdup("Pagehound"), ATSPI_ROLE_FRAME, "frame");
    frame->w = s->w * s->scale;
    frame->h = s->h * s->scale;
    if (s->active) frame->states |= BIT(ACTIVE);
    GHashTable *ids = g_hash_table_new(g_int64_hash, g_int64_equal);
    for (size_t i = 0; i < s->count; i++) {
        const Sem *v = &s->nodes[i];
        if (v->role >= G_N_ELEMENTS(roles) || !v->id || g_hash_table_contains(ids, &v->id)) continue;
        Node *parent = g_hash_table_lookup(ids, &v->parent);
        if (!parent) parent = frame;
        char *label = v->label_len ? g_utf8_make_valid(s->labels + v->label_at, v->label_len) : g_strdup("");
        Node *n = add_node(&t, parent, g_strdup_printf(BASE "n%" G_GUINT64_FORMAT, v->id), label,
                           roles[v->role].role, roles[v->role].name);
        g_hash_table_insert(ids, (gpointer)&v->id, n);
        n->x = parent->x + v->x * s->scale;
        n->y = parent->y + v->y * s->scale;
        n->w = v->w * s->scale;
        n->h = v->h * s->scale;
        if (v->flags & 8) n->states &= ~(BIT(ENABLED) | BIT(SENSITIVE));
        else if (v->role == 7 || v->role == 8 || v->role == 9 || v->role == 12 || v->role == 14)
            n->states |= BIT(FOCUSABLE);
        if (s->active && v->id == s->focus) n->states |= BIT(FOCUSED) | BIT(FOCUSABLE);
        if (v->flags & 1 || (v->role == 12 && (v->flags & 4))) n->states |= BIT(CHECKED);
        if (v->flags & 2) n->states |= BIT(EXPANDED);
        if (v->flags & 4) n->states |= BIT(SELECTED);
        if (v->flags & 16) n->states |= BIT(SELECTABLE);
        if (v->flags & 32) n->states |= BIT(READ_ONLY);
        else if (v->role == 8 || v->role == 14) n->states |= BIT(EDITABLE);
    }
    g_hash_table_unref(ids);
    return t;
}

static GVariant *reference(Node *n) {
    return g_variant_new("(so)", n ? g_dbus_connection_get_unique_name(bus) : "",
                         n ? n->path : ATSPI_DBUS_PATH_NULL);
}

static GVariant *parent_ref(Node *n) {
    if (n->parent || !desktop) return reference(n->parent);
    const char *name, *path;
    g_variant_get(desktop, "(&s&o)", &name, &path);
    return g_variant_new("(so)", name, path);
}

static GVariant *states(Node *n) {
    guint32 bits[] = { (guint32)n->states, (guint32)(n->states >> 32) };
    return g_variant_new_fixed_array(G_VARIANT_TYPE_UINT32, bits, 2, sizeof(guint32));
}

static GVariant *interfaces(Node *n) {
    const char *names[] = { ACCESS, n->parent ? COMPONENT : APP };
    return g_variant_new_strv(names, 2);
}

static GVariant *cache_item(Node *n) {
    return g_variant_new("(@(so)@(so)@(so)ii@assus@au)", reference(n),
        reference(g_hash_table_lookup(tree.by_path, ROOT)), parent_ref(n),
        n->parent ? (int)n->index : -1, n->children->len, interfaces(n),
        n->name, n->role, "", states(n));
}

static GVariant *property(GDBusConnection *conn, const char *sender, const char *path,
                          const char *iface, const char *key, GError **error, gpointer data) {
    (void)sender; (void)iface; (void)data;
    Node *n = conn == bus && tree.by_path ? g_hash_table_lookup(tree.by_path, path) : NULL;
    if (!strcmp(key, "version") && (n || (conn == bus && !strcmp(path, CACHE_PATH)))) return g_variant_new_uint32(1);
    if (!n) {
        g_set_error_literal(error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_OBJECT, "View closed");
        return NULL;
    }
    if (!strcmp(key, "Parent")) return parent_ref(n);
    if (!strcmp(key, "ChildCount")) return g_variant_new_int32(n->children->len);
    if (!strcmp(key, "Name")) return g_variant_new_string(n->name);
    if (!strcmp(key, "AccessibleId")) return g_variant_new_string(strrchr(n->path, '/') + 1);
    if (!strcmp(key, "Id")) return g_variant_new_int32(app_id);
    if (!strcmp(key, "ToolkitName")) return g_variant_new_string("Blood");
    if (!strcmp(key, "Locale")) return g_variant_new_string("en");
    if (!strcmp(key, "AtspiVersion")) return g_variant_new_string("2.1");
    if (!strcmp(key, "InterfaceVersion")) return g_variant_new_uint32(1);
    return g_variant_new_string("");
}

static gboolean set_property(GDBusConnection *conn, const char *sender, const char *path,
                              const char *iface, const char *key, GVariant *value, GError **error, gpointer data) {
    (void)sender; (void)path; (void)iface; (void)data;
    if (conn != bus || strcmp(key, "Id")) {
        g_set_error_literal(error, G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED, "Read-only property");
        return FALSE;
    }
    app_id = g_variant_get_int32(value);
    return TRUE;
}

static void position(Node *n, unsigned coord, int *x, int *y) {
    *x = (int)roundf(n->x);
    *y = (int)roundf(n->y);
    if (coord == ATSPI_COORD_TYPE_SCREEN) { *x += tree.x; *y += tree.y; }
    if (coord == ATSPI_COORD_TYPE_PARENT && n->parent) {
        *x -= (int)roundf(n->parent->x);
        *y -= (int)roundf(n->parent->y);
    }
}

static GVariant *component(Node *n, const char *method, GVariant *args) {
    guint coord;
    int x, y, w = (int)roundf(n->w), h = (int)roundf(n->h);
    if (!strcmp(method,"GetExtents") || !strcmp(method,"GetPosition")) {
        g_variant_get(args, "(u)", &coord);
        position(n, coord, &x, &y);
        return !strcmp(method,"GetPosition") ? g_variant_new("(ii)", x, y) : g_variant_new("((iiii))", x, y, w, h);
    }
    if (!strcmp(method,"GetSize")) return g_variant_new("(ii)", w, h);
    if (!strcmp(method,"GetLayer")) return g_variant_new("(u)", n->role == ATSPI_ROLE_FRAME ? ATSPI_LAYER_WINDOW : ATSPI_LAYER_WIDGET);
    if (!strcmp(method,"GetMDIZOrder")) return g_variant_new("(n)", 0);
    if (!strcmp(method,"GetAlpha")) return g_variant_new("(d)", 1.0);
    if (!strcmp(method,"Contains") || !strcmp(method,"GetAccessibleAtPoint")) {
        int px, py;
        g_variant_get(args, "(iiu)", &px, &py, &coord);
        position(n, coord, &x, &y);
        double dx = (double)px - x, dy = (double)py - y;
        gboolean inside = dx >= 0 && dy >= 0 && dx < w && dy < h;
        if (!strcmp(method,"Contains")) return g_variant_new("(b)", inside);
        Node *found = NULL;
        for (guint i = n->children->len; inside && i > 0; i--) {
            Node *child = g_ptr_array_index(n->children, i - 1);
            position(child, ATSPI_COORD_TYPE_PARENT, &x, &y);
            if (dx >= x && dy >= y && dx < x + child->w && dy < y + child->h) { found = child; break; }
        }
        return g_variant_new("(@(so))", reference(found));
    }
    // No remote control or focus injection.
    return g_variant_new("(b)", FALSE);
}

static void call(GDBusConnection *conn, const char *sender, const char *path, const char *iface,
                 const char *method, GVariant *args, GDBusMethodInvocation *request, gpointer data) {
    (void)sender; (void)data;
    Node *n = conn == bus ? g_hash_table_lookup(tree.by_path, path) : NULL;
    if (conn == bus && !strcmp(iface, CACHE)) {
        GVariantBuilder items;
        g_variant_builder_init(&items, G_VARIANT_TYPE("a" ITEM));
        for (guint i = 0; i < tree.nodes->len; i++)
            g_variant_builder_add_value(&items, cache_item(g_ptr_array_index(tree.nodes, i)));
        g_dbus_method_invocation_return_value(request, g_variant_new("(a" ITEM ")", &items));
        return;
    }
    if (!n) {
        g_dbus_method_invocation_return_error(request, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_OBJECT, "View closed");
        return;
    }
    GVariant *reply;
    if (!strcmp(iface, COMPONENT)) reply = component(n, method, args);
    else if (!strcmp(method,"GetRole")) reply = g_variant_new("(u)", n->role);
    else if (!strcmp(method,"GetRoleName") || !strcmp(method,"GetLocalizedRoleName"))
        reply = g_variant_new("(s)", n->role_name);
    else if (!strcmp(method,"GetState")) {
        reply = g_variant_new("(@au)", states(n));
    } else if (!strcmp(method,"GetApplication")) {
        reply = g_variant_new("(@(so))", reference(g_hash_table_lookup(tree.by_path, ROOT)));
    } else if (!strcmp(method,"GetChildren")) {
        GVariantBuilder children;
        g_variant_builder_init(&children, G_VARIANT_TYPE("a(so)"));
        for (guint i = 0; i < n->children->len; i++)
            g_variant_builder_add_value(&children, reference(g_ptr_array_index(n->children, i)));
        reply = g_variant_new("(a(so))", &children);
    } else if (!strcmp(method,"GetIndexInParent")) reply = g_variant_new("(i)", n->parent ? (int)n->index : -1);
    else if (!strcmp(method,"GetChildAtIndex")) {
        int index;
        g_variant_get(args, "(i)", &index);
        Node *c = index >= 0 && (guint)index < n->children->len ? g_ptr_array_index(n->children, index) : NULL;
        reply = g_variant_new("(@(so))", reference(c));
    } else if (!strcmp(method,"GetAttributes")) reply = g_variant_new("(a{ss})", NULL);
    else if (!strcmp(method,"GetRelationSet")) reply = g_variant_new("(a(ua(so)))", NULL);
    else if (!strcmp(method,"GetInterfaces")) {
        reply = g_variant_new("(@as)", interfaces(n));
    } else if (!strcmp(method,"GetLocale")) reply = g_variant_new("(s)", "en");
    else reply = g_variant_new("(s)", "");
    g_dbus_method_invocation_return_value(request, reply);
}

static const GDBusInterfaceVTable ops = { .method_call = call, .get_property = property, .set_property = set_property };

static void signal_event(Node *n, const char *iface, const char *event, const char *detail, int value, GVariant *payload) {
    g_dbus_connection_emit_signal(bus, NULL, n->path, iface, event,
        g_variant_new("(siiva{sv})", detail, value, 0, payload ? payload : g_variant_new_int32(0), NULL), NULL);
}

static void unregister_node(Node *n) {
    if (n->accessible) g_dbus_connection_unregister_object(bus, n->accessible);
    if (n->secondary) g_dbus_connection_unregister_object(bus, n->secondary);
}

static gboolean moved(Node *a, Node *b) {
    return a->parent && b->parent && (a->index != b->index || strcmp(a->parent->path, b->parent->path));
}

static void update_tree(Tree next, gboolean announce) {
    Tree old = tree;
    tree = next;
    for (guint i = old.nodes ? old.nodes->len : 0; i > 0; i--) {
        Node *n = g_ptr_array_index(old.nodes, i - 1);
        Node *now = g_hash_table_lookup(tree.by_path, n->path);
        if (announce && (n->states & BIT(FOCUSED)) && (!now || n->role != now->role || !(now->states & BIT(FOCUSED))))
            signal_event(n, EVENT, "StateChanged", "focused", 0, NULL);
        if (announce && n->parent && (!now || n->role != now->role || moved(n, now)))
            signal_event(n->parent, EVENT, "ChildrenChanged", "remove", n->index, reference(n));
        if (!now || n->role != now->role) {
            if (announce) g_dbus_connection_emit_signal(bus, NULL, CACHE_PATH, CACHE, "RemoveAccessible",
                g_variant_new("(@(so))", reference(n)), NULL);
            unregister_node(n);
        }
    }
    Node *focus = NULL;
    for (guint i = 0; i < tree.nodes->len; i++) {
        Node *n = g_ptr_array_index(tree.nodes, i);
        Node *was = old.by_path ? g_hash_table_lookup(old.by_path, n->path) : NULL;
        if (was && was->role != n->role) was = NULL;
        if (!was) {
            n->accessible = g_dbus_connection_register_object(bus, n->path, schema->interfaces[0], &ops, NULL, NULL, NULL);
            n->secondary = g_dbus_connection_register_object(bus, n->path, schema->interfaces[n->parent ? 2 : 1], &ops, NULL, NULL, NULL);
        } else {
            n->accessible = was->accessible;
            n->secondary = was->secondary;
        }
        if (!announce) continue;
        if (!was || moved(was, n) || was->states != n->states || strcmp(was->name, n->name))
            g_dbus_connection_emit_signal(bus, NULL, CACHE_PATH, CACHE, "AddAccessible",
                g_variant_new("(@" ITEM ")", cache_item(n)), NULL);
        if ((!was || moved(was, n)) && n->parent) signal_event(n->parent, EVENT, "ChildrenChanged", "add", n->index, reference(n));
        if (was && strcmp(n->name, was->name))
            signal_event(n, EVENT, "PropertyChange", "accessible-name", 0, g_variant_new_string(n->name));
        uint64_t changed = n->states ^ (was ? was->states : 0);
        if (changed & BIT(ACTIVE)) signal_event(n, WINDOW, n->states & BIT(ACTIVE) ? "Activate" : "Deactivate", "", 0, NULL);
        if (changed & BIT(CHECKED)) signal_event(n, EVENT, "StateChanged", "checked", !!(n->states & BIT(CHECKED)), NULL);
        if (changed & BIT(SELECTED)) signal_event(n, EVENT, "StateChanged", "selected", !!(n->states & BIT(SELECTED)), NULL);
        if ((changed & BIT(FOCUSED)) && (n->states & BIT(FOCUSED))) focus = n;
    }
    if (focus) signal_event(focus, EVENT, "StateChanged", "focused", 1, NULL);
    clear_tree(&old);
}

static void free_snapshot(Snapshot *s) {
    if (s) { g_free(s->labels); g_free(s); }
}

static void detach(void) {
    g_mutex_lock(&lock);
    enabled = 0;
    Snapshot *discard = g_steal_pointer(&pending);
    g_mutex_unlock(&lock);
    free_snapshot(discard);
    if (!bus) return;
    if (tree.nodes) {
        for (guint i = 0; i < tree.nodes->len; i++) unregister_node(g_ptr_array_index(tree.nodes, i));
        clear_tree(&tree);
    }
    if (owner_subscription) g_dbus_connection_signal_unsubscribe(bus, owner_subscription);
    owner_subscription = 0;
    if (cache_id) g_dbus_connection_unregister_object(bus, cache_id);
    cache_id = 0;
    g_clear_pointer(&desktop, g_variant_unref);
    g_dbus_connection_close(bus, NULL, NULL, NULL);
    g_clear_object(&bus);
    app_id = 0;
}

static void embedded(GObject *object, GAsyncResult *result, gpointer data) {
    (void)data;
    g_autoptr(GVariant) reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(object), result, NULL);
    if (G_DBUS_CONNECTION(object) != bus) return;
    if (!reply) { detach(); return; }
    desktop = g_variant_get_child_value(reply, 0);
    Node *frame = g_hash_table_lookup(tree.by_path, FRAME);
    if (frame->states & BIT(ACTIVE)) signal_event(frame, WINDOW, "Activate", "", 0, NULL);
    for (guint i = 0; i < tree.nodes->len; i++) {
        Node *n = g_ptr_array_index(tree.nodes, i);
        if (n->states & BIT(FOCUSED)) signal_event(n, EVENT, "StateChanged", "focused", 1, NULL);
    }
}

static gboolean publish(gpointer unused) {
    (void)unused;
    g_mutex_lock(&lock);
    Snapshot *s = g_steal_pointer(&pending);
    g_mutex_unlock(&lock);
    if (!s) return G_SOURCE_REMOVE;
    if (bus && s->epoch == enabled) {
        gboolean first = !tree.nodes;
        update_tree(build_tree(s), desktop != NULL);
        // Register the complete tree before Embed. The registry may call
        // back to assign the application ID before it replies.
        if (first) cache_id = g_dbus_connection_register_object(bus, CACHE_PATH, schema->interfaces[3], &ops, NULL, NULL, NULL);
        if (first) g_dbus_connection_call(bus, REGISTRY, ROOT, ATSPI_DBUS_INTERFACE_SOCKET, "Embed",
            g_variant_new("((so))", g_dbus_connection_get_unique_name(bus), ROOT),
            G_VARIANT_TYPE("((so))"), G_DBUS_CALL_FLAGS_NONE, 3000, NULL, embedded, NULL);
    }
    free_snapshot(s);
    return G_SOURCE_REMOVE;
}

static GVariant *query(const char *iface, const char *method, GVariant *params, const GVariantType *type) {
    return g_dbus_connection_call_sync(session, BUS, SERVICE, iface, method, params, type,
        G_DBUS_CALL_FLAGS_NO_AUTO_START, 1200, NULL, NULL);
}

static void owner_changed(GDBusConnection *conn, const char *sender, const char *path,
                          const char *iface, const char *signal, GVariant *args, gpointer data) {
    (void)sender; (void)path; (void)iface; (void)signal; (void)data;
    const char *name, *old, *now;
    g_variant_get(args, "(&s&s&s)", &name, &old, &now);
    if (conn == bus && *old) detach();
}

static void check_status(void) {
    static uint64_t epoch;
    g_autoptr(GVariant) reply = query(PROPS, "Get", g_variant_new("(ss)", STATUS, "ScreenReaderEnabled"), G_VARIANT_TYPE("(v)"));
    g_autoptr(GVariant) flag = NULL;
    if (reply) g_variant_get(reply, "(v)", &flag);
    // Silence is not an opt-in. Withhold the tree while status is unknown
    // but retry even if the service never sends another change notification.
    retry_status = !flag || !g_variant_is_of_type(flag, G_VARIANT_TYPE_BOOLEAN);
    wanted = !retry_status && g_variant_get_boolean(flag);
    if (!wanted) { detach(); return; }
    if (bus && !g_dbus_connection_is_closed(bus)) return;
    detach();
    g_autoptr(GVariant) address = query(BUS, "GetAddress", NULL, G_VARIANT_TYPE("(s)"));
    if (!address) return;
    const char *url;
    g_variant_get(address, "(&s)", &url);
    if (!g_str_has_prefix(url, "unix:") || strchr(url, ';')) return;
    bus = g_dbus_connection_new_for_address_sync(url, G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
        G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION, NULL, NULL, NULL);
    if (bus) {
        g_dbus_connection_set_exit_on_close(bus, FALSE);
        owner_subscription = g_dbus_connection_signal_subscribe(bus, "org.freedesktop.DBus",
            "org.freedesktop.DBus", "NameOwnerChanged", "/org/freedesktop/DBus", REGISTRY,
            G_DBUS_SIGNAL_FLAGS_NONE, owner_changed, NULL, NULL);
        g_mutex_lock(&lock);
        enabled = ++epoch;
        g_mutex_unlock(&lock);
    }
}

static gboolean reconnect(gpointer unused) {
    (void)unused;
    if (retry_status || (wanted && (!bus || g_dbus_connection_is_closed(bus)))) check_status();
    return G_SOURCE_CONTINUE;
}

static void appeared(GDBusConnection *conn, const char *name, const char *owner, gpointer data) {
    (void)conn; (void)name; (void)owner; (void)data;
    check_status();
}

static void vanished(GDBusConnection *conn, const char *name, gpointer data) {
    (void)conn; (void)name; (void)data;
    wanted = retry_status = FALSE;
    detach();
}

static void status_changed(GDBusConnection *conn, const char *sender, const char *path,
                           const char *iface, const char *signal, GVariant *args, gpointer data) {
    (void)conn; (void)sender; (void)path; (void)iface; (void)signal; (void)args; (void)data;
    check_status();
}

static gpointer worker(gpointer unused) {
    (void)unused;
    context = g_main_context_new();
    g_main_context_push_thread_default(context);
    session = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
    schema = g_dbus_node_info_new_for_xml(xml, NULL);
    if (session && schema) {
        g_dbus_connection_set_exit_on_close(session, FALSE);
        g_dbus_connection_signal_subscribe(session, BUS, PROPS, "PropertiesChanged", SERVICE, STATUS,
            G_DBUS_SIGNAL_FLAGS_NONE, status_changed, NULL, NULL);
        // Never start an accessibility service just to probe it.
        g_bus_watch_name_on_connection(session, BUS, G_BUS_NAME_WATCHER_FLAGS_NONE, appeared, vanished, NULL, NULL);
        GSource *timer = g_timeout_source_new_seconds(5);
        g_source_set_callback(timer, reconnect, NULL, NULL);
        g_source_attach(timer, context);
        g_source_unref(timer);
        while (!g_dbus_connection_is_closed(session)) g_main_context_iteration(context, TRUE);
        detach();
    }
    g_main_context_pop_thread_default(context);
    return NULL;
}

uint64_t ph_access_generation(void) {
    static gsize started;
    if (g_once_init_enter(&started)) {
        if (g_getenv("DBUS_SESSION_BUS_ADDRESS")) {
            GThread *thread = g_thread_try_new("screen reader", worker, NULL, NULL);
            if (thread) g_thread_unref(thread);
        }
        g_once_init_leave(&started, 1);
    }
    g_mutex_lock(&lock);
    uint64_t value = enabled;
    g_mutex_unlock(&lock);
    return value;
}

void ph_access_publish(uint64_t epoch, const Sem *nodes, size_t count,
    const uint8_t *labels, size_t len, uint64_t focus, uint64_t active,
    float x, float y, float w, float h, float scale) {
    // Drop stale content instead of leaving the previous view accessible.
    if (count > 8192 || len > 4 * 1024 * 1024) count = len = 0;
    for (size_t i = 0; i < count; i++) {
        const Sem *n = nodes + i;
        if (n->label_at > len || n->label_len > len - n->label_at || n->value_len) { count = len = 0; break; }
    }
    Snapshot *s = g_malloc(sizeof(*s) + count * sizeof(Sem));
    *s = (Snapshot){ epoch, focus, !!active, x, y, w, h, scale, count, len ? g_memdup2(labels, len) : NULL };
    if (count) memcpy(s->nodes, nodes, count * sizeof(Sem));
    g_mutex_lock(&lock);
    if (!epoch || epoch != enabled) { g_mutex_unlock(&lock); free_snapshot(s); return; }
    Snapshot *discard = pending;
    pending = s;
    g_mutex_unlock(&lock);
    // Coalesce rapid redraws to one outstanding notification.
    if (discard) free_snapshot(discard);
    else g_main_context_invoke(context, publish, NULL);
}
#endif
